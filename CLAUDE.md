# CLAUDE.md

Guidance for Claude Code (or any agent) working in EBGeometry-Integrations: programs that couple the EBGeometry
library to third-party codes (AMReX, Cabana on Kokkos, MPI), with their CI and their site. EBGeometry's own `CLAUDE.md`
(github.com/EBGeometry/EBGeometry) holds the general conventions this repository follows too (American English,
whitespace, the review and hand-over flow); where the two differ, this file applies here.

## Never, whatever is asked

* Merge a pull request, delete a branch (local or remote), or force-push `main`. Merging and deleting are for a human.
  A feature branch is force-pushed only with `--force-with-lease`, never over commits that were reviewed.
* Create a branch, a worktree, a pull request or another spin-off without the maintainer's explicit approval.
* Post `@claude review` on a pull request from a fork (the workflows ignore it there; the author runs it on the fork).

## How work is done

* **Worktrees:** each branch is developed in `../EBGeometry-Integrations.worktrees/<branch>`, never in the repository
  root; removing a worktree needs the maintainer's permission. Run `git submodule update --init --recursive` in it.
* **Pull requests** open as drafts, follow `.github/pull_request_template.md` (its checklist left unchecked), and carry
  labels from the existing set (`gh label list`; never a new label). A pull request is handed to the maintainer when
  CI's `CI passed` is green on its final head, the last `@claude review` has no blocking finding, and the READMEs and
  the site describe the final state. It is marked ready only when the maintainer asks.
* **Pushing:** only after checking that no rebase is in progress, the worktree is clean and the remote has not moved.
  Stage files by explicit path, never `git add <dir>` or `-A`.
* `main` is protected: pull requests only, `CI passed` required, linear history.

## The library pin

* `Submodules/EBGeometry` pins one commit of the library; every integration builds with it. The programs include
  `../../Submodules/EBGeometry/...` by relative path, and the build files default `EBGEOMETRY_HOME` to it.
* The pin moves by one pull request per library release (to the release's tag), which fixes in the same pull request
  whatever the release changed, so that CI passes with the new pin. A pull request that needs an unreleased library
  change pins the library's commit and says in its body what it waits for; it carries the `do not merge` label until
  the pin is on the library's `main`.
* A library change never waits for this repository: breakage here is fixed here, when the pin moves.

## Layout and CI

* One folder per code and program, `<Code>/<Name>` (`AMReX/Nozzle`, `MPI/SharedGeometry`); parts that several
  programs of a code share go in `<Code>/Common`. Each folder builds the way the code's own programs do (AMReX's GNU
  make with `AMREX_HOME`, CMake with `find_package()`), and its program checks what it can and exits non-zero on an
  error.
* `.github/workflows/CI.yml` builds and runs every integration on CPUs, at sizes that run in seconds, with the
  third-party versions in its `env:` block; third-party builds are kept in the Actions cache keyed on those versions
  (an install prefix, or ccache for AMReX's GNU make). `CI passed` is the job to require. GPU builds are run by hand
  and never in CI.
* Builds on the maintainer's machine run under the machine lock the session gives (`flock -s <lock> <cmd>`).
* A new integration needs, in the same pull request: its folder, a README (what it shows, the third-party versions
  it was built and run with, which of them CI runs, its GPU status, how to build and run it), a row in `README.md`,
  a page `Docs/<Code>/<Name>.rst` in the toctree of `Docs/index.rst` and its code's page, and a CI job.
* A third-party version bump changes `CI.yml`'s `env:` block, every README and page that states the version, and is
  built and run locally before the pull request.

## Documentation

* `Docs/` is a Sphinx site with the library's theme, accent and stylesheet, and the bar the three EBGeometry sites
  share (Library, Integrations, Benchmarks, in that order, the current site marked in `Docs/_static/my_theme.css`).
  Build it with `sphinx-build -W --keep-going Docs Docs/_build/html` and the pinned `Docs/requirements.txt`.
* The library's rules for its user guide apply: what an integration shows and how to use it; links to the library's
  documentation and its Doxygen pages (checked to exist) rather than copied source; no `literalinclude`; no measured
  numbers (timings, speed-ups); no history (state what is true now); American English.
