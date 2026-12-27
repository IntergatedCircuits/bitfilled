// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <limits>

/// @file
/// @brief  Compile-time traits of the implementation-defined layout of standard C++ bit-fields.
/// @details The standard leaves the allocation and the alignment of bit-fields to the
///          implementation ([class.bit]/1): whether a field may cross the boundary of an allocation
///          unit, in which order fields are allocated within a unit, which unit a field of another
///          declared type goes to, and how bit-fields align the class. These traits measure the
///          choices of the compiler, which differ in practice between the Itanium C++ ABI layout
///          (GCC, Clang) and the Microsoft layout (MSVC, and GCC with -mms-bitfields).
///
///          Guaranteed by the standard, so not a trait:
///          - an unnamed zero-width bit-field aligns the next bit-field to an allocation unit
///            boundary ([class.bit]/2),
///          - a value that fits in the width of the field reads back unchanged ([class.bit]/4),
///            except for enumerations without a fixed underlying type on MSVC
///            (see @ref unfixed_enum_bitfield_is_signed),
///          - a plain (not explicitly signed or unsigned) integral bit-field has the signedness of
///            its declared type (since C++14; `char` itself may be signed or unsigned).
///
///          Not measurable at compile time, so not covered: the width of the accesses to volatile
///          bit-fields (the ARM AAPCS requires the declared type's width, see GCC's
///          -fstrict-volatile-bitfields), and the effect of `#pragma pack` and packed attributes.
///
///          The traits measure unsigned declared types. The positions are measured with
///          `offsetof` of a member following the bit-fields, so a minimum class size or alignment
///          of the ABI doesn't affect them.
// https://en.cppreference.com/w/cpp/language/bit_field
// http://mjfrazer.org/mjfrazer/bitfields/
namespace bitfield_traits
{

/// @brief  The declared types of bit-fields that the unit traits are measured with.
template <typename T>
concept unit_type = std::unsigned_integral<T> and not std::same_as<T, bool>;

/// @brief  Adjacent bit-fields share an allocation unit, while they fit in it.
inline constexpr bool is_packed = []() constexpr
{
    struct s
    {
        unsigned char a : 1;
        unsigned char b : 1;
        unsigned char end;
    };
    return offsetof(s, end) == 1;
}();

/// @brief  A bit-field may cross the boundary of the allocation units of its declared type T
///         ("bit-fields straddle allocation units on some machines and not on others",
///         [class.bit]/1). If not, a field that doesn't fit in the rest of its unit starts a new
///         unit, leaving the rest unused.
template <unit_type T>
inline constexpr bool fields_cross_units = []() constexpr
{
    // b crosses into the second unit, then c fills it exactly, or b and c take a unit each
    // (the width isn't a local constant, which MSVC would report as unused)
    struct s
    {
        T a : std::numeric_limits<T>::digits - 2;
        T b : std::numeric_limits<T>::digits - 2;
        T c : 4;
        unsigned char end;
    };
    return offsetof(s, end) == 2 * sizeof(T);
}();

/// @brief  A bit-field whose declared type has a different size than the previous bit-field's
///         starts a new allocation unit, even if it would fit in the previous one
///         (Microsoft layout).
inline constexpr bool type_change_starts_unit = []() constexpr
{
    struct s
    {
        unsigned char a : 4;
        unsigned int b : 4;
        unsigned char end;
    };
    return offsetof(s, end) != 1;
}();

/// @brief  A named bit-field aligns its class to its declared type, like a member of that type.
/// @note   Only informative where `alignof(unsigned int) > 1`.
inline constexpr bool declared_type_aligns = []() constexpr
{
    struct s
    {
        unsigned char c;
        unsigned int b : 4;
    };
    return alignof(s) == alignof(unsigned int);
}();

/// @brief  An unnamed bit-field also aligns its class to its declared type (Microsoft layout),
///         instead of only occupying bits.
/// @note   Only informative where `alignof(unsigned int) > 1`.
inline constexpr bool unnamed_declared_type_aligns = []() constexpr
{
    struct s
    {
        unsigned char c;
        unsigned int : 4;
    };
    return alignof(s) == alignof(unsigned int);
}();

/// @brief  An unnamed zero-width bit-field also aligns the next member to an allocation unit
///         of its declared type when it follows a member that isn't a bit-field (the standard only
///         specifies its effect on the next bit-field). It doesn't in the Microsoft layout.
/// @note   Only informative where `alignof(unsigned int) > 1`.
inline constexpr bool zero_width_after_plain_member_aligns = []() constexpr
{
    struct s
    {
        unsigned char a;
        unsigned int : 0;
        unsigned char b;
    };
    return offsetof(s, b) != 1;
}();

namespace detail
{
/// @brief  An enumeration without a fixed underlying type, whose values fit in 2 unsigned bits.
// the trait measures an enumeration without a fixed underlying type (an unscoped one,
// as a scoped enumeration's underlying type is always fixed)
// NOLINTNEXTLINE(cppcoreguidelines-use-enum-class,performance-enum-size)
enum unfixed_enum
{
    unfixed_0,
    unfixed_1,
    unfixed_2,
    unfixed_3,
};
} // namespace detail

/// @brief  A bit-field of an enumeration type without a fixed underlying type is signed when the
///         underlying type the compiler chose is signed (MSVC chooses int), so its largest values
///         read back negative. This doesn't conform to [class.bit]/4, which requires the value
///         to read back unchanged when the field is wide enough for all values of the enumeration.
///         Fix the underlying type (e.g. `enum E : unsigned`) to avoid it.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4463) // overflow; assigning a value that the bit-field can't hold
#endif
inline constexpr bool unfixed_enum_bitfield_is_signed = []() constexpr
{
    struct s
    {
        detail::unfixed_enum value : 2;
    };
    s val{};
    val.value = detail::unfixed_3;
    return static_cast<int>(val.value) < 0;
}();
#ifdef _MSC_VER
#pragma warning(pop)
#endif

/// @brief  The bit of a T value that the first bit-field of a T allocation unit occupies:
///         0 if bit-fields are allocated from the least significant bit, or the width of T - 1
///         if from the most significant bit.
/// @details Clang's constant evaluator can't `std::bit_cast` bit-fields (as of Clang 22), so for
///          Clang it is derived from the byte order instead: Clang allocates bit-fields from the
///          least significant bit on little endian targets, and from the most significant bit on
///          big endian targets (its record layout mirrors the bit offsets on big endian targets).
template <unit_type T>
inline constexpr std::size_t first_field_bit = []() constexpr
{
#ifdef __clang__
    return (std::endian::native == std::endian::big)
               ? static_cast<std::size_t>(std::numeric_limits<T>::digits - 1)
               : std::size_t{0};
#else
    struct s
    {
        T first : 1 = 1;
        T rest : std::numeric_limits<T>::digits - 1 = 0;
    };
    // the unit is at the start of the class, which may be larger (minimum class size of the ABI)
    const auto bytes = std::bit_cast<std::array<unsigned char, sizeof(s)>>(s{});
    std::array<unsigned char, sizeof(T)> unit{};
    for (std::size_t i = 0; i < sizeof(T); ++i)
    {
        unit[i] = bytes[i];
    }
    return static_cast<std::size_t>(std::countr_zero(std::bit_cast<T>(unit)));
#endif
}();

/// @brief  The allocation order of bit-fields within a unit: little if the first bit-field takes
///         the least significant bits, big if it takes the most significant bits.
inline constexpr std::endian endianness =
    (first_field_bit<unsigned char> == 0) ? std::endian::little : std::endian::big;

} // namespace bitfield_traits
