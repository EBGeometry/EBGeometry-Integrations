// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// The inside of a nozzle, with a boundary condition on each cut cell: a .ebg model (nozzle.ebg) whose surfaces are
// labeled inlet, wall and outlet is compiled into a Tape and handed to AMReX's EB2 grid generation as an implicit
// function, and each cut cell takes the condition of the labeled surface closest to it. The same code runs on CPUs
// and, in a CUDA or HIP build of AMReX, on GPUs. See README.md.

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

// The boundary conditions, numbered as the plot file shows them, with the values of a surface that has none of the
// three labels and of a cell the surface does not cut.
enum Condition : int
{
  Inlet     = 0,
  Wall      = 1,
  Outlet    = 2,
  Unlabeled = -2,
  Uncut     = -1
};

// AMReX's implicit function, which also gives the boundary condition at a point. EBGeometry's value is negative inside
// the object and AMReX reads negative values as fluid, so the value is passed on as it is: the object is the inside
// of the nozzle, and the fluid fills it. Deriving from GPUable lets EB2 and ParallelFor evaluate it in device kernels.
// It holds the tape twice, as a view of the host pool and of its device mirror (the same object in a CPU build), and
// each compilation pass uses its own.
class NozzleIF : public GPUable
{
public:
  NozzleIF(
    const Tape& a_host, const Tape& a_device, const Label a_inlet, const Label a_wall, const Label a_outlet) noexcept
    : m_host(a_host), m_device(a_device), m_inlet(a_inlet), m_wall(a_wall), m_outlet(a_outlet)
  {}

  AMREX_GPU_HOST_DEVICE
  Real
  operator()(AMREX_D_DECL(Real x, Real y, Real z)) const noexcept
  {
    return tape().signedDistance(Vec3(x, y, z));
  }

  Real
  operator()(const RealArray& p) const noexcept
  {
    return this->operator()(AMREX_D_DECL(p[0], p[1], p[2]));
  }

  // The condition of the surface closest to a point, from its label; Unlabeled for a surface with none of the three.
  AMREX_GPU_HOST_DEVICE
  Real
  condition(const Vec3& a_point) const noexcept
  {
    const Label label = tape().closestSurface(a_point).m_surfaceLabel;

    if (label == m_inlet) {
      return Real(Inlet);
    }
    if (label == m_wall) {
      return Real(Wall);
    }
    if (label == m_outlet) {
      return Real(Outlet);
    }

    return Real(Unlabeled);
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
  Label m_inlet;
  Label m_wall;
  Label m_outlet;
};

int
main(int argc, char* argv[])
{
  amrex::Initialize(argc, argv);
  {
    int         n_cell        = 128;
    int         max_grid_size = 32;
    std::string model         = "nozzle.ebg";

    ParmParse pp;
    pp.query("n_cell", n_cell);
    pp.query("max_grid_size", max_grid_size);
    pp.query("model", model);

    EBGeometry::Pool pool(EBGeometry::hostMemoryResource());

    // Read the model, compile its object into a tape in the pool, and look its labels up by name. The labels are
    // numbered by the model; a cut cell reads the number, and the implicit function turns it into a condition.
    const auto read = [&]() {
      try {
        return EBGeometry::Language::read<T>(model, pool);
      } catch (const EBGeometry::Language::Error& e) {
        amrex::Abort(e.what());
        throw;
      }
    }();

    const Tape  tape(pool, read.object(), read.tapeOptions());
    const Label inlet  = read.index().findSurfaceLabel("inlet");
    const Label wall   = read.index().findSurfaceLabel("wall");
    const Label outlet = read.index().findSurfaceLabel("outlet");

    if (inlet.isNone() || wall.isNone() || outlet.isNone()) {
      amrex::Abort("Nozzle: the model must label its surfaces 'inlet', 'wall' and 'outlet'");
    }

    // In a GPU build the pool is frozen and mirrored to device memory in one piece, and the tape is rebased onto the
    // mirror. The pools must outlive the EB generation.
#if defined(AMREX_USE_GPU)
    pool.freeze();

    const EBGeometry::Pool devicePool = EBGeometry::Pool::mirror(pool, EBGeometry::deviceMemoryResource());
    const NozzleIF         sdf(tape, tape.rebasedView(devicePool), inlet, wall, outlet);
#else
    const NozzleIF sdf(tape, tape, inlet, wall, outlet);
#endif

    // Cubic cells, n_cell along the nozzle's longest side and 10% to spare; each side's count is rounded up to a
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

    auto gshop = EB2::makeShop(sdf);
    EB2::Build(gshop, geom, 0, 0);

    BoxArray grids(geom.Domain());
    grids.maxSize(max_grid_size);
    const DistributionMapping dm(grids);

    const auto factory = makeEBFabFactory(geom, grids, dm, {2, 2, 2}, EBSupport::full);
    MultiFab   mf(grids, dm, 1, 0, MFInfo(), *factory);

    // Give each cut cell the condition at its center; the other cells keep Uncut.
    mf.setVal(Real(Uncut));

    const auto& flags = factory->getMultiEBCellFlagFab();
    const auto  plo   = geom.ProbLoArray();
    const auto  dx    = geom.CellSizeArray();

    for (MFIter mfi(mf); mfi.isValid(); ++mfi) {
      const Box& bx = mfi.validbox();

      if (flags[mfi].getType(bx) == FabType::singlevalued) {
        const auto cut        = flags.const_array(mfi);
        const auto conditions = mf.array(mfi);

        ParallelFor(bx, [=] AMREX_GPU_DEVICE(int i, int j, int k) {
          if (cut(i, j, k).isSingleValued()) {
            const Vec3 p(
              plo[0] + (i + Real(0.5)) * dx[0], plo[1] + (j + Real(0.5)) * dx[1], plo[2] + (k + Real(0.5)) * dx[2]);

            conditions(i, j, k) = sdf.condition(p);
          }
        });
      }
    }

    EB_WriteSingleLevelPlotfile("plt", mf, {"condition"}, geom, 0.0, 0);

    // The EB index space keeps a copy of the implicit function, which must not outlive the pool.
    EB2::IndexSpace::clear();
  }
  amrex::Finalize();
}
