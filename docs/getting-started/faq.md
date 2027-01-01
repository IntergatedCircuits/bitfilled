# FAQ

## Why doesn't `auto v = obj.field;` compile?

A field is an empty descriptor that reads its owner's storage at its own address. `auto` would
deduce the descriptor type and copy it, and the copy would read whatever memory follows it. The
descriptors' copy constructor is private to their owner, so the copy doesn't compile. Name the
value type instead:

```cpp
int v = obj.field;
auto v = static_cast<int>(obj.field);
auto v = bitfilled::value_of(obj.field); // the field's own value type
```

On MSVC, where fields are properties, `auto v = obj.field;` reads the value.

## How do I print a field, or pass it to a test framework?

Generic code takes its arguments by value or forwards them, and so tries to copy the descriptor.
Pass the value with `bitfilled::value_of(field)` or a cast. The same applies to `printf` and other
variadic functions:

```cpp
std::printf("%u\n", static_cast<unsigned>(reg.FIELD));
fmt::print("{}\n", bitfilled::value_of(reg.FIELD));
expect(that % bitfilled::value_of(reg.FIELD) == 3U); // boost.ut
```

## Why doesn't `obj.field += 1;` (or `++obj.field`) compile?

Fields provide assignment from their value type and conversion to it, not the compound operators.
Each compound operation on a register is a read and a write, so it's spelled out:
`obj.field = obj.field + 1;`. Assignments return `void`, so they don't chain either
(`a.x = b.y = 1;` doesn't compile).

## Why must `BF_OWNER` come before the fields?

The field macros refer to the bit field operations named `bf_ops`, and `BF_OWNER` declares the ones
that let the owner (and only the owner) copy its fields. Fields declared before it use the
operations of the superclass, so the owner can't be copied.

## What does "owner grew" mean?

`BF_OWNER` checks that the owner is as large as its storage type. It grows when:

- it has a data member besides the fields: owners hold only fields;
- two fields have the same descriptor type (the same value type, access, operations and bit range):
  members of the same type need distinct addresses, so `[[no_unique_address]]` can't place both at
  the storage. Declare a field once, or give the duplicate a different value type.

## Why can't I use designated initializers?

`owner{.field = 1}` would need a field constructible from a value, and such a field would also be
created implicitly wherever a value is converted to it, detached from its owner. Use the builder,
which composes the value at compile time:

```cpp
constexpr auto b = bitfilled::builder<cfg_t>;
constexpr cfg_t initial = b.construct(b.MODE(5), b.LOCK(true));
```

See [constructing from field values](../users-guide/builder.md).

## Can fields be read or written in a constant expression?

Not directly: a field finds its owner by converting its own address, which isn't allowed in constant
evaluation. Owners can be constructed from field values in constant expressions with the
[builder](../users-guide/builder.md), and compared or converted to their storage value.

## My class template can't use `BF_OWNER`. What do I use?

In a class template the storage type is a dependent base, whose `superclass` alias `BF_OWNER` can't
name. Use `BF_TEMPLATE_OWNER(CLASS, BASE)`, and check an instance of the template, as the macro can't:

```cpp
template <std::endian ENDIAN>
struct word : bitfilled::bytes<4, ENDIAN>
{
    BF_TEMPLATE_OWNER(word, bitfilled::bytes<4, ENDIAN>)
    BF_BITS(std::uint16_t, 4, 15) field;
};
static_assert(bitfilled::BitfieldOwner<word<std::endian::big>>);
```

## `BF_OWNER` or `BF_COPY_SUPERCLASS`?

`BF_OWNER` keeps the owner an aggregate with a narrow interface: it's constructed from a storage
value only explicitly (`owner{value}`), and assigned only from its own type. `BF_COPY_SUPERCLASS`
also inherits the storage type's constructors and assignments, so the owner is used like its
storage: `reg = 0;`, implicit conversion from an integer, and snapshots of volatile registers
(`copy = PERIPH.REG;`). Use `BF_COPY_SUPERCLASS` for registers, and `BF_OWNER` for data types where
mixing up two owners of the same storage type should be an error. See
[owners](../users-guide/owners.md).

## Can fields overlap?

Yes. Positions are absolute, so a 16-bit field and its two 8-bit halves can be declared side by side.
Writing one changes the others' bits. For alternate layouts of a whole register, prefer
[views](../users-guide/groups-and-views.md).

## Are signed fields sign extended?

Yes. A field of a signed value type narrower than the type is sign extended when read: a 4-bit `int`
field holding `0b1101` reads as `-3`. The same holds for `get_bits` with a signed value type.

## Is a field write atomic?

No. Like a standard bit field, a field write reads the storage, changes the field's bits and writes
the storage back (it skips the read when no other bit needs preserving, see
[write actions](../users-guide/write-actions.md)). Protect registers shared with interrupt handlers
as you would without bitfilled. Single-bit writes through [bit-band](../users-guide/operations.md#bit-banding)
are single stores.

For data in memory that threads or interrupt handlers share, use
[`atomic_storage`](../users-guide/atomic-storage.md), whose fields have atomic operations:
`shared.ready.store(true)`, `shared.count.fetch_add(1)`.

## Can I put an owner in a `std::atomic`?

No, `std::atomic<OWNER>` doesn't compile if the owner has fields: it needs a trivially copyable type,
and assigning an owner assigns field by field. Use
[`atomic_storage`](../users-guide/atomic-storage.md), which can also be loaded, stored and updated as a
whole, through a plain owner with the same fields.

## Why doesn't `shared.field = 1;` compile on atomic storage?

The fields of [atomic storage](../users-guide/atomic-storage.md) have named operations instead of
operators: write `shared.field.store(1);` and `shared.field.load()`. With operators,
`shared.count = shared.count + 1;` would look atomic, but lose updates between its two accesses.

## How wide are register accesses?

A register is always accessed as a whole, with its storage type (`std::uint32_t` for a 32-bit
register), also when a field is in a single byte. Standard volatile bit fields don't guarantee that
(GCC's `-fstrict-volatile-bitfields` and the Arm AAPCS do).

## Does bitfilled need exceptions, RTTI or a heap?

No. It doesn't throw, allocate or use RTTI, and the firmware tests build with `-fno-exceptions
-fno-rtti`. Failed index checks go to `BITFILLED_ASSERT`, see [configuration](../reference/configuration.md).

## Why macros?

A field declaration is `[[no_unique_address]]` and a long template name, which says less than the
macro does. The macros also refer to the right operations type (`bf_ops`) for you, and on MSVC they
declare properties instead. The types behind them are listed in the [macro reference](../reference/macros.md).

## How is this different from `std::bitset`?

`std::bitset<N>` is a set of `N` independent bits with an unspecified layout. bitfilled fields have
value types, widths and positions, and are views of a storage whose layout you choose: an integer,
a protocol header's bytes, or a hardware register.
