Cabana/ParticleFill
-------------------

[Cabana](https://github.com/ECP-copa/Cabana) particles in a solid read from a model. The model,
[`hopper.ebg`](hopper.ebg), turns a profile about the y axis (`revolve`) into the inside of a hopper standing on its
outlet, and labels the surfaces its edges turn into: `outlet` (the small disc at y = 0) and `wall` (the cone, the
cylinder's side and the lid). Its object is compiled into a `Tape`, and then:

1. **Fill.** Particles are seeded at random in the hopper's bounding box (`Cabana::createParticles`), and those
   inside it (a negative `signedDistance()`) are kept, at rest.
2. **Step.** Each step moves every particle under gravity, along -y. A particle whose step would take it out of the
   hopper stays where it is, and the surface closest to where it would have gone decides what happens, from its label
   (`Tape::closestSurface()`): at the outlet the particle leaves and is removed (`Cabana::remove`); at the wall (or
   any other surface) its velocity is reflected along the surface's normal there (`EBGeometry::normal()`), keeping
   the restitution's share of its normal component, or, if it is not moving into that surface (at a sharp edge), it
   stops. The labels are looked up by name in the model's index once, on
   the host.
3. **Write.** The particles left, with their velocities, as a legacy VTK file, which ParaView and VisIt open.

It mirrors the [`Lathe`](https://ebgeometry.github.io/EBGeometry/ExampleLathe.html) and
[`SurfaceLabels`](https://ebgeometry.github.io/EBGeometry/ExampleSurfaceLabels.html) examples. The particles do not interact with each other.

The same code runs on a host backend of Kokkos (Serial, OpenMP) and on a CUDA or HIP one. The geometry's pool is
copied in one piece into Kokkos's default memory space when the host cannot read it (`DevicePool`), and the kernels
read the tape from that copy (`HostDevice::shape()`). Those parts are in the header
[`../Common/EBGeometry_Kokkos.hpp`](../Common/EBGeometry_Kokkos.hpp), with a `MemoryResource` over a Kokkos memory
space (`Resource`).

Continuous integration builds and runs it with Kokkos 4.7.01 (its OpenMP backend) and Cabana 0.7.0. Its GPU builds
are run by hand: it was last compiled and run with Kokkos's CUDA backend on an NVIDIA GPU in December 2026, with those
versions; it has not been run with HIP.

Compiling
---------

Install Kokkos and Cabana (built with that Kokkos), then configure with CMake, pointing it to them:

    cmake -S . -B build -DCMAKE_PREFIX_PATH=<install>
    cmake --build build

For a CUDA backend, Kokkos's compiler wrapper is the compiler:

    cmake -S . -B build -DCMAKE_PREFIX_PATH=<install> -DCMAKE_CXX_COMPILER=<kokkos>/bin/nvcc_wrapper

The program is `ParticleFill.ex`, in this folder. `nvcc_wrapper` passes `--expt-relaxed-constexpr` to `nvcc`, so this
build does not show whether EBGeometry still compiles without it.

Running
-------

    ./ParticleFill.ex

Options, as `name=value` on the command line:

* `model=<string>`: the model (default `hopper.ebg`). It must label its surfaces `wall` and `outlet`.
* `particles=<integer>`: the particles seeded in the box (default 1000000), of which those inside are kept.
* `steps=<integer>`: the steps (default 1000).
* `dt=<real>`: the time step (default 0.001).
* `restitution=<real>`: the share of its normal velocity a particle keeps at the wall (default 0.5).
* `output=<string>`: the VTK file written (default `particles.vtk`).

Kokkos's own options (`--kokkos-num-threads=8`, `--kokkos-device-id=1`, ...) are read too.
