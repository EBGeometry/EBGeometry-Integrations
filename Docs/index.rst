EBGeometry Integrations
=======================

The integrations are programs that couple the `EBGeometry library <https://ebgeometry.github.io/EBGeometry/>`_ to
third-party codes. Each shows one coupling, kept to its basics: what a user of that code needs to see to do it in
their own code.

* :doc:`AMReX <AMReX>`: EBGeometry geometry handed to AMReX's :cite:`AMReX2019` embedded-boundary grid generation,
  on CPUs and GPUs, and AMReX particles merged through an EBGeometry point cloud.
* :doc:`Cabana <Cabana>`: the particles of Cabana, on Kokkos, moving in a solid read from a model.
* :doc:`MPI <MPI>`: one geometry held by every MPI rank, so that its queries need no communication, built once and
  kept once per node.

How they relate to the library
------------------------------

EBGeometry is a header-only C++17 library with no dependencies. Its own
`examples <https://ebgeometry.github.io/EBGeometry/Examples.html>`_ need nothing else, and each shows one of its
features on its own. The integrations show the same features inside another code, which has its own build system,
its own memory and its own parallelism: an AMReX implicit function, a Kokkos memory space, an MPI shared-memory
window. Each integration's page names the library features it uses and the examples it mirrors.

The integrations live in a repository of their own,
`EBGeometry-Integrations <https://github.com/EBGeometry/EBGeometry-Integrations>`_, with their own continuous
integration, so that the library's pull requests do not need AMReX, Kokkos or Cabana to be installed. The library's
user guide lists them on its
`Integrations <https://ebgeometry.github.io/EBGeometry/Integrations.html>`_ page.

The library they build with
---------------------------

The library is a git submodule of the repository, :file:`Submodules/EBGeometry`, pinned to one commit of the
library. Every integration builds with that commit: the AMReX and Cabana programs include its headers by a path
relative to their folder, and the MPI programs' build files point ``EBGEOMETRY_HOME`` to it. Continuous integration
checks them against the same commit, and a pull request that moves the pin fixes what changed in the library.

Clone with the submodules (the :doc:`MeshCSG <AMReX/MeshCSG>` integration also reads a mesh from the library's own
``common-3d-test-models`` submodule):

.. code-block:: bash

   git clone --recurse-submodules https://github.com/EBGeometry/EBGeometry-Integrations.git

or, in a clone made without them, run ``git submodule update --init --recursive``. The models the MPI programs read
by default are the library's, in the submodule.

Building one
------------

Each integration is a folder, :file:`<Code>/<Name>`, with its program (:file:`main.cpp`), its build files and a
README with the full instructions. They build the way the third-party code's own programs do:

* the AMReX ones with AMReX's GNU make, given AMReX's sources in ``AMREX_HOME``;
* the Cabana one with CMake, given the installations of Kokkos and Cabana in ``CMAKE_PREFIX_PATH``;
* the MPI ones with GNU make or CMake, given an MPI installation.

Each folder can be copied out as a starting point: point its build at a copy of the EBGeometry library (the
include paths, or ``EBGEOMETRY_HOME``) and at the third-party code.

Continuous integration
----------------------

Every pull request and every push to ``main`` builds and runs every integration on CPUs: the AMReX ones in 3D, with
MPI, embedded boundaries and particles; the Cabana one with Kokkos's OpenMP backend; the MPI ones in ``float`` and
``double``, with GNU make and with CMake. The versions of the third-party codes are those each page states. GPU builds
are not part of continuous integration: each page says how its GPU builds were run by hand.

.. toctree::
   :maxdepth: 1
   :caption: AMReX

   AMReX
   AMReX/Nozzle
   AMReX/MeshCSG
   AMReX/PackedBed
   AMReX/ParticleMerging

.. toctree::
   :maxdepth: 1
   :caption: Cabana and Kokkos

   Cabana
   Cabana/ParticleFill

.. toctree::
   :maxdepth: 1
   :caption: MPI

   MPI
   MPI/OctreeLevelSet
   MPI/SharedGeometry

.. toctree::
   :maxdepth: 1
   :caption: Contributing

   Contributing

References
----------

.. bibliography::
