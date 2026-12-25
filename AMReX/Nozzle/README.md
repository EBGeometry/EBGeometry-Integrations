AMReX/Nozzle
------------

The inside of a converging-diverging nozzle, with a boundary condition on every cut cell. The model,
[`nozzle.ebg`](nozzle.ebg), turns a profile about the nozzle's axis (`revolve`) and labels the surfaces its edges
turn into: `inlet` (the disc at y = 0), `wall` (three edges, one label) and `outlet` (the disc at y = 2). Its object
is compiled into a `Tape` and handed to AMReX's EB2 grid generation, and each cut cell takes the condition of the
surface closest to its center: `Tape::closestSurface()` gives the surface's label, and the labels are looked up by
name in the model's index once, on the host. It mirrors the [`Lathe`](https://ebgeometry.github.io/EBGeometry/ExampleLathe.html) and
[`SurfaceLabels`](https://ebgeometry.github.io/EBGeometry/ExampleSurfaceLabels.html) examples.

The object is the inside of the nozzle, the space the fluid fills. EBGeometry's value is negative inside the object
and AMReX reads negative values as fluid, so the implicit function passes the value on as it is (`Fluid::Inside`).

The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs: the geometry's pool is copied in one piece
into AMReX's arena (`DevicePool`), and the implicit function holds a view of each copy. Those parts, and the implicit
function itself (`ImplicitFunction`), are in the header the AMReX integrations share,
[`../Common/EBGeometry_AMReX.hpp`](../Common/EBGeometry_AMReX.hpp).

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

* `n_cell = <integer>`: cells along the longest side of the domain around the nozzle, whose cells are cubes (default 128).
* `max_grid_size = <integer>`: the largest box (default 32).
* `model = <string>`: the model (default `nozzle.ebg`). It must label its surfaces `inlet`, `wall` and `outlet`.

It writes a plot file, `plt`, with each cut cell's condition in `condition`: 0 for the inlet, 1 for the wall and 2
for the outlet, -2 for a surface with none of these labels, and -1 in the cells the surface does not cut.
