# Contributing

Feedback, questions and ideas are welcome in the
[discussions](https://github.com/IntergatedCircuits/bitfilled/discussions). Report security
vulnerabilities as described in [SECURITY.md](../SECURITY.md), not in public issues.

[`AGENTS.md`](../AGENTS.md) holds the rules of the code base, for humans and coding agents alike:
the constraints on containing types, descriptors and operations that keep the library correct. Read
it before changing the library.

## Building and testing

```sh
cmake --workflow --preset gcc
```

This configures, builds and tests in `build/gcc`. The steps can also be run one by one:

```sh
cmake --preset gcc
cmake --build --preset gcc
ctest --preset gcc
```

The presets are `gcc`, `clang`, [`qemu`](#firmware-tests-on-qemu) and [`coverage`](#coverage)
(`CMakePresets.json`, needs CMake 3.25). To change one, e.g. to use `clang++-20`, define a preset that
inherits it in `CMakeUserPresets.json`, which git ignores. Older CMake versions (from 3.21) build
without them:

```sh
cmake -S . -B build/gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build/gcc
ctest --test-dir build/gcc --output-on-failure
```

The test suite (`test/`, with [boost.ut](https://github.com/boost-ext/ut)) contains:

- the unit tests of each header (`bitfilled-test`), and the index checks in their own executable
  (`bitfilled-index-check-test`, which customizes `BITFILLED_ASSERT`);
- the tests of atomic storage again with ThreadSanitizer (`bitfilled-atomic-tsan-test`), where it
  works;
- header self-sufficiency checks: each header compiled on its own, with its usage file from
  `test/header_check/`;
- the single header check (`bitfilled-single-header-check`), when `quom` is installed
  (`pip install -r tools/requirements-single-header.txt`);
- the SVD generator's golden output tests, when `cmsis-svd` is installed
  (`pip install -r tools/requirements.txt`); CI sets `BITFILLED_REQUIRE_SVD_TESTS`, which makes its
  absence an error;
- the package tests (`bitfilled-package-install-test`, `bitfilled-package-subdirectory-test`): the
  project in `test/package/`, which uses bitfilled with `find_package` and `add_subdirectory`;
- the [examples](examples.md), which run as tests that match their whole output.

### Firmware tests on QEMU

The host tests check the value that a field write produces. The QEMU tests check what the host can't
see: the bus accesses of field writes (skipped reads, write-1-to-clear flags kept, bit-band), on an
emulated Cortex-M4, and atomic storage shared with an interrupt handler. They need `arm-none-eabi-gcc`, `qemu-system-arm` and Python 3:

```sh
cmake --workflow --preset qemu
```

The expected accesses of each case are in `test/qemu/check_trace.py`, keep them in sync with the
cases in `test/qemu/main.cpp`. See [`test/qemu/README.md`](../test/qemu/README.md).

### MSVC from WSL

`tools/wsl-msvc.sh` builds and tests with the MSVC toolchain of the Windows host (Visual Studio 2022
or later with the C++ workload). Pass `--fresh` to reconfigure, `--build-type Debug` for a debug
build, and ctest arguments after `--`.

### Coverage

With GCC or Clang, gcovr 8 or later (and `llvm-cov` with Clang):

```sh
cmake --workflow --preset coverage
```

The report is in `build/coverage/coverage/` (`index.html`, Cobertura `coverage.xml`).

## Guidelines

- **Examples** are self-contained single files that include only `<bitfilled.hpp>` and standard
  headers, licensed Apache-2.0 (`// SPDX-License-Identifier: Apache-2.0` first). Host examples list
  their expected output in `example/CMakeLists.txt`; keep it in sync with their `printf`s. Mark
  examples that need features MSVC lacks with `NO_MSVC`, and add new ones to the
  [examples table](examples.md).
- **Formatting** follows `.clang-format`, and the code is checked with `.clang-tidy`.
- **CMake helpers** live in `cmake/`; keep the generic ones (`header_check.cmake`,
  `coverage.cmake`) free of bitfilled names and paths.
- **Documentation** is in `docs/`. A change to the library's behavior updates the page that
  describes it.

## The single header

`tools/single_header.py` amalgamates `bitfilled.hpp` with quom, adding the version banner and the
include guard. CI publishes it to the `gh-pages` branch on every push to `main` and on every `v*`
tag, from the same build that tests it.

## Releases

A change that users notice adds an entry to the `Unreleased` section of
[`CHANGELOG.md`](../CHANGELOG.md), under `Changed` or `Removed` with how to migrate if it breaks the
API. To release version X.Y.Z:

1. Set the version in `CMakeLists.txt` and `bitfilled/bitfilled/version.hpp` (the tests compare
   them), and rename the `Unreleased` section to `[X.Y.Z] - <date>`.
2. Push the tag `vX.Y.Z`. The release workflow checks it against the version, and creates the GitHub
   release with the changelog section and the single header.
