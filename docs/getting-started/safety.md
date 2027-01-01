# Safety features

bitfilled turns the mistakes that bit manipulation invites into compile errors wherever the type
system can see them. This page lists them by topic. On GCC and Clang, most are rejected by the
constraints of the field templates, so the error points at the field definition or the offending
access. On MSVC, where fields are properties, the same definitions are checked by `static_assert`
in the library (see [compiler support](compiler-support.md)).

## Field definitions

| Mistake | Example | Result |
|---|---|---|
| A value type standard bit fields don't support | `BF_BITS(float, 0, 31) f;` | compile error: value types are integers, `bool` and enumerations |
| A bit range outside the storage | `BF_BITS(std::uint8_t, 30, 33) f;` in a 32-bit integer | compile error |
| A bit range wider than the value type | `BF_BITS(bool, 0, 1) f;`, `BF_BITS(std::uint8_t, 0, 8) f;` | compile error: a `bool` field is exactly 1 bit |
| Reversed bit range | `BF_BITS(unsigned, 7, 4) f;` | compile error: ranges are inclusive, `FIRST_BIT <= LAST_BIT` |
| Empty or overflowing set | `BF_BITSET(bool, 1, 0, 4) s;`, items beyond the storage | compile error |
| Two fields of the same descriptor type in one owner | the same value type and range declared twice | compile error in `BF_OWNER`: "owner grew" (see [owners](../users-guide/owners.md#layout-checks)) |
| Data members in an owner | an `int` member next to the fields | compile error in `BF_OWNER`: "owner grew" |
| Overlapping write-action masks | a bit in both `ONE_TO` and `ZERO_TO`, or an action bit in `ZERO_FILL` | compile error |
| A write action outside the action bits | `BF_MMREGBITS_ACT(bool, rw, clear, 4, 4)` with bit 4 not in `ONE_TO` / `ZERO_TO` | compile error: "a field with a write action must lie within the ONE_TO or ZERO_TO bits" |
| A bit-band region that doesn't exist | `bitfilled::bitband<0x3000'0000>` | compile error: the base must be `0x2000'0000` or `0x4000'0000` |

Fields may overlap on purpose (e.g. a 16-bit field and its two 8-bit halves). That's not an error,
as long as the descriptor types differ, which different ranges make them.

## Detached fields

A field is an empty member that reads its owner's storage. A copy of it outside of its owner would
read whatever memory follows the copy, so every way of detaching one is rejected:

| Mistake | Example | Result |
|---|---|---|
| Copying a field | `auto v = obj.field;` | compile error, read the value instead: `int v = obj.field;` |
| Passing a field by value | `print(obj.field)` with a template `print(auto v)` | compile error, pass `bitfilled::value_of(obj.field)` |
| Constructing a field from a value | designated initializers `owner{.field = 1}` | compile error, use the [builder](../users-guide/builder.md) |
| Copying an owner without `BF_OWNER` | `my_type b = a;` | compile error: declare the owner with `BF_OWNER` / `BF_COPY_SUPERCLASS` |

Copying a field's *value* is allowed: `a.field = b.field;` assigns the value.

## Access rights

| Mistake | Example | Result |
|---|---|---|
| Writing a read-only field | `SYSTICK.CSR.COUNTFLAG = true;` (`r`) | compile error |
| Reading a write-only field or register | `bool b = PERIPH.CMD.START;` (`w`) | compile error |
| A field with more rights than its register | a `rw` field in a read-only register | the field is read-only: writing it is a compile error |
| A view or group array with fewer rights | `BF_MMREGVIEW(group, r) View;` | the fields of the view are read-only |
| Writing a field of a write-once register in place | `PERIPH.CFG.MODE = 5;` (`w1` / `rw1`) | compile error: write the fields on a copy, then store the copy whole |
| Copying a write-only register | `cmd_t c = PERIPH.CMD;` | compile error: its value can't be read |
| Making a field value on a mutable owner | `PERIPH.REG.FIELD(5)` | compile error: field values are made only by the const [builder](../users-guide/builder.md) |

See [register maps](../users-guide/registers.md) and
[write actions](../users-guide/write-actions.md).

## Atomic access

The fields of [atomic storage](../users-guide/atomic-storage.md) are only accessed by named operations,
so an expression can't hide that it consists of several accesses:

| Mistake | Example | Result |
|---|---|---|
| A write or read that isn't visibly atomic | `shared.count = 1;`, `unsigned n = shared.count;` | compile error: use `store()`, `load()` |
| An update made of two accesses | `shared.count = shared.count + 1;` | compile error, use `shared.count.fetch_add(1)` |
| A condition on two loads, which may be inconsistent | `if (shared.ready && shared.events[0])` | compile error: both need `load()`, or take a snapshot |
| A field (or an item of a set) that crosses the atomic words | `BF_BITS(std::uint8_t, 28, 35) f;` with 32-bit words | compile error |
| Accessing several words at once | `load<PLAIN>()`, or `exchange()` of a whole set, over several words | compile error |
| A snapshot type of another size or byte order | `shared.load<PLAIN>()` with a big endian `packed_integer` | compile error |
| Adding to a `bool` or an enumeration | `shared.ready.fetch_add(1);` | compile error |
| Copying the shared object | `auto copy = shared;` | compile error |

`shared.count.store(shared.count.load() + 1)` can't be prevented, but its two accesses are visible.

## Composed values

The [builder](../users-guide/builder.md) checks the fields it composes a value from:

| Mistake | Result |
|---|---|
| Initializing a read-only field | compile error |
| Initializing a field of another owner | compile error |
| Initializing two overlapping fields | compile error (except the items of one set, applied in order) |
| Initializing a field of a group array element | compile error: an element finds its storage at run time |

## Run-time checks

Some mistakes depend on run-time values:

- **Bit field set indexes** are checked with `BITFILLED_ASSERT` (by default `assert`), at the call
  site. A constant index folds away with its check, so it costs no code. In a constant expression
  (e.g. a [builder](../users-guide/builder.md) value), an out-of-range index is a compile error.
  See [configuration](../reference/configuration.md) to route the check elsewhere or disable it.
- **Run-time bit ranges** (`get_bits` / `set_bits`) return `std::nullopt` / `false` instead of
  accessing data outside the span, see [run-time bit ranges](../users-guide/runtime-bits.md).

## What isn't checked

- **Write-once registers** can be written more than once: the type system tracks types, not how many
  times a register was written. bitfilled only makes sure each write is a single store of the whole
  register.
- **Value ranges**: a value wider than its field is truncated, as with standard bit fields. SVD
  `writeConstraint` ranges are left to a comment by the generator.
- **The address of a register map** is a `reinterpret_cast` of the address you give.
- **Writes that act without changing anything**: a field write always stores the register, even if the
  field already has the value. Some hardware reacts to that: on the STM32F1 ADC, writing `CR2` with
  `ADON` set and no other bit changed starts a conversion, and in the restart mode of the i.MX GPT,
  any write of `OCR1` resets the counter. Such a condition isn't a
  [write action](../users-guide/write-actions.md) of single bits, so no mask can express it. Where
  the effect is unwanted, check the value first: `if (!ADC1.CR2.DMA) { ADC1.CR2.DMA = true; }`.
- **Atomicity**: a field write is a read-modify-write of its storage, as with standard bit fields.
  Guard registers shared with interrupts as you would without bitfilled (single-bit writes through
  [bit-band](../users-guide/operations.md#bit-banding) are the exception). For shared data in memory,
  use [atomic storage](../users-guide/atomic-storage.md).
