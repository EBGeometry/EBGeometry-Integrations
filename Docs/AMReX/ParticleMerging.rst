ParticleMerging
===============

Merging AMReX particles that are close. Source:
`AMReX/ParticleMerging <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/AMReX/ParticleMerging>`_.

What it shows
-------------

In each tile, a ``PointCloudBVH`` is built over the tile's particles, reading their positions from AMReX's own array
(a ``FromTile`` source, so nothing is copied). Each particle's nearest neighbor in the tile comes from
``nearestNeighbor()``, and every two particles that are each other's nearest neighbor and closer than the merge
distance are merged into one: the particle with the lower index takes the pair's mass, momentum and center of mass,
and the other is marked invalid, for ``Redistribute()`` to remove. Such pairs never share a particle, so each is
merged by one thread without locks.

Particles merge only with particles of their own tile: two close particles on either side of a tile's boundary are
not merged. One call merges each particle at most once; calling it again merges further.

The BVH's pool takes its memory from AMReX's main arena (``The_Arena()``), through the shared header's
``ArenaResource`` (see :doc:`../AMReX`): device memory in a GPU build, where ``build()`` runs on the device and reads
the particles where they are. A GPU build of AMReX reserves most of the device's memory for that arena when it
starts, so the BVH allocates beside the particles rather than from the GPU runtime. A tile's particle count changes
as particles merge and move, so each call builds a new BVH per tile rather than rebuilding one in place: the arena
makes those allocations cheap.

Library features it uses
------------------------

* `PointCloudBVH <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1PointCloudBVH.html>`__,
  built where its pool is (on the device in a GPU build) from a source that reads the positions in place, and its
  ``nearestNeighbor()``.
* A `MemoryResource <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1MemoryResource.html>`__
  of the integration's own, over an AMReX arena.

It mirrors the library's `PointClouds <https://ebgeometry.github.io/EBGeometry/ExamplePointClouds.html>`_ and
`ParticleNeighbors <https://ebgeometry.github.io/EBGeometry/ExampleParticleNeighbors.html>`_ examples.

Building and running
--------------------

.. code-block:: bash

   make -s -j8 DIM=3
   mpirun -np 8 ./main3d.<something>.ex

Options (on the command line or in an inputs file):

* ``n_cell = <integer>``: cells along each side of the unit cube, which is periodic (default 128).
* ``max_grid_size = <integer>``: the largest box, and so the largest tile (default 32). Particles merge within a
  tile, so the tiles are the units of work: run with no more ranks than tiles.
* ``particles_per_cell = <integer>``: particles at random places in every cell, each of mass 1 and at rest
  (default 32).
* ``merge_distance = <real>``: the largest distance between two particles that merge (default 0.002).
* ``plot = <0 or 1>``: whether to write the plot file (default 1).

It prints the number of merges, the time they took and the merges per second. It writes one plot file, ``plt``, with
the number of particles in each cell before and after the merge, in ``count_original`` and ``count_merged``, and both
sets of particles, with their mass and velocity: ``original``, as they were before the merge, and ``merged``.

Continuous integration builds and runs it on CPUs; its GPU builds are run by hand (see :doc:`../AMReX`).
