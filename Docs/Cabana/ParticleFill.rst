ParticleFill
============

Cabana particles in a solid read from a model. Source:
`Cabana/ParticleFill <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/Cabana/ParticleFill>`_.

What it shows
-------------

The model, :file:`hopper.ebg`, turns a profile about the y axis (``revolve``) into the inside of a hopper standing on
its outlet, and labels the surfaces its edges turn into: ``outlet`` (the small disc at y = 0) and ``wall`` (the cone,
the cylinder's side and the lid). Its object is compiled into a ``Tape``, and then:

#. **Fill.** Particles are seeded at random in the hopper's bounding box (``Cabana::createParticles``), and those
   inside it (a negative ``signedDistance()``) are kept, at rest.
#. **Step.** Each step moves every particle under gravity, along -y. A particle whose step would take it out of the
   hopper stays where it is, and the surface closest to where it would have gone decides what happens, from its label
   (``Tape::closestSurface()``): at the outlet the particle leaves and is removed (``Cabana::remove``); at the wall
   (or any other surface) its velocity is reflected along the surface's normal there (``EBGeometry::normal()``),
   keeping the restitution's share of its normal component, or, if it is not moving into that surface (at a sharp
   edge), it stops. The labels are looked up by name in the model's index once, on the host.
#. **Write.** The particles left, with their velocities, as a legacy VTK file, which ParaView and VisIt open.

The particles do not interact with each other. The same code runs on a host backend of Kokkos (Serial, OpenMP) and on
a CUDA or HIP one: the geometry's pool is copied in one piece into Kokkos's default memory space when the host cannot
read it (the shared header's ``DevicePool``; see :doc:`../Cabana`), and the kernels read the tape from that copy.

Library features it uses
------------------------

* The ``.ebg`` language (``Language::read()``), with ``revolve`` and surface labels: see
  `Language <https://ebgeometry.github.io/EBGeometry/Language.html>`_.
* `Tape <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Tape.html>`__, its
  ``signedDistance()`` and ``closestSurface()``, and ``normal()``, in Kokkos kernels on the host or a GPU.
* A `MemoryResource <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1MemoryResource.html>`__
  of the integration's own, over a Kokkos memory space, and a ``Pool`` copied into it.

It mirrors the library's `Lathe <https://ebgeometry.github.io/EBGeometry/ExampleLathe.html>`_ and
`SurfaceLabels <https://ebgeometry.github.io/EBGeometry/ExampleSurfaceLabels.html>`_ examples.

Building and running
--------------------

.. code-block:: bash

   cmake -S . -B build -DCMAKE_PREFIX_PATH=<install>
   cmake --build build
   ./ParticleFill.ex

Options, as ``name=value`` on the command line:

* ``model=<string>``: the model (default :file:`hopper.ebg`). It must label its surfaces ``wall`` and ``outlet``.
* ``particles=<integer>``: the particles seeded in the box (default 1000000), of which those inside are kept.
* ``steps=<integer>``: the steps (default 1000).
* ``dt=<real>``: the time step (default 0.001).
* ``restitution=<real>``: the share of its normal velocity a particle keeps at the wall (default 0.5).
* ``output=<string>``: the VTK file written (default :file:`particles.vtk`).

Kokkos's own options (``--kokkos-num-threads=8``, ``--kokkos-device-id=1``, ...) are read too.

Continuous integration builds and runs it with Kokkos's OpenMP backend; its GPU builds are run by hand (see
:doc:`../Cabana`).
