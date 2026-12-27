# Run-time bit ranges

The fields of [`bytes`](containing-types.md#byte-arrays-with-fixed-endianness) have positions fixed
at compile time. Some formats only tell the position at run time, e.g. CAN signals described by a
database, or a field whose offset depends on a length in the header. `get_bits` and `set_bits`
(`bitfilled/bytes.hpp`) read and write a bit range of a byte span, with the same bit numbering as
`bytes`:

- `std::endian::little`: LSB0, bit N is `1 << (N % 8)` of byte `N / 8`;
- `std::endian::big`: MSB0, bit N is `0x80 >> (N % 8)` of byte `N / 8`.

## Run-time positions

```cpp
std::span<std::uint8_t> span = buffer;

std::optional<std::uint16_t> v = bitfilled::get_bits<std::endian::big, std::uint16_t>(span, 51, 63);
bool written = bitfilled::set_bits<std::endian::big>(span, 51, 63, v.value());
```

```cpp
template <std::endian ENDIAN, typename TVal = std::uint64_t>
constexpr std::optional<TVal> get_bits(std::span<const std::uint8_t> data,
                                       std::size_t first_bit, std::size_t last_bit);

template <std::endian ENDIAN, typename TVal>
constexpr bool set_bits(std::span<std::uint8_t> data,
                        std::size_t first_bit, std::size_t last_bit, TVal value);
```

- The range is inclusive, as for fields.
- The range is checked before any data is accessed: `get_bits` returns `std::nullopt` and `set_bits`
  returns `false` (leaving the data unchanged) if `first_bit > last_bit`, or if the range doesn't fit
  in the span or in `TVal`.
- Only the bytes of the field are accessed, and `set_bits` preserves the other bits of those bytes.
- Signed values are sign extended when read; written values are truncated to the field's width.
- Both are `[[nodiscard]]`: check the result.

## Compile-time positions

When the position is a constant but the data is a span (not a `bytes` owner), give the range as
template arguments. The byte layout is then resolved at compile time, with the same byte operations
as the fields of `bytes`; only the span's size is checked at run time:

```cpp
auto v = bitfilled::get_bits<std::endian::big, 51, 63, std::uint16_t>(span);
bool written = bitfilled::set_bits<std::endian::big, 51, 63>(span, std::uint16_t{0x1234});
```

An invalid range (reversed, or wider than the value type) is a compile error here.

See [`example/runtime_bits.cpp`](../../example/runtime_bits.cpp). Available on MSVC.
