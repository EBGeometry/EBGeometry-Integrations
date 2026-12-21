// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// A packed bed: the particles of the SphereClouds example, read from a CSV file into a cloud of spheres in a .ebg model
// (bed.ebg), compiled into a Tape and handed to AMReX's EB2 grid generation as an implicit function: the particles
// stand free, and the fluid flows around them. Each cut cell is labeled with the particle closest to
// it. The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs. See README.md.

#include <AMReX.H>
#include <AMReX_EB2.H>
#include <AMReX_EB2_IF.H>
#include <AMReX_ParmParse.H>
#include <AMReX_PlotFileUtil.H>

#include "../../../EBGeometry.hpp"
#include "../../../Source/EBGeometry_Language.hpp"

#include <cmath>
#include <string>

using namespace amrex;

#if defined(AMREX_USE_GPU) && !defined(AMREX_USE_CUDA) && !defined(AMREX_USE_HIP)
#error "This integration supports CPU, CUDA and HIP builds of AMReX; EBGeometry has no SYCL memory resource yet."
#endif

using T     = Real;
using Vec3  = EBGeometry::Vec3T<T>;
using AABB  = EBGeometry::BoundingVolumes::AABBT<T>;
using Tape  = EBGeometry::Tape<T>;
using Label = EBGeometry::SurfaceLabelId;

// AMReX's implicit function, which also names the particle closest to a point. EBGeometry's value is negative inside
// the object and AMReX reads negative values as fluid, so the value is negated: the object is the particles, and the
// fluid is around them. Deriving from GPUable lets EB2 and ParallelFor evaluate it in
// device kernels. It holds the tape twice, as a view of the host pool and of its device mirror (the same object in a
// CPU build), and each compilation pass uses its own.
class PackedBedIF : public GPUable
{
public:
  PackedBedIF(const Tape& a_host, const Tape& a_device, const Label a_particles) noexcept
    : m_host(a_host), m_device(a_device), m_particles(a_particles)
  {}

  AMREX_GPU_HOST_DEVICE
  Real
  operator()(AMREX_D_DECL(Real x, Real y, Real z)) const noexcept
  {
    return -tape().signedDistance(Vec3(x, y, z));
  }

  Real
  operator()(const RealArray& p) const noexcept
  {
    return this->operator()(AMREX_D_DECL(p[0], p[1], p[2]));
  }

  // The particle whose surface is closest to a point, found by the particles' label: its line in the CSV file, the
  // header and comments not counted; -1 for a surface without the particles' label. Stored in a Real, it is exact up to 2^24
  // particles when AMReX is built in single precision.
  AMREX_GPU_HOST_DEVICE
  Real
  particle(const Vec3& a_point) const noexcept
  {
    const EBGeometry::SurfaceRef<T> surface = tape().closestSurface(a_point);

    return (surface.m_surfaceLabel == m_particles) ? Real(surface.m_part) : Real(-1);
  }

private:
  AMREX_GPU_HOST_DEVICE
  const Tape&
  tape() const noexcept
  {
#if defined(EBGEOMETRY_DEVICE_COMPILE)
    return m_device;
#else
    return m_host;
#endif
  }

  Tape  m_host;
  Tape  m_device;
  Label m_particles;
};

int
main(int argc, char* argv[])
{
  amrex::Initialize(argc, argv);
  {
    int         n_cell        = 128;
    int         max_grid_size = 32;
    std::string model         = "bed.ebg";

    ParmParse pp;
    pp.query("n_cell", n_cell);
    pp.query("max_grid_size", max_grid_size);
    pp.query("model", model);

    EBGeometry::Pool pool(EBGeometry::hostMemoryResource());

    // Read the model (and the CSV file it names), and compile its object into a tape in the pool.
    const auto read = [&]() {
      try {
        return EBGeometry::Language::read<T>(model, pool);
      } catch (const EBGeometry::Language::Error& e) {
        amrex::Abort(e.what());
        throw;
      }
    }();

    const Tape  tape(pool, read.object(), read.tapeOptions());
    const Label particles = read.index().findSurfaceLabel("particles");

    if (particles.isNone()) {
      amrex::Abort("PackedBed: the model must label its particles 'particles'");
    }

    // In a GPU build the pool is frozen and mirrored to device memory in one piece, and the tape is rebased onto the
    // mirror. The pools must outlive the EB generation.
#if defined(AMREX_USE_GPU)
    pool.freeze();

    const EBGeometry::Pool devicePool = EBGeometry::Pool::mirror(pool, EBGeometry::deviceMemoryResource());
    const PackedBedIF      sdf(tape, tape.rebasedView(devicePool), particles);
#else
    const PackedBedIF sdf(tape, tape, particles);
#endif

    // Cubic cells, n_cell along the bed's longest side and 10% to spare; each side's count is rounded up to a
    // multiple of 8.
    const AABB box    = tape.computeBoundingVolume();
    const Vec3 center = T(0.5) * (box.getLowCorner() + box.getHighCorner());
    const Vec3 extent = T(1.1) * (box.getHighCorner() - box.getLowCorner());
    const T    h      = extent[extent.maxDir(true)] / T(n_cell);

    IntVect cells;
    RealBox rb;

    for (int d = 0; d < AMREX_SPACEDIM; d++) {
      cells[d] = 8 * int(std::ceil(extent[d] / (8 * h)));

      rb.setLo(d, center[d] - T(0.5) * h * T(cells[d]));
      rb.setHi(d, center[d] + T(0.5) * h * T(cells[d]));
    }

    const Array<int, AMREX_SPACEDIM> periodic{AMREX_D_DECL(0, 0, 0)};
    const Geometry                   geom(Box(IntVect(0), cells - 1), rb, 0, periodic);

    // Particles that nearly touch leave gaps thinner than a cell, whose edges the surface cuts more than twice; EB2
    // refuses such cells unless it may cover them. Allow it unless the inputs say otherwise.
    ParmParse eb2("eb2");
    if (!eb2.contains("cover_multiple_cuts")) {
      eb2.add("cover_multiple_cuts", 1);
    }

    auto gshop = EB2::makeShop(sdf);
    EB2::Build(gshop, geom, 0, 0);

    BoxArray grids(geom.Domain());
    grids.maxSize(max_grid_size);
    const DistributionMapping dm(grids);

    const auto factory = makeEBFabFactory(geom, grids, dm, {2, 2, 2}, EBSupport::full);
    MultiFab   mf(grids, dm, 1, 0, MFInfo(), *factory);

    // Label each cut cell with the particle closest to its center; the other cells keep -1.
    mf.setVal(-1.0);

    const auto& flags = factory->getMultiEBCellFlagFab();
    const auto  plo   = geom.ProbLoArray();
    const auto  dx    = geom.CellSizeArray();

    for (MFIter mfi(mf); mfi.isValid(); ++mfi) {
      const Box& bx = mfi.validbox();

      if (flags[mfi].getType(bx) == FabType::singlevalued) {
        const auto cut       = flags.const_array(mfi);
        const auto particles = mf.array(mfi);

        ParallelFor(bx, [=] AMREX_GPU_DEVICE(int i, int j, int k) {
          if (cut(i, j, k).isSingleValued()) {
            const Vec3 p(
              plo[0] + (i + Real(0.5)) * dx[0], plo[1] + (j + Real(0.5)) * dx[1], plo[2] + (k + Real(0.5)) * dx[2]);

            particles(i, j, k) = sdf.particle(p);
          }
        });
      }
    }

    EB_WriteSingleLevelPlotfile("plt", mf, {"particle"}, geom, 0.0, 0);

    // The EB index space keeps a copy of the implicit function, which must not outlive the pool.
    EB2::IndexSpace::clear();
  }
  amrex::Finalize();
}
