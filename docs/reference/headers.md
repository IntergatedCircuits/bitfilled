# Headers

`#include <bitfilled.hpp>` includes everything. The individual headers, in `bitfilled/`, can be
included on their own; each one compiles alone (the tests check that).

| Header | Provides |
|---|---|
| `bitfilled.hpp` | all of the below |
| `bitfilled/integer.hpp` | `host_integer`, `packed_integer` |
| `bitfilled/atomic_storage.hpp` | `atomic_storage`, and its operations `atomic_ops` |
| `bitfilled/atomic_field.hpp` | `atomic_field`, the reference to a field in an atomic word with its named operations, `atomic_location` |
| `bitfilled/bytes.hpp` | `bytes`, `get_bits`, `set_bits` |
| `bitfilled/mmreg.hpp` | `mmreg`, the default `bf_mmr_ops` |
| `bitfilled/span.hpp` | `mmreg_array`, `regbitfieldspan`, `reg_at_ops` (register arrays and spans) |
| `bitfilled/span_props.hpp` | the location properties of spans, `span_order` |
| `bitfilled/group.hpp` | `regbitfieldgroups`, `view_ops` (groups and views) |
| `bitfilled/bits.hpp` | the field descriptors `regbitfield`, `regbitfieldset`, the aliases `bitfield`, `bitfieldset`, `value_of` |
| `bitfilled/builder.hpp` | `builder`, `builder_t` |
| `bitfilled/base_ops.hpp` | the `base` operations policy, `owned_ops`, `bitfield_props`, `regbitfieldset_props`, `BITFILLED_ASSERT` |
| `bitfilled/bitband_ops.hpp` | the `bitband<BASE>` operations policy |
| `bitfilled/access.hpp` | `access`, `write_action`, `is_readable`, `is_writeable`, ... |
| `bitfilled/concepts.hpp` | the [concepts](concepts.md) |
| `bitfilled/size.hpp` | `sized_unsigned_t`, `sized_signed_t`, `byte_width`, `value_bits` |
| `bitfilled/macros.hpp` | the [macros](macros.md) |
| `bitfilled/version.hpp` | `BITFILLED_VERSION`, `BITFILLED_VERSION_MAJOR`, `_MINOR`, `_PATCH` |

The independent `bitfield_traits/bitfield_traits.hpp` (target `bitfilled::bitfield_traits`) is
described on [its own page](../users-guide/bitfield-traits.md).

## Utilities

`bitfilled/size.hpp` has small helpers that are useful beyond the library:

- `sized_unsigned_t<N>`, `sized_signed_t<N>`: the integer type of `N` bytes (1, 2, 4 or 8).
- `byte_width(value)`: the number of bytes a value needs (1, 2, 4 or 8).
- `value_bits<T>`: the number of bits a field of type `T` can hold (1 for `bool`).
