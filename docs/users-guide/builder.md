# Constructing from field values

Fields can't be designated-initialized (`owner{.field = 1}`, see the
[FAQ](../getting-started/faq.md#why-cant-i-use-designated-initializers)). An owner is constructed from
its field values with its **builder** instead, also in a constant expression.

`bitfilled::builder<OWNER>` (`bitfilled/builder.hpp`) is a constant object of the owner type, whose
fields make field values when called, and which constructs an owner from them:

```cpp
#include <bitfilled.hpp>

struct myint : bitfilled::host_integer<unsigned>
{
    BF_OWNER(myint)
    BF_BITS(bool, 0) boolean;
    BF_BITS(std::memory_order, 1, 3) enumerated;
    BF_BITSET(bool, 1, 16, 4) bitset BF_BITSET_POSTFIX;
};

constexpr auto b = bitfilled::builder<myint>;
constexpr myint initial = b.construct(b.boolean(true), b.enumerated(std::memory_order_release),
                                      b.bitset(3, true)); // item 3 of the set
```

## Rules

- A field makes a value only on a `const` owner: calling it on a non-const or volatile owner
  doesn't compile, so `PERIPH.REG.FIELD(5)` can't be mistaken for a write.
- A bit field set is initialized item by item, `b.SET(index, value)`, or as a whole from an integer
  (item 0 in the least significant bits), `b.SET(0x00FF)`.
- The bits of fields that aren't given are 0, except the `ZERO_TO` bits of a register, which get
  their no-effect value 1 (see [write actions](write-actions.md)): the value is the same as that of
  a field write without reading.
- Only writable fields can be initialized, and only fields of the owner (or of its base classes).
  Initializing overlapping fields is a compile error, except set items, which are applied in the
  given order.
- The fields of [views](groups-and-views.md) are initialized through the view: `b.Input.IC1F(3)`.
- The fields of group array elements can't be initialized this way, as an element finds its storage
  at run time.
- Field values are composed from the field *types*: the fields themselves aren't accessed, so
  constructing the owner still runs no field code. With constant values, the result is a constant.

Not available on MSVC, where fields are properties.

## `construct()` and `compose()`

`b.construct(...)` gives an owner. `b.compose(...)` gives its storage value instead: the integer of
a host integer or register, the bytes of a packed integer or byte array:

```cpp
struct ipv4_start : bitfilled::bytes<4, std::endian::big>
{
    BF_OWNER(ipv4_start)
    BF_BITS(std::uint8_t, 0, 3) version;
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint16_t, 16, 31) total_length;
};

constexpr auto ip = bitfilled::builder<ipv4_start>;
constexpr std::array<std::uint8_t, 4> header_bytes =
    ip.compose(ip.version(4), ip.ihl(5), ip.total_length(1500));
static_assert(header_bytes == std::array<std::uint8_t, 4>{0x45, 0x00, 0x05, 0xdc});
```

## Registers

The builder writes a whole register in one store, with a constant:

```cpp
constexpr auto cr = bitfilled::builder<periph::cr>;
PERIPH.CR = cr.construct(cr.ENABLE(true), cr.MODE(2)); // one store of a constant
```

That's the way to write [write-once registers](write-actions.md#write-once-registers) in one
statement, and the only way to write a write-only register from field values, as it can't be
copied: `PERIPH.CMD = b.compose(b.OPCODE(0x42));`.

A [field of one register of an array](register-arrays.md#fields-of-one-register) composes into that
register's value.

See [`example/builder.cpp`](../../example/builder.cpp).

## Atomic storage

A value made by the builder of the plain owner is stored in an [atomic storage](atomic-storage.md) with
the same fields at once: `shared.store(b.construct(b.ready(true), b.count(3)));`.

## Custom storage

The builder composes the value with the operations' `initial_value()`, `compose_field()` and
`compose_item()` (`ComposingOps`), and the containing type takes the result in its
`detail::storage_value_tag` constructor. A custom storage or operations type needs both to support
`construct()`, see [bit field operations](operations.md#custom-operations).
