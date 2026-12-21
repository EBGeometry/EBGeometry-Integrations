// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// A boolean of a mesh and a shape: the armadillo with a cylinder bored through its chest, a .ebg model
// (armadillo.ebg) compiled into a Tape and handed to AMReX's EB2 grid generation as an implicit function, the fluid
// around it. The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs. See README.md.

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

using T    = Real;
using Vec3 = EBGeometry::Vec3T<T>;
using AABB = EBGeometry::BoundingVolumes::AABBT<T>;
using Tape = EBGeometry::Tape<T>;

// AMReX's implicit function. EBGeometry's value is negative inside the object and AMReX reads negative values as
// fluid, so the sign is flipped: the fluid is around the object. Deriving from GPUable lets EB2 and ParallelFor
// evaluate it in device kernels. It holds the tape twice, as a view of the host pool and of its device mirror (the same
// object in a CPU build), and each compilation pass uses its own.
class MeshCSGIF : public GPUable
{
public:
  MeshCSGIF(const Tape& a_host, const Tape& a_device) noexcept : m_host(a_host), m_device(a_device)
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

  Tape m_host;
  Tape m_device;
};

int
main(int argc, char* argv[])
{
  amrex::Initialize(argc, argv);
  {
    int         n_cell        = 128;
    int         max_grid_size = 32;
    std::string model         = "armadillo.ebg";

    ParmParse pp;
    pp.query("n_cell", n_cell);
    pp.query("max_grid_size", max_grid_size);
    pp.query("model", model);

    EBGeometry::Pool pool(EBGeometry::hostMemoryResource());

    // Read the model (and the mesh file it names), and compile its object into a tape in the pool.
    const auto read = [&]() {
      try {
        return EBGeometry::Language::read<T>(model, pool);
      } catch (const EBGeometry::Language::Error& e) {
        amrex::Abort(e.what());
        throw;
      }
    }();

    const Tape tape(pool, read.object(), read.tapeOptions());

    // In a GPU build the pool is frozen and mirrored to device memory in one piece, and the tape is rebased onto the
    // mirror. The pools must outlive the EB generation.
#if defined(AMREX_USE_GPU)
    pool.freeze();

    const EBGeometry::Pool devicePool = EBGeometry::Pool::mirror(pool, EBGeometry::deviceMemoryResource());
    const MeshCSGIF        sdf(tape, tape.rebasedView(devicePool));
#else
    const MeshCSGIF sdf(tape, tape);
#endif

    // Cubic cells, n_cell along the object's longest side and 10% to spare; each side's count is rounded up to a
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

    // A mesh's fine features can cut a cell edge more than twice, which EB2 refuses unless it may cover such cells;
    // allow it unless the inputs say otherwise.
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

    // The implicit function's value at every cell center, a level set of the fluid's boundary: negative in the fluid.
    const auto plo = geom.ProbLoArray();
    const auto dx  = geom.CellSizeArray();

    for (MFIter mfi(mf); mfi.isValid(); ++mfi) {
      const auto values = mf.array(mfi);

      ParallelFor(mfi.validbox(), [=] AMREX_GPU_DEVICE(int i, int j, int k) {
        values(i, j, k) =
          sdf(plo[0] + (i + Real(0.5)) * dx[0], plo[1] + (j + Real(0.5)) * dx[1], plo[2] + (k + Real(0.5)) * dx[2]);
      });
    }

    EB_WriteSingleLevelPlotfile("plt", mf, {"level_set"}, geom, 0.0, 0);

    // The EB index space keeps a copy of the implicit function, which must not outlive the pool.
    EB2::IndexSpace::clear();
  }
  amrex::Finalize();
}
