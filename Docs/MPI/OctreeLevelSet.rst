OctreeLevelSet
==============

An adaptive octree level set under MPI, with geometry queries that need no communication. Source:
`MPI/OctreeLevelSet <https://github.com/EBGeometry/EBGeometry-Integrations/tree/main/MPI/OctreeLevelSet>`_.

What it shows
-------------

A coarse grid of root cells covers the box of a model (an ``.ebg`` file). The roots are sorted by their Morton codes
(``SFC::Morton``) and cut into one contiguous run per rank, as an octree code such as p4est partitions its forest.
Every rank reads the model and compiles it into a ``Tape`` of its own, so it holds the whole geometry, and refines its
own roots, cell by cell, up to a maximum level.

A cell is judged by one function: the object's signed distance or, in a model with regions (an ``overlay``), the
function of the region at the cell's center (``Tape::signedDistance(p, region)``), whose zero contour is that region's
whole boundary, the object's surface and the interfaces with the other regions alike. A cell that boundary may pass
through is split into eight down to level 2, and below that while its corners do not predict its center: while the
mean of the function at its eight corners misses the value at its center by more than a tolerance times the cell's
side. On a flat part of the boundary the two agree and the cell stops; where it curves, they differ and the cells
refine further. Each leaf stores the object's signed distance at its eight corners and, for a model with regions,
the region at its center.

None of this asks another rank anything. The only communication is one reduction at the end, for the summary rank 0
prints: the leaves per level. The program also checks that the ranks' leaves cover the domain exactly once, and exits
with 1 if they do not.

The partition is static: each rank gets the same number of roots, but roots near the surface refine into many more
leaves than the others. A code that needs balance repartitions the leaves along the same Morton order after refining,
which this program leaves out. It runs on the host only, asking its tape one point at a time; refining on a device
would go level by level instead, evaluating all of a level's cell centers in one ``GPU::transform()`` call on a
mirrored pool.

Library features it uses
------------------------

* The ``.ebg`` language (``Language::read()``), with regions: see
  `Language <https://ebgeometry.github.io/EBGeometry/Language.html>`_.
* `Tape <https://ebgeometry.github.io/EBGeometry/doxygen/html/classEBGeometry_1_1Tape.html>`__, its
  ``signedDistance()``, the signed distance of a region and ``region()``.
* Morton codes (``SFC::Morton``) for the partition.

Building and running
--------------------

.. code-block:: bash

   make                       # or: cmake -S . -B build && cmake --build build
   mpirun -n 4 ./OctreeLevelSet.ex
   mpirun -n 4 ./OctreeLevelSet.ex ../../Submodules/EBGeometry/Examples/LanguageDomains/cable/model.ebg
   mpirun -n 4 ./OctreeLevelSet.ex --max-level 7 --tolerance 0.005

or ``make run NP=4``. ``--max-level N`` sets the maximum level (default 5, at most 10), and ``--tolerance X`` the
tolerance, relative to a cell's side (default 0.01; a smaller one refines more of the curved surface and
interfaces). The number of roots, the minimum level near a boundary and the safety factor are constants at the top of
:file:`main.cpp`.

Every rank writes its leaves as :file:`OctreeLevelSet_<rank>.vtu`, a VTK XML unstructured grid with its arrays
appended as raw binary: one hexahedron per leaf, with the level set ``levelset`` at its corners and the cell data
``level``, ``rank`` and, for a model with regions, ``region``. Rank 0 writes :file:`OctreeLevelSet.pvtu`, which lists
the pieces: open it in ParaView or VisIt. A contour of ``levelset`` at 0 shows the surface, and coloring by ``rank``
shows the partition. ``make clean`` removes the files.
