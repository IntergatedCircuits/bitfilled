# Installation

bitfilled is header-only and needs a C++20 compiler (see [compiler support](compiler-support.md)).
Its include directory holds `bitfilled.hpp`, which includes everything, and the individual headers
in `bitfilled/` (see [headers](../reference/headers.md)).

## CMake

The library target is `bitfilled::bitfilled`. A second, independent target,
`bitfilled::bitfield_traits`, provides [`bitfield_traits.hpp`](../users-guide/bitfield-traits.md).

### FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(bitfilled
    GIT_REPOSITORY https://github.com/IntergatedCircuits/bitfilled.git
    GIT_TAG v0.2.0 # or main
)
FetchContent_MakeAvailable(bitfilled)
target_link_libraries(my_target PRIVATE bitfilled::bitfilled)
```

### CPM

```cmake
CPMAddPackage("gh:IntergatedCircuits/bitfilled@0.2.0")
target_link_libraries(my_target PRIVATE bitfilled::bitfilled)
```

### Subdirectory

With bitfilled as a git submodule or a copy in your source tree:

```cmake
add_subdirectory(external/bitfilled)
target_link_libraries(my_target PRIVATE bitfilled::bitfilled)
```

When bitfilled isn't the top-level project, its tests, examples and install rules are off, so it
adds nothing but its targets to your build. See [configuration](../reference/configuration.md#cmake-options)
for the options.

### Installed package

Install it once:

```sh
cmake -S . -B build && cmake --install build --prefix /path/to/prefix
```

and find it with `/path/to/prefix` in `CMAKE_PREFIX_PATH`:

```cmake
find_package(bitfilled CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE bitfilled::bitfilled)
```

The install rules are on when bitfilled is the top-level project, set `BITFILLED_INSTALL` to change
that. The package version is compatible with the same minor version (`SameMinorVersion`), as the
library is before 1.0.

## Single header

`bitfilled.hpp` is also published as a single header, generated from each commit of `main` and
each release tag, on the
[gh-pages branch](https://github.com/IntergatedCircuits/bitfilled/tree/gh-pages/dist):

- `dist/trunk/bitfilled.hpp`: the latest commit of `main`,
- `dist/<tag>/bitfilled.hpp`: a release, also attached to the
  [GitHub release](https://github.com/IntergatedCircuits/bitfilled/releases).

Download it into your project, or include it directly in Compiler Explorer, which fetches URL
includes:

```cpp
#include <https://raw.githubusercontent.com/IntergatedCircuits/bitfilled/gh-pages/dist/trunk/bitfilled.hpp>
```

To generate it locally, from a checkout:

```sh
pip install -r tools/requirements-single-header.txt
tools/single_header.py -o bitfilled.hpp
```

The single header doesn't contain `bitfield_traits.hpp`, which is independent of the library.

## Zephyr

The repository is a [Zephyr module](https://docs.zephyrproject.org/latest/develop/modules.html)
(`zephyr/module.yml`). Add it to your west manifest:

```yaml
manifest:
  projects:
    - name: bitfilled
      url: https://github.com/IntergatedCircuits/bitfilled
      revision: v0.2.0
      path: modules/lib/bitfilled
```

The module makes the `bitfilled::bitfilled` target available to the application's CMake:

```cmake
target_link_libraries(app PRIVATE bitfilled::bitfilled)
```

The application must be compiled as C++20 (`CONFIG_CPP=y`, `CONFIG_STD_CPP20=y`).

## MCUXpresso SDK

`mcux/module.yml` describes the repository as a module of an MCUXpresso SDK west workspace. It builds
from the same CMake file as the Zephyr module (`zephyr/CMakeLists.txt`), so the setup is the same:
add the repository to the workspace manifest, then link `bitfilled::bitfilled`.

## Without a build system

Add the `bitfilled/` directory of the repository (the one that holds `bitfilled.hpp`) to the include
path and compile with C++20 (`-std=c++20`, `/std:c++20`), or use the single header.
