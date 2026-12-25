Cabana and Kokkos
=================

`Cabana <https://github.com/ECP-copa/Cabana>`_ is a particle library on `Kokkos <https://kokkos.org/>`_, whose kernels
run on the host or on a GPU from the same source.

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Integration
     - What it shows
   * - :doc:`Cabana/ParticleFill`
     - Particles in a hopper read from a model, its surfaces labeled ``wall`` and ``outlet``: seeded at random in its
       box and kept where they are inside it, then stepped under gravity, bouncing off the wall along its normal and
       removed at the outlet; written as a VTK file.

The shared header
-----------------

The header :file:`Cabana/Common/EBGeometry_Kokkos.hpp` has the same parts as the AMReX one (see :doc:`AMReX`), for
Kokkos, and is copied the same way:

* ``Resource<MemorySpace>``, a ``MemoryResource`` over a Kokkos memory space (``kokkos_malloc``), so that a build in
  a pool on it runs where that space is.
* ``DevicePool<MemorySpace>``, which freezes the host pool and, when the host cannot read the memory space, copies it
  there; its ``views()`` gives the object as a ``HostDevice``, whose ``shape()`` returns the copy for the side the code
  is compiled for.

Kokkos has no implicit-function protocol, so a kernel calls ``shape().signedDistance()``, ``closestSurface()`` and
the other queries itself, and keeps EBGeometry's sign convention: negative inside an object, positive outside it.

Building and running
--------------------

It needs Cabana and the Kokkos it was built with, and builds with CMake (``find_package(Cabana)``):

.. code-block:: bash

   cmake -S . -B build -DCMAKE_PREFIX_PATH=<install>
   cmake --build build
   ./ParticleFill.ex

For a CUDA backend, Kokkos's compiler wrapper is the compiler
(``-DCMAKE_CXX_COMPILER=<kokkos>/bin/nvcc_wrapper``). ``nvcc_wrapper`` passes ``--expt-relaxed-constexpr`` to
``nvcc``, so a CUDA build of the integration does not show whether EBGeometry still compiles without that flag; the
library's own CUDA builds do.

Versions
--------

Continuous integration builds and runs it with Kokkos 4.7.01 (its OpenMP backend) and Cabana 0.7.0. Its GPU builds
are run by hand: it was last compiled and run with Kokkos's CUDA backend on an NVIDIA GPU in December 2026, with those
versions. It has not been run with HIP.
