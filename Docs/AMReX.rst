AMReX
=====

`AMReX <https://amrex-codes.github.io/amrex/>`_ :cite:`AMReX2019` is a framework for block-structured adaptive mesh
refinement, whose ``EB2`` module generates embedded-boundary grids from an implicit function. Three of the AMReX
integrations read a ``.ebg`` model (see the library's
`language <https://ebgeometry.github.io/EBGeometry/Language.html>`_), compile its object into a ``Tape`` and hand it to
``EB2`` as an implicit function, on a domain around the object's box with cubic cells; each is one wetted surface,
the boundary of the fluid. The fourth merges AMReX particles through a ``PointCloudBVH``.

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Integration
     - What it shows
   * - :doc:`AMReX/Nozzle`
     - The inside of a nozzle, its surfaces labeled ``inlet``, ``wall`` and ``outlet`` in the model, and each cut
       cell given the boundary condition of the surface closest to it.
   * - :doc:`AMReX/MeshCSG`
     - The armadillo with a cylinder bored through it, the fluid around it, and the level set at every cell center.
   * - :doc:`AMReX/PackedBed`
     - The particles of the library's ``SphereClouds`` example, read from a CSV file and standing free, the fluid
       around them, and each cut cell labeled with its closest particle.
   * - :doc:`AMReX/ParticleMerging`
     - AMReX particles merged in pairs within each tile, through each particle's nearest neighbor from a
       ``PointCloudBVH`` built where the particles are.

The sign convention
-------------------

Everything in EBGeometry is negative inside an object and positive outside it, and AMReX reads negative values as
fluid. Where the fluid fills the object (the inside of a nozzle), the implicit function returns EBGeometry's value as
it is; where the fluid is around the object (the armadillo, a bed's particles), it returns the negated value. The
sign is flipped at the boundary between the two codes, never by complementing the EBGeometry object.

The shared header
-----------------

The four share one header, :file:`AMReX/Common/EBGeometry_AMReX.hpp`, which is part of the integrations and not of
the library: copy it into your own code and change it as you need. It holds:

* ``ArenaResource``, a ``MemoryResource`` that takes EBGeometry's memory from an AMReX arena (``The_Arena()`` by
  default): device memory in a GPU build, beside AMReX's own data, and host memory otherwise.
* ``DevicePool``, which freezes the pool the object was built in and, in a GPU build, copies it in one piece into an
  arena (see the library's
  `GPU builds <https://ebgeometry.github.io/EBGeometry/Building.html#sec-buildinggpu>`_). Its ``views()`` gives the
  object twice, as a view of each copy, in a ``HostDevice``, whose ``shape()`` returns the one for the side the code
  is compiled for.
* ``ImplicitFunction``, AMReX's implicit function made from any EBGeometry shape and a ``Fluid`` (``Inside`` or
  ``Outside``): the sign is flipped there and nowhere else. It derives from ``amrex::GPUable``, so the same code runs
  on CPUs and, in a CUDA or HIP build of AMReX, on GPUs. An integration derives from it to add its own point queries
  (a surface's condition, a particle).

The geometry lives in an EBGeometry ``Pool`` (see the library's
`memory model <https://ebgeometry.github.io/EBGeometry/MemoryModel.html>`_), which must outlive the grid generation;
AMReX keeps a copy of the implicit function until ``EB2::IndexSpace::clear()``, and the implicit function holds the
object by value. A SYCL build of AMReX is rejected at compile time, since EBGeometry has no SYCL memory resource.

A mesh's fine features, and particles that nearly touch, can cut a cell edge more than twice, which ``EB2`` refuses
unless it may cover such cells, so :doc:`AMReX/MeshCSG` and :doc:`AMReX/PackedBed` set
``eb2.cover_multiple_cuts = 1`` unless the inputs say otherwise.

Building and running
--------------------

The AMReX integrations build with AMReX's GNU make, which compiles AMReX's sources along with the program: point
``AMREX_HOME`` to them (it defaults to :file:`amrex` beside this repository), then, in an integration's folder:

.. code-block:: bash

   make -s -j8 DIM=3
   make -s -j8 DIM=3 USE_CUDA=TRUE CUDA_ARCH=80      # or USE_HIP=TRUE AMD_ARCH=gfx90a
   mpirun -np 8 ./main3d.<something>.ex

Each takes its options on the command line or in an inputs file (``n_cell``, ``max_grid_size``, ``model``, ...) and
writes an AMReX plot file, ``plt``; each page lists them.

Versions
--------

Continuous integration builds and runs the four on CPUs, in 3D with MPI, against AMReX 26.12. Their GPU builds are
run by hand: they were last compiled and run on an NVIDIA GPU (CUDA) in December 2026, against AMReX's development
branch after 26.09 (commit ``2ceecb347``), not yet against 26.12. They have not been run with HIP.
