Contributing an integration
===========================

Integrations with other codes are welcome, and we would love to see yours. An issue asking for an integration with a
code is welcome too.

Send it as a pull request from a fork of
`EBGeometry-Integrations <https://github.com/EBGeometry/EBGeometry-Integrations>`_ into ``main``. Continuous
integration runs on the pull request, and it is merged once that passes and it has been reviewed. An AI review with
``@claude review`` runs on the fork, by its author with their own Claude account: this repository ignores it on a
pull request from a fork, so that its account is not spent on it and the fork's code does not run with its secrets.

What an integration holds
-------------------------

One folder per code and program, :file:`<Code>/<Name>` (:file:`AMReX/Nozzle`, :file:`MPI/SharedGeometry`), holding:

* **the program**, kept to the basics of the coupling: what a user of that code needs to see to do it themselves. It
  reads like the library's examples: the calls in the order a user writes them, with comments saying why. Parts that
  several programs of one code share go in :file:`<Code>/Common`, as a header that is part of the integrations, not of
  the library, for users to copy.
* **its build files**, in the build system the code's own programs use (AMReX's GNU make, CMake with
  ``find_package()``, ...). They find the library in this repository's submodule, :file:`Submodules/EBGeometry`, by a
  path relative to the folder, and the third-party code where its users install it (an environment variable or
  ``CMAKE_PREFIX_PATH``); no third-party code is copied into the repository.
* **a README** that says what it shows, the versions of the code it was built and run with, which of them continuous
  integration runs, how its GPU builds (if any) were run by hand, and how to build and run it, with its options and
  its output.
* its own inputs (a ``.ebg`` model, a data file), or a path to the library's models and meshes in the submodule.

Each source file carries an SPDX header with its license (BSD-3-Clause, as the library); the others are covered by
:file:`REUSE.toml`. The code is formatted with the library's :file:`.clang-format`. ``pre-commit install`` runs the
formatting, licensing and spelling checks on every commit, as continuous integration does.

EBGeometry is negative inside an object and positive outside it. A code that reads the opposite sign flips it at the
boundary between the two codes, in the integration, never by complementing the EBGeometry object.

What a pull request adds
------------------------

Besides the folder:

* a row in the table of its code in :file:`README.md`;
* a page in the documentation, :file:`Docs/<Code>/<Name>.rst`, listed in the toctree of :file:`Docs/index.rst` and in
  the table of its code's page (a new code gets a page of its own, :file:`Docs/<Code>.rst`). The page says what the
  integration shows, which library features it uses (linked to the library's documentation), the library examples it
  mirrors, and how to build and run it;
* a job in :file:`.github/workflows/CI.yml` that builds and runs it on CPUs, at sizes that run in seconds, with the
  third-party code it needs built once and kept in the Actions cache, keyed on its version, and a check that it wrote
  what it writes. GPU builds stay manual, said in its README.

The documentation builds with the same Sphinx and theme as the library's, with warnings as errors:

.. code-block:: bash

   python3 -m pip install -r Docs/requirements.txt
   sphinx-build -W --keep-going Docs Docs/_build/html

It follows the library's rules for its user guide: it explains what an integration shows and how to use it, links to
the code rather than copying it (no ``literalinclude``), states no measured numbers (no timings or speed-ups), keeps
no history (a page states what is true now), and is written in American English.

Moving the library's pin
------------------------

The submodule pins one commit of the library. A pull request that moves it (to a new release, or to a commit with a
change the integrations need) fixes in the same pull request whatever the library's change broke, so that every
integration builds and runs with the commit it pins.

.. code-block:: bash

   git -C Submodules/EBGeometry fetch --tags origin
   git -C Submodules/EBGeometry checkout <tag or commit>
   git add Submodules/EBGeometry
