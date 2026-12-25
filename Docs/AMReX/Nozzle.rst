Nozzle
======

The inside of a converging-diverging nozzle, with a boundary condition on every cut cell. Source:
`AMReX/Nozzle <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/AMReX/Nozzle>`_.

What it shows
-------------

The model, :file:`nozzle.ebg`, turns a profile about the nozzle's axis (``revolve``) and labels the surfaces its
edges turn into: ``inlet`` (the disc at y = 0), ``wall`` (three edges, one label) and ``outlet`` (the disc at y = 2).
Its object is compiled into a ``Tape`` and handed to AMReX's ``EB2`` grid generation, and each cut cell takes the
condition of the surface closest to its center: ``Tape::closestSurface()`` gives the surface's label, and the labels
are looked up by name in the model's index once, on the host.

The object is the inside of the nozzle, the space the fluid fills, so the implicit function passes EBGeometry's value
on as it is (``Fluid::Inside``; see :doc:`../AMReX`). The integration derives its own implicit function from the
shared header's ``ImplicitFunction``, adding the point query that gives a cut cell its condition.

Library features it uses
------------------------

* The ``.ebg`` language (``Language::read()``), with ``revolve`` and surface labels: see
  `Language <https://ebgeometry.github.io/EBGeometry/Language.html>`_.
* `Tape <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Tape.html>`__, its
  ``signedDistance()`` and ``closestSurface()``, on the host and in AMReX's GPU kernels.
* A ``Pool`` copied in one piece into AMReX's arena, through the shared header's ``DevicePool``.

It mirrors the library's `Lathe <https://ebgeometry.github.io/EBGeometry/ExampleLathe.html>`_ and
`SurfaceLabels <https://ebgeometry.github.io/EBGeometry/ExampleSurfaceLabels.html>`_ examples.

Building and running
--------------------

.. code-block:: bash

   make -s -j8 DIM=3
   mpirun -np 8 ./main3d.<something>.ex

Options (on the command line or in an inputs file):

* ``n_cell = <integer>``: cells along the longest side of the domain around the nozzle, whose cells are cubes
  (default 128).
* ``max_grid_size = <integer>``: the largest box (default 32).
* ``model = <string>``: the model (default :file:`nozzle.ebg`). It must label its surfaces ``inlet``, ``wall`` and
  ``outlet``.

It writes a plot file, ``plt``, with each cut cell's condition in ``condition``: 0 for the inlet, 1 for the wall and
2 for the outlet, -2 for a surface with none of these labels, and -1 in the cells the surface does not cut.

Continuous integration builds and runs it on CPUs; its GPU builds are run by hand (see :doc:`../AMReX`).
