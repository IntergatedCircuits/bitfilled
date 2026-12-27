# Quick start

## Add the library

bitfilled is header-only and needs a C++20 compiler. With CMake, fetch it and link the
`bitfilled::bitfilled` target:

```cmake
include(FetchContent)
FetchContent_Declare(bitfilled
    GIT_REPOSITORY https://github.com/IntergatedCircuits/bitfilled.git
    GIT_TAG v0.1.0
)
FetchContent_MakeAvailable(bitfilled)

target_link_libraries(my_target PRIVATE bitfilled::bitfilled)
```

The other ways to use it (an installed package, a subdirectory, the single header, Zephyr,
MCUXpresso) are on the [installation](installation.md) page.

## Define fields

Derive a class from a containing type, which holds the storage, declare it the owner of its fields
with `BF_OWNER`, then declare the fields with their bit positions:

```cpp
#include <atomic>
#include <bitfilled.hpp>

struct flags : bitfilled::host_integer<unsigned>
{
    BF_OWNER(flags)                                     // must precede the bit fields
    BF_BITS(bool, 0) boolean;                           // bit 0
    BF_BITS(std::memory_order, 1, 3) enumerated;        // bits 1 to 3
    BF_BITSET(bool, 1, 16, 4) bitset BF_BITSET_POSTFIX; // 16 items of 1 bit, from bit 4
};
static_assert(sizeof(flags) == sizeof(unsigned)); // the fields take no space
```

- Bit ranges are inclusive and absolute: `1, 3` is bits 1, 2 and 3 of the storage.
- `BF_BITSET(TYPE, ITEM_SIZE, ITEM_COUNT, OFFSET)` declares an array of adjacent fields.
- `BF_BITSET_POSTFIX` is needed only for MSVC, and expands to nothing elsewhere. Write it if the
  code may be built with MSVC.

## Use them

Fields are read and written like members of their value type:

```cpp
flags f{};                  // all bits 0
f.boolean = true;
f.enumerated = std::memory_order_release;
f.bitset[3] = true;

bool b = f.boolean;         // reads as the value type
auto raw = static_cast<unsigned>(f); // the owner converts to its integer
```

The complete program, which also compares the layout with a standard bit field struct, is
[`example/hello_bitfilled.cpp`](../../example/hello_bitfilled.cpp).

## Next steps

- [Look and feel](look-and-feel.md): what bitfilled replaces, side by side.
- [Containing types](../users-guide/containing-types.md): protocol headers and hardware registers,
  not only host integers.
- [Safety features](safety.md): what the library rejects at compile time.
- [Examples](../examples.md): one complete program per topic.
