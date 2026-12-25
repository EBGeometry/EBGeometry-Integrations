PackedBed
=========

A packed bed: the particles of the library's
`SphereClouds <https://ebgeometry.github.io/EBGeometry/ExampleSphereClouds.html>`_ example, packed as if in a
cylinder along y from 0 to 1 of radius 0.4, standing free without it in the fluid. Source:
`AMReX/PackedBed <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/AMReX/PackedBed>`_.

What it shows
-------------

The particles are in :file:`bed.csv`, one per line (the center's x, y and z, then the radius), which the model,
:file:`bed.ebg`, reads into a cloud of spheres (``spheres``): their union, with no fillets where particles nearly
touch. Its object is compiled into a ``Tape`` and handed to AMReX's ``EB2`` grid generation, and each cut cell is
labeled with the particle closest to its center, the part of the cloud that ``Tape::closestSurface()`` reports: its
line in the CSV file, the header and comments not counted.

The object is the particles and the fluid is around them, so the implicit function negates EBGeometry's value
(``Fluid::Outside``; see :doc:`../AMReX`). Particles that nearly touch leave gaps thinner than a cell, whose edges the
surface cuts more than twice, so the integration sets ``eb2.cover_multiple_cuts = 1`` unless the inputs say
otherwise.

Library features it uses
------------------------

* The ``.ebg`` language (``Language::read()``), with a cloud of spheres read from a CSV file: see
  `Language <https://ebgeometry.github.io/EBGeometry/Language.html>`_.
* `Tape <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Tape.html>`__, its
  ``signedDistance()`` and ``closestSurface()``, which names the part of a container (here, a particle of the cloud),
  on the host and in AMReX's GPU kernels.
* A ``Pool`` copied in one piece into AMReX's arena, through the shared header's ``DevicePool``.

It mirrors the library's `SphereClouds <https://ebgeometry.github.io/EBGeometry/ExampleSphereClouds.html>`_ example.

Building and running
--------------------

.. code-block:: bash

   make -s -j8 DIM=3
   mpirun -np 8 ./main3d.<something>.ex

Options (on the command line or in an inputs file):

* ``n_cell = <integer>``: cells along the longest side of the domain around the bed, whose cells are cubes
  (default 128).
* ``max_grid_size = <integer>``: the largest box (default 32).
* ``model = <string>``: the model (default :file:`bed.ebg`). It must label its particles ``particles``.

It writes a plot file, ``plt``, with each cut cell's closest particle in ``particle`` (-1 in the cells the surface
does not cut).

Continuous integration builds and runs it on CPUs; its GPU builds are run by hand (see :doc:`../AMReX`).
