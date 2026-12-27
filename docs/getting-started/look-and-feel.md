# Look and feel

bitfilled replaces three common ways of handling bits: standard bit fields, mask and shift macros
for hardware registers, and byte shifting for protocol headers. This page shows each one beside its
bitfilled equivalent.

## Standard bit fields

```cpp
// standard C++
struct flags
{
    unsigned boolean : 1;
    unsigned enumerated : 3;
    unsigned bits : 16;
};
```

```cpp
// bitfilled
struct flags : bitfilled::host_integer<unsigned>
{
    BF_OWNER(flags)
    BF_BITS(bool, 0) boolean;
    BF_BITS(std::memory_order, 1, 3) enumerated;
    BF_BITSET(bool, 1, 16, 4) bits BF_BITSET_POSTFIX;
};
```

What changes:

- **The positions are explicit and absolute.** The standard leaves the allocation order, the
  packing and the alignment of bit fields to the implementation, so the same struct has different
  layouts with different compilers (MSVC vs GCC) and targets (little vs big endian). A bitfilled
  field is at the bits it names, everywhere. The
  [standard bit field traits](../users-guide/bitfield-traits.md) show what your compiler does.
- **Fields can be typed.** A field's value type can be `bool`, any integer type, or an enumeration,
  independent of the storage type.
- **Arrays of fields.** `bits[i]` indexes 1-bit items at run time. Standard bit fields can't form
  arrays.
- **The whole value is at hand.** The owner converts to its integer, so there's no need for a union
  or `std::bit_cast` to get the raw value.

Optimized code is the same: a field write is a load, a mask, an or and a store in both cases.

## Mask and shift macros for registers

Vendor headers (e.g. CMSIS device headers) describe registers as integers and their fields as
mask and position macros:

```c
// C, CMSIS style
#define SysTick_CTRL_ENABLE_Pos   0U
#define SysTick_CTRL_ENABLE_Msk   (1UL << SysTick_CTRL_ENABLE_Pos)
#define SysTick_CTRL_TICKINT_Msk  (1UL << 1U)
#define SysTick_CTRL_COUNTFLAG_Msk (1UL << 16U)

SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
SysTick->CTRL = (SysTick->CTRL & ~SysTick_CTRL_TICKINT_Msk) | (1UL << 1U);
if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) { /* ... */ }
SysTick->CTRL |= SysTick_CTRL_COUNTFLAG_Msk; // compiles, writes a read-only bit
```

```cpp
// bitfilled
struct csr : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(csr)
    BF_MMREGBITS(bool, r, 16) COUNTFLAG;
    BF_MMREGBITS(bool, rw, 1) TICKINT;
    BF_MMREGBITS(bool, rw, 0) ENABLE;
};

SYSTICK.CSR.ENABLE = true;
SYSTICK.CSR.TICKINT = true;
if (SYSTICK.CSR.COUNTFLAG) { /* ... */ }
SYSTICK.CSR.COUNTFLAG = true; // compile error: the field is read-only
```

What changes:

- **Access rights are types.** Writing a read-only field, or reading a write-only register, doesn't
  compile.
- **Fields of the wrong register can't be mixed.** A mask macro is an integer that applies to any
  register. A bitfilled field is a member of its register.
- **Write actions are handled.** A plain read-modify-write of a register with write-1-to-clear
  flags clears the pending flags. bitfilled registers know their action bits, see
  [write actions](../users-guide/write-actions.md).
- **Maps are generated.** The [SVD generator](../svd-generator/index.md) makes the register map
  of a device from its SVD file, as the vendor's mask macros are made.

The complete SysTick map is in [`example/systick.cpp`](../../example/systick.cpp).

## Byte shifting for protocol headers

Protocol specifications number bits across bytes. Parsing them by hand means combining bytes and
shifting, with the byte order spelled out every time:

```cpp
// by hand
const std::uint8_t* p = packet;
unsigned version = p[0] >> 4;
unsigned ihl = p[0] & 0x0F;
std::uint16_t total_length = static_cast<std::uint16_t>((p[2] << 8) | p[3]);
bool dont_fragment = (p[6] & 0x40) != 0;
std::uint16_t fragment_offset = static_cast<std::uint16_t>(((p[6] & 0x1F) << 8) | p[7]);
```

```cpp
// bitfilled, the bit numbers of the RFC 791 diagram
struct ipv4_header : bitfilled::bytes<20, std::endian::big>
{
    BF_OWNER(ipv4_header)
    BF_BITS(std::uint8_t, 0, 3) version;
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint16_t, 16, 31) total_length;
    BF_BITS(bool, 49) dont_fragment;
    BF_BITS(std::uint16_t, 51, 63) fragment_offset; // spans bytes 6 and 7
};

unsigned version = header.version;
header.fragment_offset = 0x1234; // writes only its bits of bytes 6 and 7
```

What changes:

- **The definition is the specification.** The bit numbers are copied from the protocol's diagram,
  in its numbering convention (MSB0 for big endian, LSB0 for little endian).
- **Writing is as easy as reading.** Hand-written writes need a mask for each byte a field spans.
- **The header is its bytes.** `sizeof(ipv4_header) == 20`, so it's copied from and to buffers
  as-is.

The complete program, parsing a captured packet, is
[`example/ipv4_header.cpp`](../../example/ipv4_header.cpp).
