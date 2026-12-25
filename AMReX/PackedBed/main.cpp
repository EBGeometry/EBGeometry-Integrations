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

#include "../../Submodules/EBGeometry/EBGeometry.hpp"
#include "../../Submodules/EBGeometry/Source/EBGeometry_Language.hpp"
#include "../Common/EBGeometry_AMReX.hpp"

#include <cmath>
#include <string>

using namespace amrex;
using EBGeometryAMReX::DevicePool;
using EBGeometryAMReX::Fluid;
using EBGeometryAMReX::ImplicitFunction;

using T     = Real;
using Vec3  = EBGeometry::Vec3T<T>;
using AABB  = EBGeometry::BoundingVolumes::AABBT<T>;
using Tape  = EBGeometry::Tape<T>;
using Label = EBGeometry::SurfaceLabelId;

// AMReX's implicit function, which also names the particle closest to a point. The object is the particles, and the
// fluid is around them.
class PackedBedIF : public ImplicitFunction<Tape>
{
public:
  PackedBedIF(const EBGeometryAMReX::HostDevice<Tape>& a_tape, const Label a_particles) noexcept
    : ImplicitFunction<Tape>(a_tape, Fluid::Outside), m_particles(a_particles)
  {}

  // The particle whose surface is closest to a point, found by the particles' label: its line in the CSV file, the
  // header and comments not counted; -1 for a surface without the particles' label. Stored in a Real, it is exact up
  // to 2^24 particles when AMReX is built in single precision.
  AMREX_GPU_HOST_DEVICE
  Real
  particle(const Vec3& a_point) const noexcept
  {
    const EBGeometry::SurfaceRef<T> surface = shape().closestSurface(a_point);

    return (surface.m_surfaceLabel == m_particles) ? Real(surface.m_part) : Real(-1);
  }

private:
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

    // The pool where AMReX's kernels read it (in a GPU build, a copy in AMReX's arena), and the implicit function on
    // the tape's views of it. Both must outlive the EB generation.
    const DevicePool  device(pool);
    const PackedBedIF sdf(device.views(tape), particles);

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
