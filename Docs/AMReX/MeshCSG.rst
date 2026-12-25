MeshCSG
=======

A boolean of a mesh and a shape: the armadillo with a cylinder bored through its chest. Source:
`AMReX/MeshCSG <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/AMReX/MeshCSG>`_.

What it shows
-------------

The model, :file:`armadillo.ebg`, reads the mesh, stands it up and cuts the cylinder out of it (``difference``). Its
object is compiled into a ``Tape`` and handed to AMReX's ``EB2`` grid generation. The fluid is around the object, so
the implicit function negates EBGeometry's value (``Fluid::Outside``; see :doc:`../AMReX`).

The mesh comes from the library's ``common-3d-test-models`` git submodule, inside this repository's
:file:`Submodules/EBGeometry`: clone with ``--recurse-submodules``, or run
``git submodule update --init --recursive``. A mesh's fine features can cut a cell edge more than twice, which ``EB2``
refuses unless it may cover such cells, so the integration sets ``eb2.cover_multiple_cuts = 1`` unless the inputs say
otherwise.

Library features it uses
------------------------

* The ``.ebg`` language (``Language::read()``), with a mesh read from a file and a boolean: see
  `Language <https://ebgeometry.github.io/EBGeometry/Language.html>`_.
* `Tape <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Tape.html>`__ and its
  ``signedDistance()``, with a mesh signed distance function in it, on the host and in AMReX's GPU kernels.
* A ``Pool`` copied in one piece into AMReX's arena, through the shared header's ``DevicePool``.

It mirrors the library's `MeshCSG <https://ebgeometry.github.io/EBGeometry/ExampleMeshCSG.html>`_ and
`LanguageCSG <https://ebgeometry.github.io/EBGeometry/ExampleLanguageCSG.html>`_ examples.

Building and running
--------------------

.. code-block:: bash

   make -s -j8 DIM=3
   mpirun -np 8 ./main3d.<something>.ex

Options (on the command line or in an inputs file):

* ``n_cell = <integer>``: cells along the longest side of the domain around the object, whose cells are cubes
  (default 128).
* ``max_grid_size = <integer>``: the largest box (default 32).
* ``model = <string>``: the model (default :file:`armadillo.ebg`).

It writes a plot file, ``plt``, with the implicit function's value at every cell center in ``level_set``: negative in
the fluid.

Continuous integration builds and runs it on CPUs; its GPU builds are run by hand (see :doc:`../AMReX`).
