# Concepts

`bitfilled/concepts.hpp` defines the requirements between the layers of the library. They're used as
constraints inside the library, and are useful in generic code and in `static_assert`s of your own
types.

On MSVC, fields are properties, not descriptors, so the descriptor concepts (from `StatelessField`
on) and the accessor concepts don't apply there.

## Values

| Concept | Satisfied by |
|---|---|
| `Integral<T>` | the integer types that host integers, packed integers and registers store |
| `BitfieldValue<T>` | the value types of fields: integer types (including `bool`) and enumerations, not cv-qualified |

## Storage types and owners

| Concept | Satisfied by |
|---|---|
| `BitfieldStorage<T>` | a containing type, or a class derived from one: it names its containing type `superclass`, and its operations `bf_ops` |
| `BitfieldOwner<T>` | an owner whose fields add no storage, and whose construction, copy and destruction run no code (write-only registers aren't copyable) |
| `SnapshotOwner<T, WORD>` | a plain owner of an integer with the bits of `WORD`, which holds a snapshot of an [atomic storage](../users-guide/atomic-storage.md) |
| `DefinesWriteActions<T>`, `DefinesZeroFill<T>` | storage with write-action masks, with a zero-fill mask |
| `ValidWriteMasks<ONE_TO, ZERO_TO[, ZERO_FILL]>` | disjoint masks of the same integer type |

Check class templates, and owners without an owner macro, with `BitfieldOwner`:

```cpp
static_assert(bitfilled::BitfieldOwner<my_type<8>>);
```

## Operations

| Concept | Satisfied by |
|---|---|
| `OpsPolicy<P>` | a policy, whose `bitfield_ops<T, ACCESS>` are `FieldOps` (`base`, `bitband<BASE>`) |
| `FieldOps<OPS>` | operations with `int_type` and a constant `storage_bits()`, and, if present, a constant `access()` |
| `WriteActionOps<OPS>` | operations with constant `one_to_mask()` and `zero_to_mask()` |
| `ComposingOps<OPS>` | operations that compose storage values without memory access, for the builder |
| `SpanOps<OPS>` | the operations of a register array, for spans |
| `WordOps<OPS>` | operations of a storage of words that are accessed one at a time (`atomic_storage`), with a constant `in_one_word(first_bit, last_bit)` |
| `LocatesField<OPS, PROPS>`, `LocatesItems<OPS, PROPS>` | operations that locate the field, or the items of the set, of `PROPS` (`const` for a const owner) in an atomic word |
| `ReadsField`, `WritesField`, `ReadsItems`, `WritesItems`, `ReadsItemsAt`, `WritesItemsAt` | operations that provide the accessor of a given field or set, for a const or volatile owner |

See [custom operations](../users-guide/operations.md#custom-operations).

## Field definitions

| Concept | Satisfied by |
|---|---|
| `BitRangeFitsStorage<OPS, FIRST, LAST>` | a range within the storage |
| `BitRangeFitsValue<T, FIRST, LAST>` | a range that fits in the value type (exactly 1 bit for `bool`) |
| `ItemsFitStorage`, `GroupsFitStorage` | non-empty sets and group arrays within the storage |
| `BitRangeInOneWord<OPS, FIRST, LAST>`, `ItemsInOneWord<OPS, SIZE, COUNT, OFFSET[, STRIDE]>` | a range, or the items of a set, that don't cross the words of the storage; always satisfied unless the operations are `WordOps` |
| `DefinableField`, `DefinableItems`, `DefinableSpan` | the complete checks of a field, set and span definition |

These are the constraints of the descriptor templates. A definition that fails them is a compile
error at the field declaration.

## Descriptors

| Concept | Satisfied by |
|---|---|
| `StatelessField<F>` | an empty descriptor, trivially constructed and destroyed, that can't be copied, moved, or constructed from a value |
| `Field<F>`, `FieldSet<F>` | a field, a set (possibly cv-qualified) |
| `ReadableField<F>`, `WritableField<F>` | a field that can be read, written through `F` (e.g. `volatile reg::field_t`) |
| `ReadableItems<F>`, `WritableItems<F>` | a set whose items can be read, written through `F` |
| `ActionField<F, ACTION>` | a field or set with the action function for all items, e.g. `clear()` |
| `ActionItems<F, ACTION>` | a set with the action function for one item, e.g. `clear(index)` |

```cpp
static_assert(bitfilled::StatelessField<decltype(flags::boolean)>);
static_assert(bitfilled::ReadableField<const volatile decltype(systick::csr::COUNTFLAG)>);
static_assert(not bitfilled::WritableField<volatile decltype(systick::csr::COUNTFLAG)>);
static_assert(bitfilled::ActionField<volatile decltype(isr::OVR), bitfilled::write_action::clear>);
```

## Access helpers

`bitfilled/access.hpp` has the access predicates: `is_readable<ACCESS>`, `is_writeable<ACCESS>`,
`is_readonly<ACCESS>`, `is_writeonly<ACCESS>`, `is_readwrite<ACCESS>`, `is_once<ACCESS>`, and the
`DefinesAccess<T>` concept.
