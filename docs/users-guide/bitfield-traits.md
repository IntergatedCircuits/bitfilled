# Standard bit field traits

The C++ standard leaves the layout of standard bit fields to the implementation ([class.bit]/1):
whether a field may cross the boundary of an allocation unit, in which order fields are allocated
within a unit, which unit a field of another declared type goes to, and how bit fields align the
class. bitfilled exists to avoid this, but code that has to keep standard bit fields (e.g. to match an
existing ABI) can measure the choices of its compiler with `bitfield_traits.hpp`.

It's an independent header, in the `bitfield_traits` namespace, with its own CMake target,
`bitfilled::bitfield_traits`. It doesn't depend on bitfilled, and isn't part of `<bitfilled.hpp>` or
the single header.

```cmake
target_link_libraries(my_target PRIVATE bitfilled::bitfield_traits)
```

```cpp
#include <bitfield_traits.hpp>

static_assert(bitfield_traits::endianness == std::endian::little,
              "this code assumes the first bit field takes the least significant bits");
static_assert(not bitfield_traits::fields_cross_units<std::uint32_t>);
```

## Traits

| Trait | Is `true` (or tells) when |
|---|---|
| `is_packed` | adjacent bit fields share an allocation unit while they fit in it |
| `fields_cross_units<T>` | a bit field may cross the boundary of the allocation units of its declared type `T` |
| `type_change_starts_unit` | a bit field whose declared type has a different size than the previous one's starts a new unit (Microsoft layout) |
| `declared_type_aligns` | a named bit field aligns its class to its declared type, like a member of that type |
| `unnamed_declared_type_aligns` | an unnamed bit field also aligns its class to its declared type (Microsoft layout) |
| `zero_width_after_plain_member_aligns` | an unnamed zero-width bit field aligns the next member to a unit of its declared type after a member that isn't a bit field |
| `unfixed_enum_bitfield_is_signed` | a bit field of an enumeration without a fixed underlying type reads back its largest values as negative (MSVC); fix the underlying type to avoid it |
| `first_field_bit<T>` | the bit of a `T` value that the first bit field of a `T` unit occupies: 0, or the width of `T` - 1 |
| `endianness` | the allocation order within a unit: `little` if the first bit field takes the least significant bits |

The traits measure unsigned declared types. They differ in practice between the Itanium C++ ABI
layout (GCC, Clang) and the Microsoft layout (MSVC, and GCC with `-mms-bitfields`).

## Not covered

- What the standard guarantees isn't a trait: an unnamed zero-width bit field aligns the next bit
  field to a unit boundary, a value that fits reads back unchanged, and a plain integral bit field
  has the signedness of its declared type.
- What can't be measured at compile time: the width of the accesses to `volatile` bit fields (the
  Arm AAPCS requires the declared type's width, see GCC's `-fstrict-volatile-bitfields`), and the
  effect of `#pragma pack` and packed attributes.

The header documents each trait in detail.
