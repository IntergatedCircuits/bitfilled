# Register maps

A register map describes a peripheral's registers as a struct of register types, placed at the
peripheral's address. Each register type derives from `mmreg` through a `BF_MMREG` macro, and
declares its fields with their access rights.

## A peripheral

The SysTick timer, found in most Arm Cortex-M MCUs:

```cpp
#include <bitfilled.hpp>

struct systick
{
    struct csr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(csr)
        BF_MMREGBITS(bool, r, 16) COUNTFLAG; // read-only in a read-write register
        BF_MMREGBITS(bool, rw, 2) CLKSOURCE;
        BF_MMREGBITS(bool, rw, 1) TICKINT;
        BF_MMREGBITS(bool, rw, 0) ENABLE;
    } CSR;
    struct rvr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(rvr)
        BF_MMREGBITS(std::uint32_t, rw, 0, 23) RELOAD;
    } RVR;
    struct cvr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(cvr)
        BF_MMREGBITS(std::uint32_t, rw, 0, 23) CURRENT; // any write clears it and COUNTFLAG
    } CVR;
    struct calib : BF_MMREG(std::uint32_t, r) // a read-only register: all its fields are read-only
    {
        BF_COPY_SUPERCLASS(calib)
        BF_MMREGBITS(bool, r, 31) NOREF;
        BF_MMREGBITS(bool, r, 30) SKEW;
        BF_MMREGBITS(std::uint32_t, r, 0, 23) TENMS;
    } CALIB;
};
static_assert(sizeof(systick) == 4 * sizeof(std::uint32_t));

inline auto& SYSTICK = *reinterpret_cast<volatile systick*>(0xE000'E010);
```

```cpp
SYSTICK.RVR.RELOAD = ticks - 1;
SYSTICK.CVR = 0;                // the whole register
SYSTICK.CSR.TICKINT = true;
SYSTICK.CSR.ENABLE = true;
if (SYSTICK.CSR.COUNTFLAG) { /* ... */ }
SYSTICK.CSR.COUNTFLAG = false;  // compile error: read-only field
SYSTICK.CALIB.TENMS = 0;        // compile error: read-only register
```

- The map is accessed through a `volatile` reference, so every field access is a register access.
  A field write reads the register, changes the field's bits, and writes it back, unless no other
  bit needs to be preserved (see [write actions](write-actions.md)).
- Registers are accessed as a whole, with their integer type, also when a field is in one byte.
- Register types use `BF_COPY_SUPERCLASS`, so they're written from integers (`SYSTICK.CVR = 0;`)
  and copied into snapshots (see [below](#snapshots)).

See [`example/systick.cpp`](../../example/systick.cpp), which runs on simulated registers in RAM on
a PC, and on the real ones on an Arm target.

## Access rights

The register macros take an access specifier:

| Access | `bitfilled::access` | Meaning |
|---|---|---|
| `rw` | `readwrite` | read and written |
| `r` | `read` | read only: writing is a compile error |
| `w` | `write` | written only: reading (and copying the register) is a compile error |
| `w1` | `writeonce` | only the first write after reset takes effect, see [write-once registers](write-actions.md#write-once-registers) |
| `rw1` | `read_writeonce` | readable, and only the first write after reset takes effect |

A field's access is limited by its register's: a `rw` field in a read-only register is read-only.
The values match the SVD access types, and the generator maps them one to one (see
[access semantics](../svd-generator/access-semantics.md)).

## Register macros

| Macro | Declares |
|---|---|
| `BF_MMREG(TYPE, ACCESS)` | the base of a register type: an `mmreg` of the integer `TYPE`, with the peripheral's operations |
| `BF_MMREG_MODWRITE(TYPE, ACCESS, ONE_TO, ZERO_TO[, ZERO_FILL])` | the same, with write-action bits, see [write actions](write-actions.md) |
| `BF_MMREGBITS(TYPE, ACCESS, BIT)` / `(TYPE, ACCESS, FIRST_BIT, LAST_BIT)` | a register field |
| `BF_MMREGBITSET(TYPE, ACCESS, ITEM_SIZE, ITEM_COUNT, OFFSET)` | a register field set |
| `BF_MMREGBITS_TYPE(TYPE, ACCESS, NAME, ...)` | a register field, whose type is also named `NAME` in the register |
| `BF_MMREG_RESERVED(WIDTH, SIZE)` | a gap of `SIZE` elements of `WIDTH` bytes between registers |

The macros select the bit field operations named `bf_mmr_ops` where the register is defined, so a
peripheral can switch all its registers to [bit-band access](operations.md#bit-banding) with one
declaration.

## Gaps between registers

Registers that aren't contiguous are separated by reserved space, which keeps the offsets right and
is inaccessible:

```cpp
struct periph
{
    struct cr : BF_MMREG(std::uint32_t, rw) { /* ... */ } CR; // offset 0x00
    BF_MMREG_RESERVED(4, 2)                                    // offsets 0x04, 0x08
    struct sr : BF_MMREG(std::uint32_t, r) { /* ... */ } SR;  // offset 0x0C
};
static_assert(sizeof(periph) == 0x10);
```

The reserved space can't be accessed, and it's zero-initialized like the registers, so a map with
gaps can also be placed in RAM, e.g. as simulated registers. Check the size of hand-written maps with
`sizeof`. Register types aren't standard-layout (their fields and their storage are members of
different classes), so `offsetof` on a register map is only conditionally supported, and compilers
warn about it.

## Registers sharing an address

Some registers have alternate layouts at the same address, e.g. a timer's capture/compare mode
register in output and input mode. Declare one register with a [view](groups-and-views.md) for each
layout, each with its own access rights. Registers of different sizes at the same address (word,
halfword and byte views) are members of an anonymous union.

## Snapshots

A readable register can be copied into a RAM snapshot with a single read, e.g. for registers with
read side effects, or to read several fields of one moment:

```cpp
periph::status s;
s = PERIPH.STATUS;          // one read
if (s.READY and not s.ERROR) { /* ... */ } // reads the copy, not the register
```

A snapshot is an ordinary, non-volatile object: its fields are read and written in RAM, and it's
stored back in one write, `PERIPH.CR = copy;`.

## Placing the map

The register map is a reference to a `volatile` struct at the peripheral's address:

```cpp
inline auto& GPIOA = *reinterpret_cast<volatile gpio*>(0x4002'0000);
```

- `inline` (C++17) gives every translation unit the same reference, defined in a header.
- The `reinterpret_cast` isn't a constant expression, so the reference isn't `constexpr`. Compilers
  fold the address into the accesses all the same.
- To test register code on a PC, point the reference at a `volatile` object in RAM instead, as the
  examples do under `#ifndef __arm__`.

The [SVD generator](../svd-generator/index.md) writes such maps for a whole device.

## Case study

[bluepill-can-bl](https://github.com/benedekkupper/bluepill-can-bl) uses bitfilled to cut down on
code size, see its report on the impact of
[bit-band register access](https://github.com/benedekkupper/bluepill-can-bl/blob/main/docs/bitband-analysis.md).
