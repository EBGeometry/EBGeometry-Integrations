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

#include "../../Submodules/EBGeometry/EBGeometry.hpp"
#include "../../Submodules/EBGeometry/Source/EBGeometry_Language.hpp"
#include "../Common/EBGeometry_AMReX.hpp"

#include <cmath>
#include <string>

using namespace amrex;
using EBGeometryAMReX::DevicePool;
using EBGeometryAMReX::Fluid;
using EBGeometryAMReX::ImplicitFunction;

using T    = Real;
using Vec3 = EBGeometry::Vec3T<T>;
using AABB = EBGeometry::BoundingVolumes::AABBT<T>;
using Tape = EBGeometry::Tape<T>;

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

    // The pool where AMReX's kernels read it (in a GPU build, a copy in AMReX's arena), and AMReX's implicit function
    // on the tape's views of it, the fluid around the object. Both must outlive the EB generation.
    const DevicePool             device(pool);
    const ImplicitFunction<Tape> sdf(device.views(tape), Fluid::Outside);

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
