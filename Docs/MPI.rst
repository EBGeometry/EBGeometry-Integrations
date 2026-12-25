MPI
===

EBGeometry contains no MPI, and needs none. It is built for codes in which **every rank holds the whole geometry**:
a signed distance, a ray, a closest face or a region is then answered by the rank that asks, from its own copy, with
no communication. A domain-decomposed code keeps its own decomposition (of cells, of particles) and communicates what
it does anyway, such as ghost cells or particles that move to another rank; the geometry adds nothing to that.

The cost of replicating the geometry is memory: every rank holds a copy, so the memory a rank can spare limits the
size of the geometry, and a node with many ranks holds many identical copies. Two things reduce it, both with the
library's public calls:

* **Build once.** The geometry lives in a
  `Pool <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Pool.html>`__ (see the library's
  `memory model <https://ebgeometry.github.io/EBGeometry/MemoryModel.html>`_), which holds offsets rather than
  addresses, so its bytes are valid in any process. One rank builds the object (reads a mesh or a model, compiles a
  tape) and freezes its pool; the pool's size, its bytes and the object's ``Layout`` (offsets only) are broadcast.
  Every other rank receives the bytes into a pool made for them with ``Pool::forImage()`` and rebuilds the object from
  its layout and the pool's ``location()``, instead of reading and building it again (see the library's
  `pool images <https://ebgeometry.github.io/EBGeometry/MemoryModel.html#sec-poolimage>`_).
* **One copy per node.** A
  `MemoryResource <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1MemoryResource.html>`__ of
  your own, over an MPI shared-memory window (``MPI_Win_allocate_shared``), backs the pool on every rank of a node.
  Only one rank of the node receives the bytes, and every rank reads that copy, wherever the window is mapped in its
  process. A node then holds the geometry once, however many ranks run on it.

On a node with GPUs, each device still needs its own copy: freeze the pool and mirror it into device memory, as for
one process (see the library's `GPU builds <https://ebgeometry.github.io/EBGeometry/Building.html#sec-buildinggpu>`_).

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Integration
     - What it shows
   * - :doc:`MPI/OctreeLevelSet`
     - Queries without communication: an adaptive octree whose root cells are split among the ranks in Morton order,
       each rank refining its own roots toward the surface and the interfaces between regions from a tape of its own.
   * - :doc:`MPI/SharedGeometry`
     - Build once, one copy per node: rank 0 reads a model and compiles it into a tape, and the other ranks rebuild
       the tape from its pool's bytes and its layout, with one copy per node in a shared-memory window.

Building and running
--------------------

They need an MPI installation and nothing else (for example Open MPI or MPICH). Each folder builds with GNU make
(``mpicxx``) or with CMake (``find_package(MPI)``), and puts its program, :file:`<Name>.ex`, in the folder:

.. code-block:: bash

   make                       # PRECISION=float, ASSERTIONS=ON, EBGEOMETRY_HOME=... are optional
   cmake -S . -B build && cmake --build build      # -DEBGEOMETRY_PRECISION=float is optional
   mpirun -n 4 ./<Name>.ex

They read the classic CSG solid of the library's
`LanguageCSG <https://ebgeometry.github.io/EBGeometry/ExampleLanguageCSG.html>`_ example by default, from the
library's submodule, and any other ``.ebg`` model given as their first argument. Each checks its own answers and
exits with 1 on an error.

Versions
--------

Continuous integration builds both with GNU make and with CMake, in ``float`` and ``double``, and runs them with Open
MPI 4.1.6. They run on the host only.
