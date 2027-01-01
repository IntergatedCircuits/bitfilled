# Theory of operation

bitfilled consists of two building blocks that work in tandem:

1. The bitfilled members, the **descriptors**, hold the bit field's **properties** (`props`): the
   position of the bits and the access rights, and, indirectly, the memory location of the bits.
2. The containing type defines the **operations** (`ops`), which the descriptors use to perform the
   memory access and the bit operations needed to read or modify the bit field.

```mermaid
flowchart LR
    subgraph owner["owner: struct flags : host_integer&lt;unsigned&gt;"]
        storage["storage: unsigned raw_"]
        f1["boolean: bitfield&lt;bool, bf_ops, 0, 0&gt; (empty)"]
        f2["count: bitfield&lt;uint8_t, bf_ops, 4, 11&gt; (empty)"]
    end
    ops["bf_ops: base::bitfield_ops&lt;host_integer&lt;unsigned&gt;&gt;"]
    f1 -- "get_field / set_field<br/>with its props" --> ops
    f2 -- "get_field / set_field<br/>with its props" --> ops
    ops -- "converts the descriptor's address<br/>to the owner, reads / writes" --> storage
```

## Descriptors are properties

The term "property" refers to the bitfilled members because they function as
[properties](https://en.wikipedia.org/wiki/Property_(programming)) as known in other programming
languages (C# and Python, to name a few):

- they don't increase the size of the containing type, which is achieved with
  [`[[no_unique_address]]`](https://en.cppreference.com/w/cpp/language/attributes/no_unique_address);
- their value is derived from the containing type's state.

A descriptor is an empty class. Its template arguments are everything it knows: the value type,
the operations, the access rights and the bit range. Reading it calls
`bf_ops::get_field<T, FIRST_BIT, LAST_BIT>(*this)`, writing it calls `set_field`.

The operations of [atomic storage](atomic-storage.md) have no such accessors, so its fields have no
operators. They provide `locate`, which returns the atomic word that holds the field and the field's
position in it, and the descriptor's named functions (`load()`, `store()`, ...) work on that
location. Indexing a set returns the same reference to a location, `atomic_field`.

## The storage isn't the descriptor's

The key point, and the reason the design needs the operations in the tandem: by dereferencing its
address, a descriptor accesses memory that isn't its own, but the storage of the containing type,
which precedes it in the layout. `[[no_unique_address]]` places the empty descriptor at the address
of the owner, so the operations convert the descriptor's address to a reference to the storage
type.

Therefore the containing type must hold the storage before the fields, and the descriptors must know
the type of that storage: that's what the operations provide. A mismatch between the storage member
and the operations type can't be caught at compile time, so use the library's containing types
(`host_integer`, `packed_integer`, `bytes`, `mmreg`, `mmreg_array`, `atomic_storage`) rather than defining a storage
member and operations independently.

Everything that follows comes from this design:

- **Descriptors can't be copied out of their owner.** A copy would be at another address, and would
  access whatever follows it. The copy constructor is private, available only to the owner, through
  the operations that `BF_OWNER` declares (`owned_ops`). See [owners](owners.md).
- **Descriptors can't be constructed from a value.** That's why designated initializers don't work,
  and the [builder](builder.md) composes values from the descriptor *types* instead.
- **Constructing and copying an owner runs no field code.** Descriptors are trivially constructible,
  and the owner's copy constructor copies the storage only. `bitfilled::BitfieldOwner` and
  `bitfilled::StatelessField` check this.
- **Accessing a field isn't a constant expression**, as the address conversion isn't.
- **Two identical descriptors make the owner grow.** Two members of the same type must have
  distinct addresses, so `[[no_unique_address]]` can't place both at the storage. This applies even
  if the two descriptor types are distinct, but inherit the same base class. `BF_OWNER` checks the
  size.

## Compile-time layers

The interfaces between the layers are concepts, in `bitfilled/concepts.hpp`:

- storage types and owners: `BitfieldStorage`, `BitfieldOwner`;
- operations: `FieldOps`, `OpsPolicy`, `WriteActionOps`, `ComposingOps`, `SpanOps`, `WordOps`;
- field definitions: `DefinableField`, `DefinableItems`, `GroupsFitStorage`, checked as class
  template constraints of the descriptors, and again with `static_assert` in the operations;
- descriptors: `StatelessField`, `Field`, `FieldSet`, `ReadableField`, `WritableField`, ...;
- the descriptors' operators are constrained by the operations' accessors (`ReadsField`,
  `WritesField`, ...), so a write to a read-only field fails at the write, not inside the library;
  the named operations of atomic storage are constrained by `LocatesField` and `LocatesItems`.

See the [concepts reference](../reference/concepts.md).

## On MSVC

MSVC ignores `[[no_unique_address]]`, so descriptors would take space. There, the field macros
declare `__declspec(property)` accessors of the owner instead, which call the same operations with
the owner. The descriptor-based features (registers, groups, atomic storage, the builder) aren't available, see
[compiler support](../getting-started/compiler-support.md#msvc).
