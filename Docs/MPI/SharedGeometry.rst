SharedGeometry
==============

One geometry built once and shared under MPI, with one copy of its memory per node. Source:
`MPI/SharedGeometry <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/MPI/SharedGeometry>`_.

What it shows
-------------

* **Build once.** Rank 0 reads a model (an ``.ebg`` file) and compiles its object into a ``Tape``, and freezes the
  pool they live in. The pool's size, its bytes and the tape's ``Layout`` (offsets into the pool, no address) are
  broadcast, and every rank rebuilds the tape with its ``(Layout, PoolLocation)`` constructor, on a pool made for the
  bytes with ``Pool::forImage()``. Only rank 0 reads the file: the other ranks neither read nor compile anything.
* **One copy per node.** The ranks of a node (``MPI_Comm_split_type`` with ``MPI_COMM_TYPE_SHARED``) share an MPI
  shared-memory window (``MPI_Win_allocate_shared``). A ``MemoryResource`` over the window backs the pool on each of
  them, so only the first rank of each node receives the bytes, and every rank of the node reads that one copy. This
  works because a pool holds offsets, which are valid at whatever address each process maps the window.

Every rank then evaluates the same points through the shared copy and compares the values with those of rank 0's own
build, bit for bit: every rank runs the same binary on the same bytes, so the values must be identical. The program
exits with 1 if any value differs.

On GPU nodes, each device still needs a copy of its own: freeze the shared pool and mirror it into device memory with
``Pool::mirror()``, as on one rank.

Library features it uses
------------------------

* `Pool <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Pool.html>`__: ``freeze()``,
  ``Pool::forImage()`` and ``location()``; see the library's
  `pool images <https://ebgeometry.github.io/EBGeometry/MemoryModel.html#sec-poolimage>`_.
* `Tape <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Tape.html>`__, its ``layout()`` and
  its ``(Layout, PoolLocation)`` constructor.
* A `MemoryResource <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1MemoryResource.html>`__
  of the integration's own, over an MPI shared-memory window.
* The ``.ebg`` language (``Language::read()``), on rank 0 only.

Building and running
--------------------

It needs an installation of MPI 3 or later.

.. code-block:: bash

   make                       # or: cmake -S . -B build && cmake --build build
   mpirun -n 4 ./SharedGeometry.ex
   mpirun -n 4 ./SharedGeometry.ex ../../Submodules/EBGeometry/Examples/LanguageDomains/cable/model.ebg

or ``make run NP=4``. Add ``--oversubscribe`` to Open MPI's ``mpirun`` to run more ranks than the machine has cores.
