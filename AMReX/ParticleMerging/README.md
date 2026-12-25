AMReX/ParticleMerging
---------------------

Merging AMReX particles that are close. In each tile, a `PointCloudBVH` is built over the tile's particles, reading
their positions from AMReX's own array (a `FromTile` source, so nothing is copied). Each particle's nearest neighbor
in the tile comes from `nearestNeighbor()`, and every two particles that are each other's nearest neighbor and closer
than the merge distance are merged into one: the particle with the lower index takes the pair's mass, momentum and
center of mass, and the other is marked invalid, for `Redistribute()` to remove. Such pairs never share a particle,
so each is merged by one thread without locks. It mirrors the [`PointClouds`](https://ebgeometry.github.io/EBGeometry/ExamplePointClouds.html)
and [`ParticleNeighbors`](https://ebgeometry.github.io/EBGeometry/ExampleParticleNeighbors.html) examples.

Particles merge only with particles of their own tile: two close particles on either side of a tile's boundary are
not merged. One call merges each particle at most once; calling it again merges further.

The same code runs on CPUs and, in a CUDA or HIP build of AMReX, on GPUs. The BVH's pool takes its memory from
AMReX's main arena (`The_Arena()`), through the `MemoryResource` in the header the AMReX integrations share
([`../Common/EBGeometry_AMReX.hpp`](../Common/EBGeometry_AMReX.hpp), `ArenaResource`): device
memory in a GPU build, where `build()` runs on the device and reads the particles where they are. A GPU build of AMReX
reserves most of the device's memory for that arena when it starts, so the BVH allocates beside the particles rather
than from the GPU runtime. A tile's particle count changes as particles merge and move, so each call builds a new BVH
per tile rather than rebuilding one in place: the arena makes those allocations cheap.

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

* `n_cell = <integer>`: cells along each side of the unit cube, which is periodic (default 128).
* `max_grid_size = <integer>`: the largest box, and so the largest tile (default 32). Particles merge within a tile,
  so the tiles are the units of work: run with no more ranks than tiles.
* `particles_per_cell = <integer>`: particles at random places in every cell, each of mass 1 and at rest (default 32).
* `merge_distance = <real>`: the largest distance between two particles that merge (default 0.002).
* `plot = <0 or 1>`: whether to write the plot file (default 1). With the defaults it holds about 67 million particles twice.

It prints the number of merges, the time they took (the BVHs' builds, the queries, the merges and `Redistribute()`,
on the slowest rank) and the merges per second. It writes one plot file, `plt`, with the number of particles in each
cell before and after the merge, in `count_original` and `count_merged`, and both sets of particles, with their mass
and velocity: `original`, as they were before the merge, and `merged`.
