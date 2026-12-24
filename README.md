Integrations
============

This folder contains examples of using `EBGeometry` with third-party code:

* `MPI/` — uses `EBGeometry` under MPI: every rank holds the whole geometry, so its queries need no communication,
  and a node can hold one copy of it.
* `AMReX/` — couples `EBGeometry` signed distance functions to
  [AMReX](https://amrex-codes.github.io/amrex/)'s embedded-boundary grid generation, and merges its particles.
* `Cabana/` — moves the particles of [Cabana](https://github.com/ECP-copa/Cabana), on Kokkos, in a solid read from a
  model.

Unlike everything under `Examples/`, which is compiled and run on every pull request, nothing here is built as part
of `EBGeometry`'s continuous integration: a change to the third-party code (or to `EBGeometry` itself) can break an
integration without anyone noticing. Treat them as a starting point for your own integration.

MPI
---

| Folder | What it shows |
|---|---|
| `OctreeLevelSet` | Queries without communication: an adaptive octree whose roots are split among the ranks in Morton order; each rank refines its roots toward the surface of a model's tape and the interfaces between its regions, and stores the signed distance at each leaf's corners (and the region), and writes its leaves as a VTK file that ParaView and VisIt open. |
| `SharedGeometry` | Build once, one copy per node: rank 0 reads a model and compiles it into a tape; the other ranks rebuild the tape from its pool's bytes and its `Layout`, never reading the file, with one copy per node in an MPI shared-memory window (`MPI_Win_allocate_shared`) behind a `MemoryResource`. |

They need an MPI installation and nothing else, and read the model `Examples/LanguageCSG/solid.ebg` by default. Each
checks its own answers and exits with 1 on an error. They were last compiled and run in November 2026 with Open MPI
4.1.6, in `float` and `double`. See the README in each folder.

AMReX
-----

Three integrations read a `.ebg` model, compile it into a `Tape` and hand it to AMReX's embedded-boundary grid
generation as one wetted surface; the fourth merges AMReX particles through a `PointCloudBVH`:

| Folder | What it shows |
|---|---|
| `Nozzle` | The inside of a nozzle, its surfaces labeled `inlet`, `wall` and `outlet` in the model, and each cut cell given the boundary condition of the surface closest to it. |
| `MeshCSG` | The armadillo with a cylinder bored through it, the fluid around it, and the level set at every cell center. |
| `PackedBed` | The particles of the `SphereClouds` example, read from a CSV file and standing free, the fluid around them, and each cut cell labeled with its closest particle. |
| `ParticleMerging` | AMReX particles merged in pairs within each tile: each particle's nearest neighbor from a `PointCloudBVH` built where the particles are, and every two that are each other's nearest and closer than a merge distance merged into one. |

> [!IMPORTANT]
> The AMReX integrations are not built in continuous integration: that would require installing and maintaining a
> matching version of AMReX, a third-party project with its own release cadence. All of them were last compiled and run in December 2026,
> on CPUs and on an NVIDIA GPU (CUDA), against AMReX's development branch (26.09); they have not been run
> with HIP.
> Treat them as a starting point for your own integration.

`MeshCSG` reads a mesh from the `common-3d-test-models` git submodule: clone the repository with
`--recurse-submodules`, or run `git submodule update --init`.

The four share one header, [`AMReX/Common/EBGeometry_AMReX.hpp`](AMReX/Common/EBGeometry_AMReX.hpp): a
`MemoryResource` over an AMReX arena (`ArenaResource`), a pool copied into an arena where AMReX's kernels read it
(`DevicePool`), and AMReX's implicit function made from any EBGeometry shape (`ImplicitFunction`), which flips the
sign for a fluid around the object (`Fluid::Outside`). It is part of the integrations, not of the library: copy it
into your own code and change it as you need.

Each integration requires AMReX to be installed separately, with the environment variable `AMREX_HOME`
pointing to it; see the README in each example's own folder for exact build and run instructions.

Cabana
------

| Folder | What it shows |
|---|---|
| `ParticleFill` | Particles in a hopper read from a model, its surfaces labeled `wall` and `outlet`: seeded at random in its box and kept where they are inside it, then stepped under gravity, bouncing off the wall along its normal and removed at the outlet; written as a VTK file. |

Its header, [`Cabana/Common/EBGeometry_Kokkos.hpp`](Cabana/Common/EBGeometry_Kokkos.hpp), has the same parts for
Kokkos: a `MemoryResource` over a Kokkos memory space (`Resource`) and a pool copied there (`DevicePool`). It needs
Cabana and the Kokkos it was built with, and builds with CMake; see its README.

> [!IMPORTANT]
> The Cabana integration is not built in continuous integration. It was last compiled and run in December 2026 with
> Kokkos 4.7.01 and Cabana 0.7.0, on CPUs (OpenMP) and on an NVIDIA GPU (CUDA); it has not been run with HIP.

Contributed integrations
------------------------

Integrations with other codes are welcome, and we would love to see yours. Send it as a pull request from a fork of
the repository, in a folder of its own, `Integrations/<Code>/<Name>`, holding the program (kept to the basics of the
coupling), its build files and a README that says what it shows, the versions of the code it was built and run with,
and how to build and run it; and add a row to the table above. Like the others, it is not built in continuous
integration. An issue or a discussion asking for an integration with a code is welcome too.
