# Bit field operations

Fields don't access memory themselves: they call the **bit field operations** of their containing
type, which read and write the storage. The operations are chosen by a **policy**, a type parameter
of the containing type:

| Policy | Header | Accesses |
|---|---|---|
| `bitfilled::base` | `bitfilled/base_ops.hpp` | the storage directly: read, mask, write (the default) |
| `bitfilled::bitband<BASE>` | `bitfilled/bitband_ops.hpp` | single bits of `volatile` objects through the Cortex-M bit-band alias, the rest as `base` |

`bytes` and `packed_integer` have their own, byte-wise operations, which aren't replaceable, and so has
[`atomic_storage`](atomic-storage.md): its operations don't access the fields, but locate them in an
atomic word.

## `bf_ops` and `bf_mmr_ops`

Two names tie fields to their operations:

- **`bf_ops`**: the operations of the fields of a class. Every containing type defines it, the field
  macros refer to it, and `BF_OWNER` redefines it for the owner (see
  [theory of operation](theory-of-operation.md)). In a [group](groups-and-views.md), `bf_ops` is the
  template parameter.
- **`bf_mmr_ops`**: the policy of registers. The `BF_MMREG` macros look it up unqualified from where
  the register is defined: the enclosing classes first (e.g. the peripheral), then the enclosing
  namespaces, finally the global default, `::bitfilled::base`.

So a peripheral, or a namespace of peripherals, selects the policy of all its registers with one
declaration:

```cpp
struct gpio
{
    using bf_mmr_ops = ::bitfilled::bitband<0x4000'0000>;

    struct odr : BF_MMREG(std::uint32_t, rw) { /* ... */ } ODR; // bit-band access
    // ...
};
```

A `host_integer` takes the policy as its second template argument:
`bitfilled::host_integer<std::uint32_t, bitfilled::bitband<0x2000'0000>>`.

## Bit-banding

Arm Cortex-M3 and M4 (and SC300) cores map each bit of two 1 MB regions to a word of an alias
region. Writing the alias word writes the single bit in one bus transaction, without a
read-modify-write by the CPU; reading it reads the bit.

`bitfilled::bitband<BASE>` uses the alias for single-bit fields and items. `BASE` is the start of the
bit-band region that holds the objects: `0x2000'0000` (SRAM) or `0x4000'0000` (peripherals). Any
other value is a compile error.

- Only single bits of `volatile` objects (such as a register map) go through the alias. Wider fields
  and non-volatile objects use the `base` operations.
- A single-bit write falls back to the `base` operations when the register has
  [write-action bits](write-actions.md) outside of the written bit: the bus's read-modify-write of
  the whole word would write them back as read, triggering their action. `ZERO_FILL` bits don't
  prevent bit-band access.
- Use it only on devices that implement bit-band. The SVD doesn't tell (e.g. the nRF52 has a
  Cortex-M4 without it).

See [`example/bitband.cpp`](../../example/bitband.cpp), and the
[bit-band analysis](https://github.com/benedekkupper/bluepill-can-bl/blob/main/docs/bitband-analysis.md)
of the bluepill-can-bl project for its effect on code size. The
[SVD generator](../svd-generator/options.md) selects bit-band per peripheral with `--bitband`, or
leaves the choice to the build with `--ops-macro`.

## Custom operations

A policy is a class with a member template `bitfield_ops<T, ACCESS>`, which provides the operations of
the storage type `T` with the access rights `ACCESS` (the `OpsPolicy` concept). The operations
satisfy `FieldOps`:

| Member | Required | Purpose |
|---|---|---|
| `int_type` | yes | the integer type that whole storage values are exchanged in; bounds the width of a field |
| `static constexpr std::size_t storage_bits()` | yes | the number of addressable bits; bounds the bit ranges of the fields |
| `static constexpr access access()` | no | the access rights of the storage, which limit those of the fields |
| `get_field`, `set_field` | per field | read and write a field, given its location properties (`bitfield_props<FIRST_BIT, LAST_BIT>`); `const` / `volatile` overloads as the storage allows |
| `get_item`, `set_item` | per set | read and write an item of a set, given its properties (`regbitfieldset_props<...>`) and the index |
| `locate(props)`, `locate(props, index)` | instead of the accessors above | the location (`word`, `shift`) of a field or an item in an atomic word, which gives fields the named operations of [atomic storage](atomic-storage.md) instead of operators (`LocatesField`, `LocatesItems`) |
| `static constexpr bool in_one_word(first_bit, last_bit)` | no | whether one word of the storage holds the bit range, which fields can't cross (`WordOps`) |
| `one_to_mask()`, `zero_to_mask()` | for action fields | the [write-action bits](write-actions.md) (`WriteActionOps`) |
| `initial_value()`, `compose_field()`, `compose_item()` | for the builder | compose a storage value without accessing memory (`ComposingOps`) |

The accessors are only provided where the storage grants the access (e.g. no `set_field` for
read-only storage): a field's operators are constrained by them (`ReadsField`, `WritesField`, ...),
so a missing accessor is a compile error at the access.

A `std::atomic` in a custom storage type doesn't make its fields atomic: the `base` operations load the
storage, and store it in a second access. Use [`atomic_storage`](atomic-storage.md).

The simplest way to write a policy is the way `bitband` is written: derive the operations from
`bitfilled::base::bitfield_ops<T, ACCESS>`, re-export the members you keep with `using`, and
overload the accessors you change. Read `bitfilled/bitband_ops.hpp` and the requirements in
`bitfilled/concepts.hpp` before writing one.

Keep the storage type and its operations consistent: the operations reach the storage by
converting the address of the field to its owner, which is only valid for the containing types of
the library. Derive owners from them, rather than pairing a storage member with custom operations
(see [theory of operation](theory-of-operation.md)).
