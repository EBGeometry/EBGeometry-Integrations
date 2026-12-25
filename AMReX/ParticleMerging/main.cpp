// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// Merging AMReX particles that are close: in each tile, a PointCloudBVH built over the particles where they are, each
// particle's nearest neighbor from it, and every pair of particles that are each other's nearest neighbor and closer
// than a merge distance merged into one, with their mass, momentum and center of mass kept. Particles merge only with
// particles of their own tile. The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs. See README.md.

#include <AMReX.H>
#include <AMReX_ParmParse.H>
#include <AMReX_Particles.H>
#include <AMReX_PlotFileUtil.H>

#include "../../Submodules/EBGeometry/EBGeometry.hpp"
#include "../Common/EBGeometry_AMReX.hpp"

#include <cstdint>

using namespace amrex;

using T     = ParticleReal;
using Vec3  = EBGeometry::Vec3T<T>;
using Cloud = EBGeometry::PointCloudBVH<T>;

// Each particle carries its mass and its velocity.
enum Component : int
{
  Mass = 0,
  VelX = 1,
  VelY = 2,
  VelZ = 3,
  NumComponents
};

using Particles    = ParticleContainer<NumComponents>;
using ParticleType = Particles::ParticleType;

// Where particle i of a tile is, read from AMReX's own array of particles: the BVH is built from it without copying the
// positions. A trivially copyable functor, which a GPU build calls in device kernels.
struct FromTile
{
  const ParticleType* m_particles;

  AMREX_GPU_HOST_DEVICE
  Vec3
  operator()(const uint32_t i) const noexcept
  {
    return Vec3(m_particles[i].pos(0), m_particles[i].pos(1), m_particles[i].pos(2));
  }
};

// Merge, in every tile, the particles that are each other's nearest neighbor and closer than the merge distance. Such
// pairs never share a particle, so each pair is merged by one thread without locks: the lower index keeps the pair's
// mass, momentum and center of mass, and the other is marked invalid for Redistribute() to remove.
void
mergeParticles(Particles& a_particles, const T a_mergeDistance)
{
  const T mergeDistanceSquared = a_mergeDistance * a_mergeDistance;

  // The BVHs' memory, from AMReX's main arena, where the particles are.
  EBGeometryAMReX::ArenaResource arena;

  for (int lev = 0; lev <= a_particles.finestLevel(); lev++) {
    for (ParIter<NumComponents> pti(a_particles, lev); pti.isValid(); ++pti) {
      const uint32_t n = uint32_t(pti.numParticles());

      if (n < 2) {
        continue;
      }

      ParticleType* const particles = pti.GetArrayOfStructs()().dataPtr();

      // The BVH lives in a pool in AMReX's arena, where the particles are: device memory in a GPU build, where build()
      // runs on the device. AMReX's kernels run on a stream of their own, so the particles are complete before the
      // build reads them.
      Gpu::streamSynchronize();

      EBGeometry::Pool pool(arena);

      const Cloud cloud = Cloud::build(pool, FromTile{particles}, n);

      pool.freeze();

      const Cloud view = cloud.rebasedView(pool);

      // Each particle's nearest neighbor in its tile, and the squared distance to it.
      Gpu::DeviceVector<uint32_t> neighbors(n);
      Gpu::DeviceVector<T>        distancesSquared(n);

      uint32_t* const nearest = neighbors.dataPtr();
      T* const        dist2   = distancesSquared.dataPtr();

      ParallelFor(int(n), [=] AMREX_GPU_DEVICE(int i) {
        const EBGeometry::PointCloud::Hit<T> hit = view.nearestNeighbor(uint32_t(i));

        nearest[i] = hit.index;
        dist2[i]   = hit.distanceSquared;
      });

      ParallelFor(int(n), [=] AMREX_GPU_DEVICE(int i) {
        const uint32_t j = nearest[i];

        if (j != EBGeometry::PointCloud::InvalidIndex && uint32_t(i) < j && nearest[j] == uint32_t(i) &&
            dist2[i] < mergeDistanceSquared) {
          ParticleType& a = particles[i];
          ParticleType& b = particles[j];

          const T ma = a.rdata(Mass);
          const T mb = b.rdata(Mass);
          const T m  = ma + mb;

          for (int d = 0; d < AMREX_SPACEDIM; d++) {
            a.pos(d)          = (ma * a.pos(d) + mb * b.pos(d)) / m;
            a.rdata(VelX + d) = (ma * a.rdata(VelX + d) + mb * b.rdata(VelX + d)) / m;
          }

          a.rdata(Mass) = m;

          b.id().make_invalid();
        }
      });

      // The BVH's pool and the neighbor arrays are released at the end of the tile, after its kernels have run.
      Gpu::streamSynchronize();
    }
  }

  a_particles.Redistribute();
}

int
main(int argc, char* argv[])
{
  amrex::Initialize(argc, argv);
  {
    int  n_cell             = 128;
    int  max_grid_size      = 32;
    int  particles_per_cell = 32;
    Real merge_distance     = 0.002;
    int  plot               = 1;

    ParmParse pp;
    pp.query("n_cell", n_cell);
    pp.query("max_grid_size", max_grid_size);
    pp.query("particles_per_cell", particles_per_cell);
    pp.query("merge_distance", merge_distance);
    pp.query("plot", plot);

    // The unit cube, periodic.
    const RealBox                    rb({AMREX_D_DECL(0.0, 0.0, 0.0)}, {AMREX_D_DECL(1.0, 1.0, 1.0)});
    const Array<int, AMREX_SPACEDIM> periodic{AMREX_D_DECL(1, 1, 1)};
    const Geometry                   geom(Box(IntVect(0), IntVect(n_cell - 1)), rb, 0, periodic);

    BoxArray grids(geom.Domain());
    grids.maxSize(max_grid_size);
    const DistributionMapping dm(grids);

    // particles_per_cell particles at random places in every cell, each of mass 1, at rest, and a copy of them as they
    // were before the merge.
    Particles particles(geom, dm, grids);

    const Particles::ParticleInitData data = {{1.0, 0.0, 0.0, 0.0}, {}, {}, {}};

    particles.InitNRandomPerCell(particles_per_cell, data);

    Particles original(geom, dm, grids);
    original.copyParticles(particles);

    // Merge, and report how many merges there were and how many per second, the BVHs' builds and Redistribute()
    // included.
    const Long before = particles.TotalNumberOfParticles();

    Gpu::streamSynchronize();
    ParallelDescriptor::Barrier();

    const Real start = amrex::second();

    mergeParticles(particles, T(merge_distance));

    Gpu::streamSynchronize();

    Real seconds = amrex::second() - start;
    ParallelDescriptor::ReduceRealMax(seconds);

    const Long merges = before - particles.TotalNumberOfParticles();

    amrex::Print() << merges << " merges in " << seconds << " s: " << Real(merges) / seconds << " merges per second\n";

    // One plot file with the number of particles in each cell before and after the merge, and both sets of particles,
    // original and merged, with their mass and velocity (unless plot = 0).
    if (plot != 0) {
      MultiFab count(grids, dm, 2, 0);

      count.setVal(0.0);

      MultiFab countOriginal(count, amrex::make_alias, 0, 1);
      MultiFab countMerged(count, amrex::make_alias, 1, 1);

      original.Increment(countOriginal, 0);
      particles.Increment(countMerged, 0);

      WriteSingleLevelPlotfile("plt", count, {"count_original", "count_merged"}, geom, 0.0, 0);

      original.WritePlotFile("plt", "original", {"mass", "vx", "vy", "vz"});
      particles.WritePlotFile("plt", "merged", {"mass", "vx", "vy", "vz"});
    }
  }
  amrex::Finalize();
}
