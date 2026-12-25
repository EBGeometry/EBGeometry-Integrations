AMReX/PackedBed
---------------

A packed bed: the 2,400 particles of the [`SphereClouds`](https://ebgeometry.github.io/EBGeometry/ExampleSphereClouds.html) example, packed as
if in a cylinder along y from 0 to 1 of radius 0.4, standing free without it in the fluid. The particles are in
[`bed.csv`](bed.csv), one per line (the center's x, y and z, then the radius), which the model,
[`bed.ebg`](bed.ebg), reads into a cloud of spheres (`spheres`): their union, with no fillets where particles
nearly touch. Its object is compiled into a `Tape` and handed to AMReX's EB2 grid generation, and each cut cell is
labeled with the particle closest to its center, the part of the cloud that `Tape::closestSurface()` reports: its
line in the CSV file, the header and comments not counted.

The object is the particles, and the fluid is around them. EBGeometry's value is negative inside the object and
AMReX reads negative values as fluid, so the implicit function negates the value (`Fluid::Outside`).

The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs: the geometry's pool is copied in one piece
into AMReX's arena (`DevicePool`), and the implicit function holds a view of each copy. Those parts, and the implicit
function itself (`ImplicitFunction`), are in the header the AMReX integrations share,
[`../Common/EBGeometry_AMReX.hpp`](../Common/EBGeometry_AMReX.hpp).

Particles that nearly touch leave gaps thinner than a cell, whose edges the surface cuts more than twice; EB2 refuses
such cells unless it may cover them, so the integration sets `eb2.cover_multiple_cuts = 1` unless the inputs say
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

* `n_cell = <integer>`: cells along the longest side of the domain around the bed, whose cells are cubes (default 128).
* `max_grid_size = <integer>`: the largest box (default 32).
* `model = <string>`: the model (default `bed.ebg`). It must label its particles `particles`.

It writes a plot file, `plt`, with each cut cell's closest particle in `particle` (-1 in the cells the surface does
not cut).
