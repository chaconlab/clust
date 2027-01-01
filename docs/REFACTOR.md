# Refactor record: clust

`clust` has no pre-refactor state of its own: the repository was created on 2026-12-21
to hold `EM_clust`, which until then sat in the frozen `sbg` tree with an Intel
makefile only (`icpx -O3 -inline-level=2`, `-static`) and a copy of the `cmdl` command-line
parser as its single dependency. There is no original standalone release of the program to
compare against, and no other chaconlab repository references it. It is now a single-source CMake
project whose only library dependency is `chacon::cli` from
[chaconlib](https://github.com/chaconlab/chaconlib) at a pinned commit, with a GCC flavor the
`sbg` tree never had and a golden test built from the original source.

## Baseline

| | |
|---|---|
| Original state | the first commit of this repository (2026-12-21); the code came from `EM_clust` in the frozen `sbg` tree, not from a commit of its own |
| Build before | an Intel makefile only, in the `sbg` tree: `icpx -O3 -inline-level=2`, linked `-static`, against the `sbg` copy of `cmdl` |
| Version now | `main`. On 2027-01-01 the history was squashed into a single commit, so the commits this record describes are no longer in git; they are identified below by date and content. |
| chaconlib pin | `b50a8ba` (`CLUST_CHACONLIB_TAG`) |

## What moved out

Nothing has moved out of this repository. It carries the same single source, `src/clust.cpp`,
that it was created with.

| What | Where | Why |
|---|---|---|
| the `cmdl` parser it depended on | chaconlib, then upstream TCLAP 1.2.5 fetched by chaconlib (`chacon::cli`) | one command-line parser for the whole family (2026-12-29) |

## Build system

One short `CMakeLists.txt` (CMake 3.16 minimum), out-of-source, one target.

- `CLUST_USE_ENV_FLAGS` is `OFF` by default and unsets `CXXFLAGS`, `CFLAGS`, `CPPFLAGS` and
  `LDFLAGS` before `project()`, because `project()` reads the environment during compiler
  detection and an unset placed below it would be inert. An active conda environment exports
  those variables, and a leaked `-march=native` changes results.
- `CLUST_INTEL` looks for `icpx` before `project()` and asserts after `project()` that
  `CMAKE_CXX_COMPILER_ID` matches `Intel`. Without the second check,
  `-DCLUST_INTEL=ON -DCMAKE_CXX_COMPILER=<g++>` would configure, apply the Intel flags and name
  the binary for the Intel variant while compiling with the wrong compiler.
- `CLUST_BIN_DIR` defaults to the tracked `bin/`; set it to build without overwriting the shipped
  `bin/clust_gcc`.
- The Intel flavor reproduces the old makefile (`-O3 -inline-level=2`, `-static`) and produces
  `clust`. The GCC flavor (`-O3 -Wall -fmessage-length=0`) is new and produces `clust_gcc`.
- No `-fp-model=precise` is added on the Intel flavor: it reproduces the old makefile, which did
  not set it, and the golden hashes are for the GCC build.

## Code changes

| Kind | Date |
|---|---|
| Repository created from the `sbg` source, `cmdl` replaced by chaconlib's parser, GCC flavor added | 2026-12-21 |
| Shipped GCC binary added (force-added; `.gitignore` excludes `bin/`) | 2026-12-23 |
| Rude and obscene wording removed from names and comments (taken through the chaconlib pin) | 2026-12-28 |
| Commented-out code removed (token-identical once comments are stripped) | 2026-12-29 |
| `main()` split into option parsing, clustering and output; the clustering loop, written twice for the threshold and fixed-count modes, became `assign_clusters()` | 2026-12-29 |
| Command-line parser unified on `chacon::cli` (upstream TCLAP 1.2.5) | 2026-12-29 |
| Shipped binary rebuilt from the current sources | 2026-12-30 |

## Behaviour changes

Nothing in this repository's own history can change an output. `tests/expected.sha256` was
written when the repository was created: the six hashes have never been regenerated, and the two
refactors that touched code (the `main()` split and the move to `chacon::cli`) each recorded the
golden check passing unchanged.

The six chaconlib pin updates taken on 2026-12-30 are for uniformity with the rest of the family. `clust` links `chacon::cli` only, so the library
fixes they carry (the `libpdb` heap overflow with long paths, the path length limits, the
`libnma` and `libpdb` corrections) do not reach this binary. Each pin update recorded
"Output does not change", and `bin/clust_gcc` has not been rebuilt since the rebuild of 2026-12-30.

## Bugs left in place

This repository has no `ISSUES.md`, and no defect was found in `src/clust.cpp` during the
refactor: the work here was the `main()` split and the parser swap, neither of which changed an
output. Nothing has been left broken and described as intended.

## How the refactor was verified

There is no `VERIFICATION.md` in this repository, and no original standalone program to check
against. The record instead is the golden test itself: `tests/expected.sha256` holds the hashes
produced by a build of the original `sbg` source with the `sbg` copy of `cmdl`, and the chaconlib
build matches them (checked when the repository was created, and again when the binary was added,
when `main()` was split and when the binary was rebuilt).

`tests/check.sh` generates the inputs with `tests/make_matrix.py` (12 points in three groups on a
plane), runs the program twice, with `-r 1.0` and with `-n 3`, and compares 6 files: the matrix,
the score file, and the two cluster outputs with their console output.

Not covered: the Intel flavor (the hashes are for the GCC build), the plain-text input matrix,
and any option outside the two runs above, in particular `--score_column` and `--rmsd_column`.

## Records elsewhere

- `../chaconlib/REPO_DESIGN.md`: repository layout, placement rules, pin table; the placement
  decision for `clust` is in "Placement of the sbg-only directories".
- `../chaconlib/DIVERGENCES.md`: verdict for every shared file whose copies had diverged.
- `ISSUES.md` and `VERIFICATION.md`: do not exist in this repository.
