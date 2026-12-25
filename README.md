EBGeometry Integrations
=======================

[![CI](https://github.com/EBGeometry/EBGeometry-Integrations/actions/workflows/CI.yml/badge.svg)](https://github.com/EBGeometry/EBGeometry-Integrations/actions/workflows/CI.yml)
[![Docs](https://github.com/EBGeometry/EBGeometry-Integrations/actions/workflows/docs.yml/badge.svg)](https://ebgeometry.github.io/EBGeometry-Integrations/)

Programs that couple the [EBGeometry](https://github.com/EBGeometry/EBGeometry) library to third-party codes:

* `AMReX/`: EBGeometry geometry handed to [AMReX](https://amrex-codes.github.io/amrex/)'s embedded-boundary grid
  generation, on CPUs and GPUs, and AMReX particles merged through an EBGeometry point cloud.
* `Cabana/`: the particles of [Cabana](https://github.com/ECP-copa/Cabana), on Kokkos, moving in a solid read from a
  model.
* `MPI/`: one geometry held by every MPI rank, so that its queries need no communication, built once and kept once
  per node.

The documentation, with a page per integration, is at <https://ebgeometry.github.io/EBGeometry-Integrations/>. The
library's own documentation is at <https://ebgeometry.github.io/EBGeometry/>.

Each integration is kept to the basics of the coupling: what a user of that code needs to see to do it in their own
code. Treat them as a starting point for your own integration.

The library they build with
---------------------------

EBGeometry is a git submodule of this repository, `Submodules/EBGeometry`, pinned to one commit of the library: every
integration here builds with that commit, and continuous integration checks them against it. Clone with the
submodules (the `MeshCSG` integration also reads a mesh from the library's own `common-3d-test-models` submodule):

    git clone --recurse-submodules https://github.com/EBGeometry/EBGeometry-Integrations.git

or, in a clone made without them, run `git submodule update --init --recursive`. A pull request moves the pin and
fixes what changed.

Continuous integration
----------------------

Every pull request and every push to `main` builds and runs every integration on CPUs (see
[`.github/workflows/CI.yml`](.github/workflows/CI.yml)):

* the AMReX integrations in 3D with MPI, embedded boundaries and particles, against AMReX at commit `2ceecb347`
  (its development branch after 26.09);
* the Cabana integration with Kokkos 4.7.01 (its OpenMP backend) and Cabana 0.7.0;
* the MPI integrations with Open MPI 4.1.6, in `float` and `double`, built both with GNU make and with CMake.

GPU builds are not part of continuous integration: each integration's README says how its GPU builds were run by
hand.

MPI
---

| Folder | What it shows |
|---|---|
| [`OctreeLevelSet`](MPI/OctreeLevelSet/README.md) | Queries without communication: an adaptive octree whose roots are split among the ranks in Morton order; each rank refines its roots toward the surface of a model's tape and the interfaces between its regions, stores the signed distance at each leaf's corners (and the region), and writes its leaves as a VTK file that ParaView and VisIt open. |
| [`SharedGeometry`](MPI/SharedGeometry/README.md) | Build once, one copy per node: rank 0 reads a model and compiles it into a tape; the other ranks rebuild the tape from its pool's bytes and its `Layout`, never reading the file, with one copy per node in an MPI shared-memory window (`MPI_Win_allocate_shared`) behind a `MemoryResource`. |

They need an MPI installation and nothing else, and read the library's `Examples/LanguageCSG/solid.ebg` by default.
Each checks its own answers and exits with 1 on an error.

AMReX
-----

Three integrations read a `.ebg` model, compile it into a `Tape` and hand it to AMReX's embedded-boundary grid
generation as one wetted surface; the fourth merges AMReX particles through a `PointCloudBVH`:

| Folder | What it shows |
|---|---|
| [`Nozzle`](AMReX/Nozzle/README.md) | The inside of a nozzle, its surfaces labeled `inlet`, `wall` and `outlet` in the model, and each cut cell given the boundary condition of the surface closest to it. |
| [`MeshCSG`](AMReX/MeshCSG/README.md) | The armadillo with a cylinder bored through it, the fluid around it, and the level set at every cell center. |
| [`PackedBed`](AMReX/PackedBed/README.md) | The particles of the library's `SphereClouds` example, read from a CSV file and standing free, the fluid around them, and each cut cell labeled with its closest particle. |
| [`ParticleMerging`](AMReX/ParticleMerging/README.md) | AMReX particles merged in pairs within each tile: each particle's nearest neighbor from a `PointCloudBVH` built where the particles are, and every two that are each other's nearest and closer than a merge distance merged into one. |

The four share one header, [`AMReX/Common/EBGeometry_AMReX.hpp`](AMReX/Common/EBGeometry_AMReX.hpp): a
`MemoryResource` over an AMReX arena (`ArenaResource`), a pool copied into an arena where AMReX's kernels read it
(`DevicePool`), and AMReX's implicit function made from any EBGeometry shape (`ImplicitFunction`), which flips the
sign for a fluid around the object (`Fluid::Outside`). It is part of the integrations, not of the library: copy it
into your own code and change it as you need.

Each needs AMReX's sources, with the environment variable `AMREX_HOME` pointing to them; see the README in each
folder.

Cabana
------

| Folder | What it shows |
|---|---|
| [`ParticleFill`](Cabana/ParticleFill/README.md) | Particles in a hopper read from a model, its surfaces labeled `wall` and `outlet`: seeded at random in its box and kept where they are inside it, then stepped under gravity, bouncing off the wall along its normal and removed at the outlet; written as a VTK file. |

Its header, [`Cabana/Common/EBGeometry_Kokkos.hpp`](Cabana/Common/EBGeometry_Kokkos.hpp), has the same parts for
Kokkos: a `MemoryResource` over a Kokkos memory space (`Resource`) and a pool copied there (`DevicePool`). It needs
Cabana and the Kokkos it was built with, and builds with CMake; see its README.

Contributing an integration
---------------------------

Integrations with other codes are welcome, and we would love to see yours. Send it as a pull request from a fork of
this repository, in a folder of its own, `<Code>/<Name>`, holding the program (kept to the basics of the coupling),
its build files and a README that says what it shows, the versions of the code it was built and run with, and how
to build and run it; add a row to the table above, a page to the documentation, and a job to continuous
integration that builds and runs it on CPUs. The full conventions are in
[Contributing an integration](https://ebgeometry.github.io/EBGeometry-Integrations/Contributing.html). An issue
asking for an integration with a code is welcome too.

License
-------

BSD-3-Clause, as the library; see [`LICENSE`](LICENSE).
