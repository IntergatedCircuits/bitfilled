# Owners and copying

The class that declares fields is their **owner**. Its fields have no storage of their own: they
read and write the storage of the containing type the owner derives from. That makes copying
special:

- Copying a field out of its owner would make a descriptor that reads memory beyond itself, so it
  must not compile.
- Copying the owner must copy its storage, and nothing else, without running any field code.

An owner macro, placed before the fields, sets this up.

## `BF_OWNER`

```cpp
struct myint : bitfilled::host_integer<unsigned>
{
    BF_OWNER(myint) // must precede the bit fields
    BF_BITS(bool, 0) boolean;
    BF_BITS(std::uint8_t, 4, 11) count;
};
```

`BF_OWNER(CLASS)` makes `CLASS` copyable, and keeps it an aggregate with a narrow interface:

- it's constructed from a storage value only explicitly: `myint{5}`, or from field values with the
  [builder](builder.md);
- it's assigned from another `myint` only;
- it converts to its storage value, as its containing type does: `static_cast<unsigned>(x)`.

So an owner of one type isn't assigned from an integer or from another owner of the same storage
type by accident.

## `BF_COPY_SUPERCLASS`

`BF_COPY_SUPERCLASS(CLASS)` does the same, and additionally inherits the constructors and assignment
operators of the containing type, so the owner is used like its storage:

```cpp
struct status : BF_MMREG(std::uint32_t, r)
{
    BF_COPY_SUPERCLASS(status)
    BF_MMREGBITS(bool, r, 0) READY;
};

status s = 0;          // implicit conversion from an integer
s = PERIPH.STATUS;     // a snapshot of a volatile register: one read
if (s.READY) { /* ... */ } // reads the copy, not the register
```

- It's constructed and assigned from a storage value, also implicitly.
- A copy can be assigned from a `volatile` register: a snapshot, taken with a single read. The copy
  is stored back with `PERIPH.STATUS = s;` (for a writable register), as a single write of its
  storage value.
- Through the conversions, it can be assigned from another owner of the same storage type, which
  `BF_OWNER` rejects.
- It isn't an aggregate.

Register maps use `BF_COPY_SUPERCLASS`, so that registers are written from integers and copied into
snapshots. Data types that shouldn't mix with others of the same storage type use `BF_OWNER`.

## `BF_TEMPLATE_OWNER`

A class template can't use these macros, as its containing type is a dependent base. Declare it with
the base named explicitly:

```cpp
template <std::endian ENDIAN>
struct mytemplate : bitfilled::bytes<4, ENDIAN>
{
    BF_TEMPLATE_OWNER(mytemplate, bitfilled::bytes<4, ENDIAN>)
    BF_BITS(std::uint16_t, 4, 15) field;
};
static_assert(bitfilled::BitfieldOwner<mytemplate<std::endian::big>>);
```

`BF_TEMPLATE_OWNER` can't check the layout of the template, check its instances with
`bitfilled::BitfieldOwner` instead (see below). It gives the same interface as `BF_OWNER`.

## Without an owner macro

A class with fields but no owner macro can't be copy constructed, as its fields can't be copied.
Its fields can still be read and written.

## What copying does

- Constructing an owner never runs field code: the fields are trivially constructed.
- Copy constructing an owner copies the storage only: the owner is trivially copy constructible.
- Copy *assigning* an owner assigns field by field, as `a.field = b.field` copies the field's value.
  For a register, prefer assigning the storage value at once.
- Write-only registers can't be copied, as their value can't be read.

## Layout checks

`[[no_unique_address]]` lets a field share its address with the storage, but doesn't guarantee it:
two members of the same type must have distinct addresses. If two fields of an owner have the same
descriptor type (the same value type, operations, access and bit range), the compiler has to place
one of them elsewhere, and the owner grows. Different bit ranges make different descriptor types,
so this only happens with a field declared twice.

`BF_OWNER` and `BF_COPY_SUPERCLASS` check that the owner has the size of its containing type, and
that it derives from one:

```text
error: static assertion failed: owner grew: has data members or identical bit field types
```

Class templates and owners without these macros need a manual check:

```cpp
static_assert(bitfilled::BitfieldOwner<my_type<8>>);
```

`BitfieldOwner` checks the size, and that constructing, copying and destroying the owner runs no
code. See the [concepts reference](../reference/concepts.md).
