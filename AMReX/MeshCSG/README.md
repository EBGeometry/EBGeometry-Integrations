AMReX/MeshCSG
-------------

A boolean of a mesh and a shape: the armadillo with a cylinder bored through its chest. The model,
[`armadillo.ebg`](armadillo.ebg), reads the mesh, stands it up and cuts the cylinder out of it (`difference`). Its
object is compiled into a `Tape` and handed to AMReX's EB2 grid generation. It mirrors the
[`MeshCSG`](https://ebgeometry.github.io/EBGeometry/ExampleMeshCSG.html) and [`LanguageCSG`](https://ebgeometry.github.io/EBGeometry/ExampleLanguageCSG.html)
examples.

EBGeometry's value is negative inside the object and AMReX reads negative values as fluid, so the implicit function
flips the sign: the fluid is around the object (`Fluid::Outside`).

The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs: the geometry's pool is copied in one piece
into AMReX's arena (`DevicePool`), and the implicit function holds a view of each copy. Those parts, and the implicit
function itself (`ImplicitFunction`), are in the header the AMReX integrations share,
[`../Common/EBGeometry_AMReX.hpp`](../Common/EBGeometry_AMReX.hpp).

The mesh comes from the library's `common-3d-test-models` git submodule, inside this repository's
`Submodules/EBGeometry`: clone the repository with `--recurse-submodules`, or run
`git submodule update --init --recursive`. A mesh's fine features can cut a cell edge more than twice, which EB2 refuses
unless it may cover such cells, so the integration sets `eb2.cover_multiple_cuts = 1` unless the inputs say
otherwise.

Continuous integration builds and runs it on CPUs, in 3D with MPI, against AMReX 26.12. Its GPU builds are run by
hand: it was last compiled and run on an NVIDIA GPU (CUDA) in December 2026, against AMReX's development branch after
26.09 (commit `2ceecb347`), not yet against 26.12; it has not been run with HIP.

Compiling
---------

Install AMReX and point `AMREX_HOME` to it, then:

    make -s -j8 DIM=3
    make -s -j8 DIM=3 USE_CUDA=TRUE CUDA_ARCH=80      # or USE_HIP=TRUE AMD_ARCH=gfx90a

SYCL builds of AMReX are rejected at compile time: EBGeometry has no SYCL memory resource yet.

Running
-------

    mpirun -np 8 ./main3d.<something>.ex

Options (on the command line or in an inputs file):

* `n_cell = <integer>`: cells along the longest side of the domain around the object, whose cells are cubes (default 128).
* `max_grid_size = <integer>`: the largest box (default 32).
* `model = <string>`: the model (default `armadillo.ebg`).

It writes a plot file, `plt`, with the implicit function's value at every cell center in `level_set`: negative in
the fluid.
