# Bit fields and bit field sets

There are two kinds of fields:

1. **Bit fields**, which take a contiguous bit range of the storage.
2. **Bit field sets**, adjacent bit fields of the same width, organized into an array indexed at
   run time.

```cpp
#include <bitfilled.hpp>

struct myint : bitfilled::host_integer<unsigned>
{
    BF_OWNER(myint)                                     // must precede the bit fields
    BF_BITS(bool, 0) boolean;                           // 1 bit at offset 0
    BF_BITS(std::memory_order, 1, 3) enumerated;        // 3 bits at offset 1
    BF_BITSET(bool, 1, 16, 4) bitset BF_BITSET_POSTFIX; // 16 * 1 bits at offset 4
};
```

| Macro | Declares |
|---|---|
| `BF_BITS(TYPE, BIT)` | a field of 1 bit |
| `BF_BITS(TYPE, FIRST_BIT, LAST_BIT)` | a field of the bits `FIRST_BIT` to `LAST_BIT`, inclusive |
| `BF_BITSET(TYPE, ITEM_SIZE, ITEM_COUNT, OFFSET)` | `ITEM_COUNT` items of `ITEM_SIZE` bits, the first from bit `OFFSET` |

Registers have their own macros, which also take the field's access rights (`BF_MMREGBITS`,
`BF_MMREGBITSET`), see [register maps](registers.md). All macros are listed in the
[macro reference](../reference/macros.md).

The macros keep declarations short: behind them, `BF_BITS(TYPE, ...)` is
`[[no_unique_address]] bitfilled::bitfield<TYPE, bf_ops, ...>`, an empty member which reads and
writes its owner's storage (see [theory of operation](theory-of-operation.md)).

## Value types

A field's value type is the type it's read as and written from:

- `bool`, for a field of exactly 1 bit;
- any integer type, as wide as the field or wider;
- an enumeration (scoped or not), as wide as the field or wider.

Signed fields narrower than their type are sign extended when read. A value wider than its field is
truncated when written, as with standard bit fields.

## Positions

Field positions are absolute bit numbers of the storage, not offsets from the previous field. The
bit numbering is that of the [containing type](containing-types.md): bit 0 is the least significant
bit of integers and registers, and of `bytes` it depends on the endianness.

As positions are absolute, fields can overlap one another, e.g. a 16-bit field and its two halves.
Avoid declaring the same field twice (the same value type at the same position): the two would have
the same type, and the owner would grow, which `BF_OWNER` rejects (see
[owners](owners.md#layout-checks)).

## Reading and writing

Fields are accessed as members of their value type:

```cpp
myint x{};
x.boolean = true;                          // write
bool b = x.boolean;                        // read
x.enumerated = std::memory_order_acquire;
if (x.enumerated == std::memory_order_acquire) { /* ... */ }
x.boolean = static_cast<bool>(y.boolean);  // the value of a field of another object
x.boolean = y.boolean;                     // the same: assigning a field copies its value
```

- Only plain assignment is provided: `x.count = x.count + 1;`, not `x.count += 1;`. Assignments
  don't chain.
- A field can't be copied out of its owner: `auto v = x.boolean;` doesn't compile, see the
  [FAQ](../getting-started/faq.md#why-doesnt-auto-v--objfield-compile). Generic code (formatting
  libraries, test frameworks) needs the value: pass `bitfilled::value_of(x.boolean)`.
- A field of a `const` owner is read-only. A field of a `volatile` owner accesses the storage
  through `volatile`, as registers need.

## Bit field sets

Bit field set items are accessed with `operator[]`:

```cpp
x.bitset[3] = true;
for (std::size_t i = 0; i < x.bitset.size(); ++i)
{
    if (x.bitset[i]) { /* ... */ }
}
```

- The index is checked with `BITFILLED_ASSERT`, see [configuration](../reference/configuration.md).
  A constant index folds away together with its check.
- `operator[]` returns a proxy of the item. Like a field, it can't be copied: read the value with a
  cast, or `bitfilled::value_of`.
- A whole set can be written and read as an integer, item 0 in the least significant bits, when it
  fits in the storage integer: `x.bitset = 0x00FF;`. Not on MSVC, where sets are indexed properties.
- Assigning a set from another (`a.bitset = b.bitset;`) copies all items. Not on MSVC: copy it item by
  item there.

The register versions of sets (`BF_MMREGBITSET`) may have a [write action](write-actions.md).
Items of a set are adjacent. Sets of items with
more than one field each are [group arrays](groups-and-views.md), and sets that continue in the next
register are [spans](register-arrays.md).

## Field types and traits

The descriptor types of the fields are `bitfilled::regbitfield` and `bitfilled::regbitfieldset`;
`bitfield` and `bitfieldset` are aliases with read-write access:

```cpp
namespace bitfilled {
  template <typename T, typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
  using bitfield = regbitfield<T, TOps, access::readwrite, FIRST_BIT, LAST_BIT>;

  template <typename T, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET>
  using bitfieldset = regbitfieldset<T, TOps, access::readwrite, ITEM_SIZE, ITEM_COUNT, OFFSET>;
}
```

Generic code can test what a field allows with the descriptor concepts (`ReadableField`,
`WritableField`, `ReadableItems`, `ActionField`, ...), and name its type with `decltype`:

```cpp
static_assert(bitfilled::WritableField<decltype(x.boolean)>);
static_assert(not bitfilled::WritableField<decltype(SYSTICK.CSR.COUNTFLAG)>); // read-only
```

See the [concepts reference](../reference/concepts.md). `BF_MMREGBITS_TYPE(TYPE, ACCESS, NAME, ...)`
declares a register field and names its type `NAME` in the register at the same time.
