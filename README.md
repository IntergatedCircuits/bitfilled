# ~~Bitfield~~ Bitfilled support for C++

[![CMake](https://github.com/IntergatedCircuits/bitfilled/actions/workflows/cmake-multi-platform.yml/badge.svg?branch=main)](https://github.com/IntergatedCircuits/bitfilled/actions/workflows/cmake-multi-platform.yml)
[![CodeQL](https://github.com/IntergatedCircuits/bitfilled/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/IntergatedCircuits/bitfilled/actions/workflows/codeql.yml)
[![Release](https://img.shields.io/github/v/release/IntergatedCircuits/bitfilled)](https://github.com/IntergatedCircuits/bitfilled/releases)

This header-only C++20 library provides a new, portable and more flexible way of manipulating bit-fields.
It's tested with GCC, Clang and MSVC, whose optimizers all remove its abstraction, and its register
accesses are checked on an emulated Cortex-M4.
As a 0.x release, its API may still change. [Feedback](https://github.com/IntergatedCircuits/bitfilled/discussions) is very welcome!

## Introduction

What makes bitfilled different from the language standard's [bit fields](https://en.cppreference.com/w/cpp/language/bit_field)?

1. **Portability** - regardless of platform or toolchain, the code behavior is the same
(**except MSVC**, which doesn't implement `[[no_unique_address]]`, and gets a [reduced feature set](docs/getting-started/compiler-support.md#msvc))
2. **Performance** - optimized binary is identical to standard bit fields
3. **Flexibility** - allows bit fields on custom types, bit field arrays, and customizing bit operations (e.g. bit-banding)

```cpp
#include <bitfilled.hpp>

// an IPv4 header: 20 bytes, big endian, bits numbered as in the RFC 791 diagram
struct ipv4_header : bitfilled::bytes<20, std::endian::big>
{
    BF_OWNER(ipv4_header)                                      // must precede the bit fields
    BF_BITS(std::uint8_t, 0, 3) version;                       // bits 0..3
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint8_t, 8, 13) dscp;
    BF_BITS(std::uint8_t, 14, 15) ecn;
    BF_BITS(std::uint16_t, 16, 31) total_length;
    BF_BITS(std::uint16_t, 32, 47) identification;
    BF_BITS(bool, 49) dont_fragment;                           // a single bit
    BF_BITS(bool, 50) more_fragments;
    BF_BITS(std::uint16_t, 51, 63) fragment_offset;            // spans two bytes
    BF_BITS(std::uint8_t, 64, 71) time_to_live;
    BF_BITS(std::uint8_t, 72, 79) protocol;
    BF_BITS(std::uint16_t, 80, 95) header_checksum;
    BF_BITS(std::uint32_t, 96, 127) source;
    BF_BITS(std::uint32_t, 128, 159) destination;
    BF_BITSET(std::uint8_t, 8, 4, 96) source_octets BF_BITSET_POSTFIX; // the same bits, as 4 octets
    BF_BITSET(std::uint8_t, 8, 4, 128) destination_octets BF_BITSET_POSTFIX;
};
static_assert(sizeof(ipv4_header) == 20); // can be copied from and to buffers as-is

ipv4_header header{};
header.version = 4;
header.dont_fragment = true;
header.source_octets[0] = 192;
```

The same works on host and packed integers, and on memory-mapped registers,
with their access rights checked at compile time, and write actions such as write-1-to-set or clear:

```cpp
// configuration of one GPIO pin (STM32F1), at the bit positions of pin 0
template <typename bf_ops>
struct pin_config
{
    BF_GROUP(pin_config);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) MODE;
    BF_MMREGBITS(std::uint8_t, rw, 2, 3) CNF;
};

struct gpio
{
    struct cr : BF_MMREGARRAY(std::uint32_t, rw, 2) // CRL, CRH
    {
        BF_COPY_SUPERCLASS(cr)
        BF_MMREGGROUPS(pin_config, rw, 16, 4, 8) PIN; // 16 groups, 4 bits apart, 8 per register
    } CR;
    struct idr : BF_MMREG(std::uint32_t, r)
    {
        BF_COPY_SUPERCLASS(idr)
        BF_MMREGBITSET(bool, r, 1, 16, 0) PIN;
    } IDR;
    struct odr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(odr)
        BF_MMREGBITSET(bool, rw, 1, 16, 0) PIN;
    } ODR;
    struct bsrr : BF_MMREG_MODWRITE(std::uint32_t, w, 0xFFFF'FFFF, 0) // writing 0 has no effect
    {
        BF_COPY_SUPERCLASS(bsrr)
        BF_MMREGBITSET_ACT(bool, w, set, 1, 16, 0) BS;
        BF_MMREGBITSET_ACT(bool, w, clear, 1, 16, 16) BR;
    } BSRR;
};
inline auto& GPIOC = *reinterpret_cast<volatile gpio*>(0x4001'1000);

GPIOC.CR.PIN[13].MODE = 2;       // PC13 (the Blue Pill LED): output, the index can be a variable
GPIOC.CR.PIN[13].CNF = 0;        // push-pull (the reset value would make it open-drain)
GPIOC.BSRR.BR.clear(13);         // a single store, drives the pin low
GPIOC.BSRR.BS.set(13);           // and high
bool high = GPIOC.IDR.PIN[13];
GPIOC.IDR.PIN[13] = true;        // compile error: read-only register
```

Register maps are generated from CMSIS-SVD files by the included [SVD generator](docs/svd-generator/index.md).

## Getting started

With CMake:

```cmake
include(FetchContent)
FetchContent_Declare(bitfilled GIT_REPOSITORY https://github.com/IntergatedCircuits/bitfilled.git GIT_TAG v0.2.0)
FetchContent_MakeAvailable(bitfilled)
target_link_libraries(my_target PRIVATE bitfilled::bitfilled)
```

Or download the [single header](https://github.com/IntergatedCircuits/bitfilled/tree/gh-pages/dist),
which Compiler Explorer can include directly:
`#include <https://raw.githubusercontent.com/IntergatedCircuits/bitfilled/gh-pages/dist/trunk/bitfilled.hpp>`.
Installed packages, Zephyr and MCUXpresso are covered in [installation](docs/getting-started/installation.md).

## Documentation

| | |
|---|---|
| **Getting started** | [Quick start](docs/getting-started/quick-start.md) · [Look and feel](docs/getting-started/look-and-feel.md) · [Safety features](docs/getting-started/safety.md) · [Avoiding register bugs](docs/getting-started/register-bugs.md) · [Installation](docs/getting-started/installation.md) · [Compiler support](docs/getting-started/compiler-support.md) · [FAQ](docs/getting-started/faq.md) |
| **User's guide** | [Containing types](docs/users-guide/containing-types.md) · [Fields](docs/users-guide/fields.md) · [Owners](docs/users-guide/owners.md) · [Builder](docs/users-guide/builder.md) · [Register maps](docs/users-guide/registers.md) · [Write actions](docs/users-guide/write-actions.md) · [Groups and views](docs/users-guide/groups-and-views.md) · [Register arrays](docs/users-guide/register-arrays.md) · [Atomic storage](docs/users-guide/atomic-storage.md) · [Operations](docs/users-guide/operations.md) · [Run-time bit ranges](docs/users-guide/runtime-bits.md) · [Bit field traits](docs/users-guide/bitfield-traits.md) · [Theory of operation](docs/users-guide/theory-of-operation.md) |
| **SVD generator** | [Overview](docs/svd-generator/index.md) · [Options](docs/svd-generator/options.md) · [Access semantics](docs/svd-generator/access-semantics.md) · [Build integration](docs/svd-generator/build-integration.md) · [Gap register](docs/svd-generator/gap-register.md) |
| **Reference** | [Examples](docs/examples.md) · [Macros](docs/reference/macros.md) · [Headers](docs/reference/headers.md) · [Concepts](docs/reference/concepts.md) · [Configuration](docs/reference/configuration.md) · [Glossary](docs/reference/glossary.md) |
| **Project** | [Contributing](docs/contributing.md) |

Start at the [documentation index](docs/index.md).

## Examples

The [example](example/) directory holds complete programs, one topic each, built by CI with GCC,
Clang and MSVC, and for Cortex-M4; see the [examples page](docs/examples.md) for the list.

## Versions

The [changelog](CHANGELOG.md) lists the changes of each [release](https://github.com/IntergatedCircuits/bitfilled/releases).
There is no compatibility promise before 1.0: a minor version (0.x) may break the API, which the
changelog points out, a patch version doesn't. From 1.0 on, versions follow
[Semantic Versioning](https://semver.org).

## License

The library is licensed under the [Mozilla Public License 2.0](LICENSE).
The examples are licensed under the [Apache License 2.0](example/LICENSE), so their code can be copied into projects freely.
