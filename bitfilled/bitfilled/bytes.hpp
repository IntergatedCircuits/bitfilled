// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include "bitfilled/base_ops.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/group.hpp" // IWYU pragma: keep (the field types of the macros)
#include "bitfilled/macros.hpp"
#include "bitfilled/size.hpp"
#include <type_traits>

namespace bitfilled
{
namespace detail
{
/// @brief  The smallest unsigned integer type that holds a bit field of WIDTH bits.
/// @note   Words narrower than int are promoted to int in arithmetic, which is safe: the shifted
///         intermediate values (a byte or a WIDTH bit value, shifted by less than WIDTH bits) stay
///         below 2^15 for std::uint8_t words, and below 2^24 for std::uint16_t words (which are
///         only promoted to int if it is wider than 16 bits). Results are cast back to the word
///         type.
template <std::size_t WIDTH>
using bytes_word_t = sized_unsigned_t<std::bit_ceil((WIDTH + byte_bits - 1) / byte_bits)>;

/// @return the mask of the low width bits, width must be in [1, bits of TWord]
template <typename TWord>
constexpr TWord low_mask(std::size_t width)
{
    constexpr auto all_ones = static_cast<TWord>(~TWord{});
    return static_cast<TWord>(all_ones >> (value_bits<TWord> - width));
}
template <typename TWord, std::size_t WIDTH>
constexpr TWord low_mask()
{
    static_assert((WIDTH > 0) and (WIDTH <= value_bits<TWord>));
    return low_mask<TWord>(WIDTH);
}

/// @brief  A field width known at compile time, which keeps the width a constant expression
///         in the shared run-time position code, for the same optimized code as a template
///         parameter would produce.
template <std::size_t WIDTH>
using static_width = std::integral_constant<std::size_t, WIDTH>;

/// @brief  A field width: std::size_t at run time, or @ref static_width at compile time.
template <typename T>
concept FieldWidth = std::same_as<T, std::size_t> or std::same_as<T, static_width<T::value>>;

/// @brief  The layout of the bytes in a bit field set's items.
enum class item_layout : std::uint_fast8_t
{
    any,          ///< items may span multiple bytes, at any bit offset
    single_byte,  ///< each item is contained within a single byte
    byte_aligned, ///< each item consists of whole bytes
};

/// @brief  Reads and writes bit fields located in a byte array.
/// @details The bit numbering follows the endianness convention of network protocol specifications:
///          - little endian: LSB0, bit N is (1 << (N % 8)) of byte (N / 8),
///            the bit field's least significant bit is FIRST_BIT
///          - big endian: MSB0, bit N is (0x80 >> (N % 8)) of byte (N / 8),
///            the bit field's most significant bit is FIRST_BIT
///          Either way, a bit field is a contiguous [FIRST_BIT, LAST_BIT] range, its bytes ordered
///          according to the endianness. The bytes of a field are indexed by their significance
///          (k = 0 is the least significant byte), the field value is shifted left
///          by `shift` bits within the bytes.
template <std::endian ENDIAN>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
struct byte_codec
{
    static constexpr bool little = ENDIAN == std::endian::little;

    static constexpr unsigned shift_of(std::size_t first_bit, std::size_t last_bit)
    {
        return static_cast<unsigned>(little ? (first_bit % byte_bits)
                                            : (byte_bits - 1 - (last_bit % byte_bits)));
    }

    /// @return the bits of the k-th least significant byte of a field, at their position
    template <typename TWord>
    static constexpr TWord gather(std::uint8_t byte, std::size_t k, unsigned shift)
    {
        if (k == 0)
        {
            return static_cast<TWord>(static_cast<TWord>(byte) >> shift);
        }
        return static_cast<TWord>(static_cast<TWord>(byte) << ((byte_bits * k) - shift));
    }
    /// @return the k-th least significant byte of the field value
    template <typename TWord>
    static constexpr std::uint8_t scatter(TWord value, std::size_t k, unsigned shift)
    {
        if (k == 0)
        {
            return static_cast<std::uint8_t>(value << shift);
        }
        return static_cast<std::uint8_t>(value >> ((byte_bits * k) - shift));
    }

    /// @brief  The compile-time layout of a bit field.
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    struct layout
    {
        static constexpr std::size_t width = 1 + LAST_BIT - FIRST_BIT;
        using word = bytes_word_t<width>;
        static constexpr std::size_t first_byte = FIRST_BIT / byte_bits;
        static constexpr std::size_t last_byte = LAST_BIT / byte_bits;
        static constexpr std::size_t count = 1 + last_byte - first_byte;
        static constexpr unsigned shift = shift_of(FIRST_BIT, LAST_BIT);
        static constexpr word mask = low_mask<word, width>();
        /// the field ends at the top of its most significant byte, reading needs no masking
        static constexpr bool top_aligned = (byte_bits * count) == (shift + width);

        static constexpr std::size_t index(std::size_t k)
        {
            return little ? (first_byte + k) : (last_byte - k);
        }
    };

    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static constexpr auto read(std::span<const std::uint8_t> data)
    {
        using L = layout<FIRST_BIT, LAST_BIT>;
        using word = L::word;
        if constexpr (L::count == 1)
        {
            // single byte access, no assembly of bytes
            const auto byte = static_cast<std::uint8_t>(data[L::first_byte] >> L::shift);
            if constexpr (L::top_aligned)
            {
                return static_cast<word>(byte);
            }
            else
            {
                return static_cast<word>(byte & static_cast<std::uint8_t>(L::mask));
            }
        }
        else
        {
            const auto value = [data]<std::size_t... K>(std::index_sequence<K...>)
            {
                return static_cast<word>((gather<word>(data[L::index(K)], K, L::shift) | ...));
            }(std::make_index_sequence<L::count>{});
            if constexpr (L::top_aligned)
            {
                return value;
            }
            else
            {
                return static_cast<word>(value & L::mask);
            }
        }
    }

    template <typename L, std::size_t K>
    static constexpr void write_byte(std::span<std::uint8_t> data, L::word value)
    {
        constexpr auto byte_mask = scatter(L::mask, K, L::shift);
        std::uint8_t& byte = data[L::index(K)];
        if constexpr (byte_mask == 0xffU)
        {
            // the whole byte belongs to the field, no read is necessary
            byte = scatter(value, K, L::shift);
        }
        else
        {
            byte = static_cast<std::uint8_t>((byte & ~byte_mask) |
                                             (scatter(value, K, L::shift) & byte_mask));
        }
    }

    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static constexpr void write(std::span<std::uint8_t> data,
                                layout<FIRST_BIT, LAST_BIT>::word value)
    {
        using L = layout<FIRST_BIT, LAST_BIT>;
        if constexpr (L::count == 1)
        {
            write_byte<L, 0>(data, value);
        }
        else
        {
            [data, value]<std::size_t... K>(std::index_sequence<K...>)
            {
                (write_byte<L, K>(data, value), ...);
            }(std::make_index_sequence<L::count>{});
        }
    }

    /// @brief  Read a field of run-time width, located at a run-time bit position.
    /// @tparam TWord: the unsigned word type of the field value, at least width bits wide
    /// @tparam LAYOUT: the layout guarantee of the field's bytes, enabling fast paths
    /// @note   The bit range is bounds checked by the caller.
    template <std::unsigned_integral TWord, item_layout LAYOUT = item_layout::any,
              FieldWidth TWidth = std::size_t>
    static constexpr TWord read(std::span<const std::uint8_t> data, std::size_t first_bit,
                                TWidth width)
    {
        const TWord mask = low_mask<TWord>(width);
        const std::size_t last_bit = first_bit + width - 1;
        const std::size_t first_byte = first_bit / byte_bits;
        if constexpr (LAYOUT == item_layout::single_byte)
        {
            return static_cast<TWord>(
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                (static_cast<TWord>(data[first_byte]) >> shift_of(first_bit, last_bit)) & mask);
        }
        else
        {
            const std::size_t last_byte = last_bit / byte_bits;
            const std::size_t count = 1 + last_byte - first_byte;
            const unsigned shift =
                (LAYOUT == item_layout::byte_aligned) ? 0U : shift_of(first_bit, last_bit);
            TWord value = 0;
            for (std::size_t k = 0; k < count; ++k)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                const std::uint8_t byte = data[little ? (first_byte + k) : (last_byte - k)];
                value = static_cast<TWord>(value | gather<TWord>(byte, k, shift));
            }
            if constexpr (LAYOUT == item_layout::byte_aligned)
            {
                return value;
            }
            else
            {
                return static_cast<TWord>(value & mask);
            }
        }
    }

    /// @brief  Write a field of run-time width, located at a run-time bit position.
    /// @tparam TWord: the unsigned word type of the field value, at least width bits wide
    /// @tparam LAYOUT: the layout guarantee of the field's bytes, enabling fast paths
    /// @note   The bit range is bounds checked by the caller.
    template <std::unsigned_integral TWord, item_layout LAYOUT = item_layout::any,
              FieldWidth TWidth = std::size_t>
    static constexpr void write(std::span<std::uint8_t> data, std::size_t first_bit, TWidth width,
                                TWord value)
    {
        const TWord mask = low_mask<TWord>(width);
        const std::size_t last_bit = first_bit + width - 1;
        const std::size_t first_byte = first_bit / byte_bits;
        const std::size_t last_byte = last_bit / byte_bits;
        const std::size_t count = 1 + last_byte - first_byte;
// GCC false positive: it vectorizes the loops, without knowing that the range check of the
// caller bounds count (https://gcc.gnu.org/bugzilla/show_bug.cgi?id=118557)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
        if constexpr (LAYOUT == item_layout::byte_aligned)
        {
            for (std::size_t k = 0; k < count; ++k)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                data[little ? (first_byte + k) : (last_byte - k)] = scatter(value, k, 0);
            }
        }
        else
        {
            const unsigned shift = shift_of(first_bit, last_bit);
            for (std::size_t k = 0; k < count; ++k)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                std::uint8_t& byte = data[little ? (first_byte + k) : (last_byte - k)];
                const auto byte_mask = scatter(mask, k, shift);
                byte = static_cast<std::uint8_t>((byte & ~byte_mask) |
                                                 (scatter(value, k, shift) & byte_mask));
            }
        }
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
    }

    /// @brief  Read a WIDTH bits wide field, located at a run-time bit position.
    /// @note   The bit position is bounds checked by the caller (bit field set index assertion).
    template <std::size_t WIDTH, item_layout LAYOUT = item_layout::any>
    static constexpr bytes_word_t<WIDTH> read(std::span<const std::uint8_t> data,
                                              std::size_t first_bit)
    {
        return read<bytes_word_t<WIDTH>, LAYOUT>(data, first_bit, static_width<WIDTH>{});
    }

    /// @brief  Write a WIDTH bits wide field, located at a run-time bit position.
    template <std::size_t WIDTH, item_layout LAYOUT = item_layout::any>
    static constexpr void write(std::span<std::uint8_t> data, std::size_t first_bit,
                                bytes_word_t<WIDTH> value)
    {
        write<bytes_word_t<WIDTH>, LAYOUT>(data, first_bit, static_width<WIDTH>{}, value);
    }
};

/// @brief  The unsigned word type that holds any bit field of value type TVal.
template <typename TVal>
using bytes_value_word_t = bytes_word_t<value_bits<TVal>>;

/// @brief  Convert a width bits wide field word to its value type, sign extending signed integers.
template <typename TVal, std::unsigned_integral TWord>
constexpr TVal from_field_word(TWord word, std::size_t width)
{
    if constexpr (std::is_signed_v<TVal>)
    {
        if (width < value_bits<TWord>)
        {
            // flip the sign bit, then subtract it: two's complement sign extension
            const auto sign = static_cast<TWord>(TWord{1} << (width - 1));
            word = static_cast<TWord>(static_cast<TWord>(word ^ sign) - sign);
        }
    }
    return static_cast<TVal>(word);
}

/// @brief  The bounds of a span field (see @ref get_bits, @ref set_bits) for @ref check_field:
///         the value width of @ref bytes_ops, while the span size is only checked at run time.
struct span_field_bounds
{
    using int_type = std::uint64_t;
    static constexpr std::size_t storage_bits() { return std::numeric_limits<std::size_t>::max(); }
};

/// @brief  Check the compile-time bit range and value type of a span field.
template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
constexpr void check_static_span_field()
{
    check_field<TVal, span_field_bounds, FIRST_BIT, LAST_BIT>();
}

/// @brief  Check that a run-time bit range is valid, and fits in a byte span and in TVal.
template <typename TVal>
constexpr bool span_field_fits(std::span<const std::uint8_t> data, std::size_t first_bit,
                               std::size_t last_bit)
{
    static_assert(BitfieldValue<TVal>,
                  "bit field value type must be a cv-unqualified integral or enum type");
    static_assert(value_bits<TVal> <= value_bits<std::uint64_t>,
                  "bit field value type is wider than the widest supported value type");
    return (first_bit <= last_bit) and (last_bit - first_bit < value_bits<TVal>) and
           (last_bit / byte_bits < data.size());
}
} // namespace detail

/// @brief  The bit field operations of byte arrays (see @ref bytes).
/// @tparam T: the owner type, which provides `endianness`, `size()` and `as_array()`
template <typename T>
struct bytes_ops
{
    /// @brief  The widest bit field value type (also used to copy bit field sets as a whole).
    using int_type = std::uint64_t;
    static constexpr std::size_t storage_bits() { return T::size() * byte_bits; }

  protected:
    using codec = detail::byte_codec<T::endianness>;

  public:
    /// @return the storage value that a composed value starts from (see @ref builder_t): zero bytes
    static constexpr auto initial_value() { return std::array<std::uint8_t, T::size()>{}; }
    /// @brief  Inserts a field's value in a composed storage value, without accessing memory.
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static constexpr void compose_field(std::span<std::uint8_t> storage,
                                        bitfield_props<FIRST_BIT, LAST_BIT> /*props*/,
                                        int_type value)
    {
        using word = codec::template layout<FIRST_BIT, LAST_BIT>::word;
        codec::template write<FIRST_BIT, LAST_BIT>(storage, static_cast<word>(value));
    }
    /// @brief  Inserts an item's value in a composed storage value, without accessing memory.
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
    static constexpr void
    compose_item(std::span<std::uint8_t> storage,
                 regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE> /*props*/,
                 std::size_t index, int_type value)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        props::check_index(index);
        codec::template write<ITEM_SIZE, items_layout<ITEM_SIZE, OFFSET, STRIDE>()>(
            storage, props::offset(index), static_cast<detail::bytes_word_t<ITEM_SIZE>>(value));
    }

  protected:
    template <std::size_t ITEM_SIZE, std::size_t OFFSET, std::size_t STRIDE>
    static constexpr detail::item_layout items_layout()
    {
        if constexpr (((byte_bits % ITEM_SIZE) == 0) and ((OFFSET % ITEM_SIZE) == 0) and
                      ((STRIDE % ITEM_SIZE) == 0))
        {
            return detail::item_layout::single_byte;
        }
        else if constexpr (((ITEM_SIZE % byte_bits) == 0) and ((OFFSET % byte_bits) == 0) and
                           ((STRIDE % byte_bits) == 0))
        {
            return detail::item_layout::byte_aligned;
        }
        else
        {
            return detail::item_layout::any;
        }
    }

    /// @brief  The bit field properties are located at the address of their owner object.
    template <typename Tptr>
    static copy_cv_t<Tptr&, T> owner(Tptr& ptr)
    {
        return detail::descriptor_owner<T>(ptr);
    }

  public:
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
    static void set_field(BITFILLED_FIELD_PROPS_PARAM_T& bf, TVal value)
    {
        detail::check_field<TVal, bytes_ops, FIRST_BIT, LAST_BIT>();
        // only instantiate the byte operations for a valid range (avoiding follow-up errors)
        if constexpr (FIRST_BIT <= LAST_BIT)
        {
            using word = codec::template layout<FIRST_BIT, LAST_BIT>::word;
            codec::template write<FIRST_BIT, LAST_BIT>(owner(bf).as_array(),
                                                       static_cast<word>(value));
        }
    }

    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static TVal get_field(const BITFILLED_FIELD_PROPS_PARAM_T& bf)
    {
        detail::check_field<TVal, bytes_ops, FIRST_BIT, LAST_BIT>();
        // only instantiate the byte operations for a valid range (avoiding follow-up errors)
        if constexpr (FIRST_BIT <= LAST_BIT)
        {
            auto typeval =
                static_cast<TVal>(codec::template read<FIRST_BIT, LAST_BIT>(owner(bf).as_array()));
            return bitfield_props<FIRST_BIT, LAST_BIT>::sign_extend(typeval);
        }
        else
        {
            return TVal{};
        }
    }

    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t STRIDE = ITEM_SIZE, typename TVal>
    static BITFILLED_ALWAYS_INLINE void set_item(BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                 std::size_t index, TVal value)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        detail::check_items<TVal, bytes_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
        props::check_index(index);
        codec::template write<ITEM_SIZE, items_layout<ITEM_SIZE, OFFSET, STRIDE>()>(
            owner(bf).as_array(), props::offset(index),
            static_cast<detail::bytes_word_t<ITEM_SIZE>>(value));
    }

    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t STRIDE = ITEM_SIZE>
    static BITFILLED_ALWAYS_INLINE TVal get_item(const BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                 std::size_t index)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        detail::check_items<TVal, bytes_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
        props::check_index(index);
        auto typeval = static_cast<TVal>(
            codec::template read<ITEM_SIZE, items_layout<ITEM_SIZE, OFFSET, STRIDE>()>(
                owner(bf).as_array(), props::offset(index)));
        return props::sign_extend(typeval);
    }
};

/// @brief  bytes is a byte array with a defined endianness, typically representing (a part of)
///         a network protocol data unit, whose bit fields may span multiple bytes.
/// @details The bit fields follow the bit numbering convention of the endianness:
///          - little endian: LSB0, bit 0 is the least significant bit of byte 0,
///            multi-byte fields are little endian (e.g. Bluetooth LE, USB, CAN Intel signals)
///          - big endian: MSB0, bit 0 is the most significant bit of byte 0,
///            multi-byte fields are big endian (e.g. IETF RFC diagrams: IP, TCP, UDP)
///          The type has no alignment requirement and no padding, so it can be copied to
///          and from network buffers as-is.
/// @tparam SIZE: the number of bytes
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit fields
template <std::size_t SIZE, std::endian ENDIAN>
    requires((SIZE > 0) and ((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big)))
struct bytes
{
  protected: // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes)
    std::array<std::uint8_t, SIZE> storage{};

  public:
    using superclass = bytes;
    using bf_ops = bytes_ops<bytes>;
    using array_type = std::array<std::uint8_t, SIZE>;

    static constexpr auto endianness = ENDIAN;

    constexpr bytes() = default;
    constexpr explicit bytes(const array_type& arr) : storage(arr) {}
    /// @brief  Takes a storage value composed from bit field values (see @ref builder_t).
    constexpr bytes(detail::storage_value_tag /*unused*/, const array_type& arr) : storage(arr) {}
    // NOLINTNEXTLINE
    constexpr explicit bytes(const std::uint8_t (&arr)[SIZE])
    {
        std::copy_n(arr, SIZE, storage.data());
    }

    static constexpr std::size_t size() { return SIZE; }
    [[nodiscard]] constexpr std::uint8_t* data() { return storage.data(); }
    [[nodiscard]] constexpr const std::uint8_t* data() const { return storage.data(); }
    [[nodiscard]] constexpr array_type& as_array() { return storage; }
    [[nodiscard]] constexpr const array_type& as_array() const { return storage; }

    friend constexpr bool operator==(const bytes& lhs, const bytes& rhs)
    {
        return lhs.storage == rhs.storage;
    }

    BITFILLED_OPS_FORWARDING
};

/// @brief  Reads a bit field located at a run-time position of a byte span.
/// @details The bit numbering is the same as of @ref bytes:
///          - little endian: LSB0, bit N is (1 << (N % 8)) of byte (N / 8)
///          - big endian: MSB0, bit N is (0x80 >> (N % 8)) of byte (N / 8)
///          The bit range is checked before accessing the data, then only the bytes of
///          the field are accessed. Signed integer values are sign extended.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam TVal: the value type of the bit field
/// @param  data: the bytes containing the bit field
/// @param  first_bit: the first bit of the field's [first_bit, last_bit] range
/// @param  last_bit: the last bit of the field's [first_bit, last_bit] range
/// @return the value of the bit field, or std::nullopt if first_bit > last_bit,
///         or the range doesn't fit in data or in TVal
template <std::endian ENDIAN, typename TVal = std::uint64_t>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr std::optional<TVal> get_bits(std::span<const std::uint8_t> data,
                                                     std::size_t first_bit, std::size_t last_bit)
{
    if (not detail::span_field_fits<TVal>(data, first_bit, last_bit))
    {
        return std::nullopt;
    }
    using word = detail::bytes_value_word_t<TVal>;
    const std::size_t width = 1 + last_bit - first_bit;
    return detail::from_field_word<TVal>(
        detail::byte_codec<ENDIAN>::template read<word>(data, first_bit, width), width);
}

/// @brief  Writes a bit field located at a run-time position of a byte span.
/// @details The bit numbering is the same as of @ref get_bits. The bit range is checked before
///          accessing the data, then only the bytes of the field are accessed, the bits outside
///          the field are preserved. The value is truncated to the width of the field.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam TVal: the value type of the bit field
/// @param  data: the bytes containing the bit field
/// @param  first_bit: the first bit of the field's [first_bit, last_bit] range
/// @param  last_bit: the last bit of the field's [first_bit, last_bit] range
/// @param  value: the new value of the bit field
/// @return true if the field was written, false (leaving data unmodified) if
///         first_bit > last_bit, or the range doesn't fit in data or in TVal
template <std::endian ENDIAN, typename TVal>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr bool set_bits(std::span<std::uint8_t> data, std::size_t first_bit,
                                      std::size_t last_bit, TVal value)
{
    if (not detail::span_field_fits<TVal>(data, first_bit, last_bit))
    {
        return false;
    }
    using word = detail::bytes_value_word_t<TVal>;
    detail::byte_codec<ENDIAN>::template write<word>(data, first_bit, 1 + last_bit - first_bit,
                                                     static_cast<word>(value));
    return true;
}

/// @brief  Reads a bit field located at a compile-time position of a byte span.
/// @details Same as the run-time positioned @ref get_bits, but the bit range is a template
///          argument, so the byte layout is resolved at compile time, with the same byte
///          operations as the bit fields of @ref bytes. Only the span size is checked at run time.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam FIRST_BIT: the first bit of the field's [FIRST_BIT, LAST_BIT] range
/// @tparam LAST_BIT: the last bit of the field's [FIRST_BIT, LAST_BIT] range
/// @tparam TVal: the value type of the bit field
/// @param  data: the bytes containing the bit field
/// @return the value of the bit field, or std::nullopt if the range doesn't fit in data
template <std::endian ENDIAN, std::size_t FIRST_BIT, std::size_t LAST_BIT,
          typename TVal = std::uint64_t>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr std::optional<TVal> get_bits(std::span<const std::uint8_t> data)
{
    detail::check_static_span_field<TVal, FIRST_BIT, LAST_BIT>();
    // only instantiate the byte operations for a valid range (avoiding follow-up errors)
    if constexpr (FIRST_BIT <= LAST_BIT)
    {
        if ((LAST_BIT / byte_bits) >= data.size())
        {
            return std::nullopt;
        }
        // extend from a word as wide as the value type, the field's own word may be narrower
        return detail::from_field_word<TVal>(
            static_cast<detail::bytes_value_word_t<TVal>>(
                detail::byte_codec<ENDIAN>::template read<FIRST_BIT, LAST_BIT>(data)),
            1 + LAST_BIT - FIRST_BIT);
    }
    else
    {
        return std::nullopt;
    }
}

/// @brief  Writes a bit field located at a compile-time position of a byte span.
/// @details Same as the run-time positioned @ref set_bits, but the bit range is a template
///          argument, so the byte layout is resolved at compile time, with the same byte
///          operations as the bit fields of @ref bytes. Only the span size is checked at run time.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam FIRST_BIT: the first bit of the field's [FIRST_BIT, LAST_BIT] range
/// @tparam LAST_BIT: the last bit of the field's [FIRST_BIT, LAST_BIT] range
/// @param  data: the bytes containing the bit field
/// @param  value: the new value of the bit field, truncated to the width of the field
/// @return true if the field was written, false (leaving data unmodified) if the range
///         doesn't fit in data
template <std::endian ENDIAN, std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr bool set_bits(std::span<std::uint8_t> data, TVal value)
{
    detail::check_static_span_field<TVal, FIRST_BIT, LAST_BIT>();
    // only instantiate the byte operations for a valid range (avoiding follow-up errors)
    if constexpr (FIRST_BIT <= LAST_BIT)
    {
        if ((LAST_BIT / byte_bits) >= data.size())
        {
            return false;
        }
        using word = detail::byte_codec<ENDIAN>::template layout<FIRST_BIT, LAST_BIT>::word;
        detail::byte_codec<ENDIAN>::template write<FIRST_BIT, LAST_BIT>(data,
                                                                        static_cast<word>(value));
        return true;
    }
    else
    {
        return false;
    }
}

} // namespace bitfilled
