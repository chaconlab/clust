# clust

`clust` (EM_clust) clusters a set of models (for example loop conformations)
from their pairwise RMSD matrix and their scores: it takes the best-scored
model as a cluster head, assigns every model within the RMSD threshold to it,
and repeats. With `-n <N>` it adjusts the threshold until it finds N
clusters.

```
clust <matrix.bin> <clusters.txt> --score_file <scores.txt> [-r <rmsd_thr>] [-n <N>]
```

- `matrix.bin`: binary packed matrix, an `int` size followed by the upper
  triangle without the diagonal as `float` (row by row: for i, for j > i).
- `scores.txt`: one line per model; the score is read from column 2
  (`--score_column`) and the RMSD from column 4 (`--rmsd_column`).

## Quick start

This repository is private; the clone URL comes from the maintainers.

```bash
cd clust
cmake -S . -B build
cmake --build build -j
```

The GCC flavor builds one executable, `clust_gcc`, into `bin/`. That directory is tracked and
holds the shipped binary; `-DCLUST_BIN_DIR=<dir>` builds somewhere else instead.

```bash
python3 tests/make_matrix.py sim.bin scores.txt
bin/clust_gcc sim.bin clusters.txt -r 1.0 --score_file scores.txt
```

It writes `clusters.txt` in the working directory: the cluster heads and the models assigned to
each, from the 12-point test matrix.

chaconlib is fetched at configure time, so the first configure needs network. An existing
checkout can be used with `-DFETCHCONTENT_SOURCE_DIR_CHACONLIB=<path>`. It provides the
command-line parser (`chacon::cli`) and nothing else: `clust` links no other library.

## Requirements

| Dependency | Needed for | Notes |
|---|---|---|
| CMake 3.16+ | configure | `cmake_minimum_required(VERSION 3.16)` |
| C++ compiler | `clust` | g++ by default (the shipped binary comes from GCC 13); icpx with `CLUST_INTEL=ON` |
| chaconlib | `clust` | fetched by CMake `FetchContent` at `CLUST_CHACONLIB_TAG`; only `chacon::cli` is linked |
| Python 3 | the test only | `tests/make_matrix.py` writes the test inputs |

## Build options

| Option | Default | Effect |
|---|---|---|
| `CLUST_INTEL` | `OFF` | build with icpx using the flags of the old Intel makefile (`-O3 -inline-level=2`, linked `-static`); the executable is `clust` instead of `clust_gcc` |
| `CLUST_USE_ENV_FLAGS` | `OFF` | honour `CXXFLAGS`, `CFLAGS`, `CPPFLAGS` and `LDFLAGS` from the environment; off by default, and cleared before `project()`, so an active conda environment cannot silently change the build |
| `CLUST_BIN_DIR` | `<repo>/bin` | directory receiving the executable; the default is the tracked `bin/` |
| `CLUST_CHACONLIB_TAG` | `f76789b` | chaconlib commit fetched by `FetchContent` |

## Other flavors

Intel oneAPI, reproducing the only build the sbg tree had (the GCC flags are new):

```bash
cmake -S . -B build-intel -DCLUST_INTEL=ON
cmake --build build-intel -j
```

A build that leaves the shipped binary in `bin/` alone:

```bash
cmake -S . -B build -DCLUST_BIN_DIR=/tmp/clust-bin
cmake --build build -j
```

## Tests

```bash
ctest --test-dir build
```

or run the golden harness directly:

```bash
tests/check.sh bin/clust_gcc
```

It generates the inputs with `tests/make_matrix.py` (12 points in three groups on a plane),
clusters them with `-r 1.0` and with `-n 3`, and compares 6 files against `tests/expected.sha256`.
Those hashes come from a build of the original sbg source with the sbg copy of cmdl; the chaconlib
build matches them.
