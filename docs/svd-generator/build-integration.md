# Build integration

A register map can be generated once and checked in, or generated at build time from the SVD file.
For the latter, `cmake/svd2mmregmap.cmake` provides CMake functions.

## Generating at build time

```cmake
# the module is in bitfilled's cmake/ directory
list(APPEND CMAKE_MODULE_PATH "${bitfilled_SOURCE_DIR}/cmake")
include(svd2mmregmap)

bitfilled_svd2mmregmap_available(SVD2MMREGMAP_AVAILABLE)
if(SVD2MMREGMAP_AVAILABLE)
    set(REGMAP_DIR ${CMAKE_CURRENT_BINARY_DIR}/regmap)
    bitfilled_svd2mmregmap_generate(OUTPUT ${REGMAP_DIR}/my_device.hpp
        SVD ${CMAKE_CURRENT_SOURCE_DIR}/my_device.svd
        ARGS GPIOA RCC --enums --bitband
    )
    target_sources(firmware PRIVATE ${REGMAP_DIR}/my_device.hpp)
    target_include_directories(firmware PRIVATE ${REGMAP_DIR})
endif()
```

- `bitfilled_svd2mmregmap_available(<var>)` sets `<var>` to whether the generator can run: Python 3
  with the `cmsis-svd` package. It reports once if not.
- `bitfilled_svd2mmregmap_generate(OUTPUT <header> SVD <file> [ARGS <argument>...])` generates the
  header at build time, again when the SVD file or the generator changes. List the header among
  the sources of a target, so that it's generated before the target is compiled, and add its
  directory to the target's include directories. `ARGS` follow the SVD file on the generator's
  command line: the peripherals to generate, if any, then the [generator options](options.md).
- Set `Python3_EXECUTABLE` to select an interpreter, e.g. of a virtual environment with
  `tools/requirements.txt` installed.

`${bitfilled_SOURCE_DIR}` is set when bitfilled is added with `FetchContent`, CPM or
`add_subdirectory` (its `project()` sets it). The module isn't part of the installed package.

The [`svd_regmap` example](../../example/svd_regmap.cpp) is generated this way, from
[`example/svd/example_device.svd`](../../example/svd/example_device.svd), see
`example/CMakeLists.txt`.

## Golden tests

`bitfilled_svd2mmregmap_golden_test(NAME <name> SVD <file> GOLDEN <header> [ARGS <argument>...])`
adds two tests: `svd2mmregmap-generate-<name>` writes the header, and `svd2mmregmap-golden-<name>`
compares it with `GOLDEN` (ignoring line endings). bitfilled tests its generator this way; a project
can use it to notice when a generator update changes its register map.
