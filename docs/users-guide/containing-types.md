# Containing types

bitfilled fields are tied to their containing class: it defines the size, alignment and storage
the fields live in, and the bit operations that read and write them. A class with fields derives
from one of the containing types below, declares itself the owner of its fields
([`BF_OWNER`](owners.md)), and declares the fields.

| Type | Header | Storage | Bit numbering | Typical use |
|---|---|---|---|---|
| `host_integer<T, OPS>` | `bitfilled/integer.hpp` | an integer `T` in host byte order | LSB0 | flags, packed values in memory |
| `packed_integer<ENDIAN, SIZE, T>` | `bitfilled/integer.hpp` | `SIZE` bytes, in `ENDIAN` byte order | LSB0 little, MSB0 big | integer fields of protocol data units |
| `bytes<SIZE, ENDIAN>` | `bitfilled/bytes.hpp` | `SIZE` bytes | LSB0 little, MSB0 big | whole protocol headers |
| `mmreg<T, ACCESS, OPS>` | `bitfilled/mmreg.hpp` | an integer `T`, usually `volatile` | LSB0 | memory-mapped hardware registers |
| `mmreg_array<REG, COUNT>` | `bitfilled/span.hpp` | `COUNT` registers | per register | field arrays spanning registers |
| `atomic_storage<WORD, COUNT, ATOMIC>` | `bitfilled/atomic_storage.hpp` | `COUNT` atomic integers `WORD` | LSB0 | flags and counters shared between threads and interrupt handlers |

Include `<bitfilled.hpp>` to get all of them.

## Host integers

`host_integer` encapsulates an integral type, converts to it and from it, and provides the scope
information its fields need:

```cpp
namespace bitfilled {
  template <Integral T, OpsPolicy TOps = bitfilled::base>
  struct host_integer;
}

struct flags : bitfilled::host_integer<std::uint16_t>
{
    BF_OWNER(flags)
    BF_BITS(bool, 0) ready;
    BF_BITS(std::uint8_t, 8, 15) count;
};
```

Bit 0 is the least significant bit of the integer, on every target. The owner has the size and
alignment of `T`.

The second parameter selects the [bit field operations](operations.md), e.g.
`bitfilled::bitband<0x2000'0000>` for a `volatile` integer in the SRAM bit-band region.

## Packed integers with fixed endianness

`packed_integer` is stored as a byte array of `SIZE` bytes, and converts to and from an integer `T`
in the given byte order. Its size is `SIZE` and its alignment is 1, so it can describe unaligned
integers of protocol data units, and integers of 3, 5, 6 or 7 bytes:

```cpp
namespace bitfilled {
  template <std::endian ENDIAN, std::size_t SIZE,
            Integral T = sized_unsigned_t<std::bit_ceil(SIZE)>>
  struct packed_integer;
}

struct can_id : bitfilled::packed_integer<std::endian::little, 4>
{
    BF_COPY_SUPERCLASS(can_id)
    BF_BITS(std::uint32_t, 0, 28) id;
    BF_BITS(bool, 31) extended;
};
```

Its bit fields follow the bit numbering convention of `bytes`: LSB0 for little endian (bit 0 is the
least significant bit of the value), MSB0 for big endian (bit 0 is the most significant bit of the
value). See [`example/packed_integer.cpp`](../../example/packed_integer.cpp).

## Byte arrays with fixed endianness

`bytes` is a byte array of any size, typically a protocol data unit, whose bit fields may span
several bytes. The endianness defines both the byte order of multi-byte fields and the bit
numbering, matching the convention of the protocol specifications:

- `std::endian::little`: LSB0, bit N is `1 << (N % 8)` of byte `N / 8`
  (e.g. Bluetooth LE, USB, CAN Intel signals).
- `std::endian::big`: MSB0, bit N is `0x80 >> (N % 8)` of byte `N / 8`
  (e.g. the IETF RFC diagrams of IP, TCP, UDP; SCSI; CAN Motorola signals).

```cpp
namespace bitfilled {
  template <std::size_t SIZE, std::endian ENDIAN>
  struct bytes;
}

struct ipv4_header : bitfilled::bytes<20, std::endian::big>
{
    BF_OWNER(ipv4_header)
    BF_BITS(std::uint8_t, 0, 3) version;
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint16_t, 16, 31) total_length;
    BF_BITS(bool, 49) dont_fragment;
    BF_BITS(std::uint16_t, 51, 63) fragment_offset; // spans bytes 6 and 7
    // ...
};
```

The bytes are reached with `data()`, `as_array()` and `size()`, and two objects compare equal when
their bytes do. The owner has an alignment of 1, and
can be placed over a receive buffer. See [`example/ipv4_header.cpp`](../../example/ipv4_header.cpp).

For fields at positions known only at run time, see [run-time bit ranges](runtime-bits.md).

## Memory-mapped I/O registers

`mmreg` represents a memory-mapped register, with its access rights (read-write, read-only,
write-only, write-once). Its fields have their own access rights as well, which the register's
limit:

```cpp
namespace bitfilled {
  template <Integral T, enum access ACCESS = access::readwrite, OpsPolicy TOps = bitfilled::base,
            T ONE_TO = 0, T ZERO_TO = 0, T ZERO_FILL = 0> // write-action masks
  struct mmreg;
}

struct csr : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(csr)
    BF_MMREGBITS(bool, r, 16) COUNTFLAG;
    BF_MMREGBITS(bool, rw, 0) ENABLE;
};
```

Registers are declared with the `BF_MMREG` macros rather than with `mmreg` directly, as the macros
select the bit field operations of the peripheral. See [register maps](registers.md),
[write actions](write-actions.md) and [register arrays](register-arrays.md).

## Atomic words

`atomic_storage` is an array of atomic integers, for fields that are shared between threads, or with
an interrupt handler. Its fields have named atomic operations instead of the usual operators:

```cpp
namespace bitfilled {
  template <std::unsigned_integral WORD, std::size_t COUNT = 1,
            template <typename> class ATOMIC = std::atomic>
  struct atomic_storage;
}

struct shared_flags : bitfilled::atomic_storage<std::uint32_t>
{
    BF_OWNER(shared_flags)
    BF_BITS(bool, 0) ready;
    BF_BITS(std::uint8_t, 8, 15) count;
};

shared.ready.store(true);
shared.count.fetch_add(1);
```

See [atomic storage](atomic-storage.md).

## Choosing a type

- Data in memory that only your program reads: `host_integer`.
- Data in memory that several threads, or a thread and an interrupt handler, write:
  `atomic_storage`.
- Data exchanged with other systems (files, networks, buses): `bytes` for a whole header,
  `packed_integer` for a single integer within a structure. Both have a fixed layout on every target.
- Hardware registers: `mmreg`, through the `BF_MMREG` macros, or generated by the
  [SVD generator](../svd-generator/index.md).

Don't define your own storage member and operations next to each other: a mismatch between them
can't be detected at compile time. Derive from these types instead (see
[theory of operation](theory-of-operation.md)).
