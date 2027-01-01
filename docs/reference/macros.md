# Macros

All public macros are defined in `bitfilled/macros.hpp`. Bit ranges are inclusive and absolute;
`ACCESS` is one of `r`, `w`, `rw`, `w1`, `rw1` (or the long names of `bitfilled::access`);
`ACTION` is one of `clear`, `set`, `toggle`. "MSVC" marks what's available on MSVC.

## Owners

| Macro | Purpose | MSVC |
|---|---|---|
| `BF_OWNER(CLASS)` | declares `CLASS` the owner of its fields: copyable, an aggregate, constructed from a storage value only explicitly. Checks the layout | yes (layout check only) |
| `BF_COPY_SUPERCLASS(CLASS)` | `BF_OWNER`, and inherits the containing type's constructors and assignments | yes |
| `BF_TEMPLATE_OWNER(CLASS, BASE...)` | `BF_OWNER` for class templates, with the base named explicitly. No layout check | expands to nothing |
| `BF_OWNER_SIZE_CHECK(CLASS)` | the layout check of `BF_OWNER` alone | yes |

See [owners](../users-guide/owners.md).

## Fields

| Macro | Declares | MSVC |
|---|---|---|
| `BF_BITS(TYPE, BIT)` | a read-write field of one bit | yes |
| `BF_BITS(TYPE, FIRST_BIT, LAST_BIT)` | a read-write field | yes |
| `BF_BITSET(TYPE, ITEM_SIZE, ITEM_COUNT, OFFSET)` | a read-write set of `ITEM_COUNT` adjacent items | yes |
| `BF_BITSET_POSTFIX` | written after a set's name: makes it an indexed property on MSVC, nothing elsewhere | yes |

In [atomic storage](../users-guide/atomic-storage.md), the same macros declare fields with named atomic
operations (as do those for register fields without a write action, and for groups).

See [bit fields and bit field sets](../users-guide/fields.md).

## Registers

| Macro | Declares | MSVC |
|---|---|---|
| `BF_MMREG(TYPE, ACCESS)` | the base of a register type, with the operations `bf_mmr_ops` | no fields |
| `BF_MMREG_MODWRITE(TYPE, ACCESS, ONE_TO, ZERO_TO[, ZERO_FILL])` | the base of a register type with write-action bits | no fields |
| `BF_MMREG_RESERVED(WIDTH, SIZE)` | a gap of `SIZE` elements of `WIDTH` bytes in a register map | yes |
| `BF_MMREGBITS(TYPE, ACCESS, FIRST_BIT[, LAST_BIT])` | a register field | no |
| `BF_MMREGBITSET(TYPE, ACCESS, ITEM_SIZE, ITEM_COUNT, OFFSET)` | a register field set | no |
| `BF_MMREGBITS_TYPE(TYPE, ACCESS, NAME, FIRST_BIT[, LAST_BIT])` | a register field, and its type named `NAME` | no |
| `BF_MMREGBITS_ACT(TYPE, ACCESS, ACTION, FIRST_BIT, LAST_BIT)` | a register field with a write action: `ACTION()` | no |
| `BF_MMREGBITSET_ACT(TYPE, ACCESS, ACTION, ITEM_SIZE, ITEM_COUNT, OFFSET)` | a register field set with a write action: `ACTION(index)`, `ACTION()` | no |

See [register maps](../users-guide/registers.md) and [write actions](../users-guide/write-actions.md).

## Groups

| Macro | Declares | MSVC |
|---|---|---|
| `BF_GROUP(NAME)` | the class template `NAME<bf_ops>` as a bit field group; precedes its fields | no |
| `BF_VIEW(GROUP)` | a read-write view of a group in its owner | no |
| `BF_MMREGVIEW(GROUP, ACCESS)` | a view of a group in its register | no |
| `BF_GROUPS(GROUP, COUNT, STRIDE)` | a read-write array of `COUNT` groups, `STRIDE` bits apart | no |
| `BF_MMREGGROUPS(GROUP, ACCESS, COUNT, STRIDE[, REG_ELEMS])` | an array of groups in a register, or spanning a register array with `REG_ELEMS` per register | no |

See [groups and views](../users-guide/groups-and-views.md).

## Register arrays and spans

| Macro | Declares | MSVC |
|---|---|---|
| `BF_MMREGARRAY(TYPE, ACCESS, COUNT)` | the base of a register array type | no |
| `BF_MMREGARRAY_MODWRITE(TYPE, ACCESS, COUNT, ONE_TO, ZERO_TO[, ZERO_FILL])` | the same, with the write-action bits of each register | no |
| `BF_REGARRAY(REG, COUNT)` | the base of an array of the register type `REG` | no |
| `BF_MMREGBITSPAN(TYPE, ACCESS, ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS[, STRIDE])` | a set spanning the registers, the first items in register 0 | no |
| `BF_MMREGBITSPAN_REVERSE(TYPE, ACCESS, ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS[, STRIDE])` | a span, the first items in the last register | no |
| `BF_MMREGBITSPAN_ACT(TYPE, ACCESS, ACTION, ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS)` | a span with a write action | no |
| `BF_MMREGBITS_AT(TYPE, ACCESS, REG_INDEX, FIRST_BIT[, LAST_BIT])` | a field of register `REG_INDEX` of the array | no |
| `BF_MMREGBITS_AT_ACT(TYPE, ACCESS, ACTION, REG_INDEX, FIRST_BIT, LAST_BIT)` | the same, with a write action | no |
| `BF_MMREGBITSET_AT(TYPE, ACCESS, REG_INDEX, ITEM_SIZE, ITEM_COUNT, OFFSET)` | a set of register `REG_INDEX` of the array | no |
| `BF_MMREGBITSET_AT_ACT(TYPE, ACCESS, ACTION, REG_INDEX, ITEM_SIZE, ITEM_COUNT, OFFSET)` | the same, with a write action | no |

See [register arrays and spans](../users-guide/register-arrays.md).

## What the field macros expand to

| Macro | Expands to (GCC, Clang) |
|---|---|
| `BF_BITS(T, ...)` | `[[no_unique_address]] bitfilled::bitfield<T, bf_ops, ...>` |
| `BF_BITSET(T, ...)` | `[[no_unique_address]] bitfilled::bitfieldset<T, bf_ops, ...>` |
| `BF_MMREGBITS(T, A, ...)` | `[[no_unique_address]] bitfilled::regbitfield<T, bf_ops, access::A, ...>` |
| `BF_MMREGBITSET(T, A, ...)` | `[[no_unique_address]] bitfilled::regbitfieldset<T, bf_ops, access::A, ...>` |
| `BF_MMREG(T, A)` | `public bitfilled::mmreg<T, access::A, bf_mmr_ops>` |
| `BF_OWNER(C)` | a layout check, and `using bf_ops = bitfilled::owned_ops<superclass::bf_ops, C>;` |

On MSVC, `BF_BITS` and `BF_BITSET` declare `__declspec(property)` accessors instead.

## Configuration

| Macro | Purpose |
|---|---|
| `BITFILLED_ASSERT(EXPR)` | the check of bit field set indexes, `assert` by default. Define it before including bitfilled |

See [configuration](configuration.md). Other `BITFILLED_*` macros are internal.
