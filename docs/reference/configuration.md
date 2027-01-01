# Configuration

## `BITFILLED_ASSERT`

The run-time precondition check of the library: the item index of bit field sets, spans, group
arrays and register arrays. It defaults to `assert(EXPR)`, so it's off with `NDEBUG`.

Define it before including bitfilled to route failures to your own handler, or to disable the
check:

```cpp
#define BITFILLED_ASSERT(EXPR) ((EXPR) ? void() : my_fault_handler(__FILE__, __LINE__))
#include <bitfilled.hpp>
```

```cpp
#define BITFILLED_ASSERT(EXPR) ((void)0) // no index checks
```

- The check is done at the call site: the index entry points are forced inline, so a constant index
  folds away together with its check, even at `-Os`.
- In a constant expression (e.g. a [builder](../users-guide/builder.md) value), a failing check is a
  compile error, as `assert` (or your handler) isn't a constant expression. With the check disabled
  (or `NDEBUG` defined), that error is gone as well.
- It must be defined the same way in every translation unit of a program (as for any inline function
  in a header), e.g. in the build system (`-DBITFILLED_ASSERT(EXPR)=...`) or in a wrapper header.

## CMake options

| Option | Default | Purpose |
|---|---|---|
| `BITFILLED_INSTALL` | on when top-level | generate the install rules and the CMake package |
| `BITFILLED_TESTS` | on when top-level and not cross-compiling | build the unit tests (`test/`) |
| `BITFILLED_EXAMPLES` | on when top-level | build the examples (`example/`), and run the host ones as tests |
| `BITFILLED_REQUIRE_SVD_TESTS` | off | fail without the `cmsis-svd` Python package, instead of skipping the SVD generator's tests and example (used in CI) |
| `BITFILLED_COVERAGE` | off | measure the test coverage (GCC or Clang), reported by the `bitfilled-coverage` target |
| `BITFILLED_QEMU_TESTS` | off | build the Cortex-M4 firmware tests, run on QEMU; needs the `cmake/arm-none-eabi.cmake` toolchain |

When bitfilled is used from another project (`FetchContent`, `add_subdirectory`), all of them are off
by default. See [contributing](../contributing.md) for the tests.
