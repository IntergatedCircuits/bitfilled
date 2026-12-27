#include "bitfield_traits.hpp"
#include <array>
#include <bit>
#include <boost/ut.hpp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

using namespace bitfield_traits;
using namespace boost::ut;

// The expected traits of the tested compilers and targets: the Microsoft layout of MSVC, and the
// Itanium C++ ABI layout of GCC and Clang (x86-64 SysV, AArch64, ARM AAPCS). Not tested:
// GCC on Windows, which uses the Microsoft layout (-mms-bitfields), and targets with
// alignof(unsigned int) == 1 (e.g. AVR), where the alignment traits aren't informative.
static_assert(is_packed);
static_assert(not fields_cross_units<std::uint8_t>);
static_assert(not fields_cross_units<std::uint16_t>);
static_assert(not fields_cross_units<std::uint32_t>);
static_assert(not fields_cross_units<std::uint64_t>);
static_assert(declared_type_aligns);
#ifdef _MSC_VER
static_assert(type_change_starts_unit);
static_assert(unnamed_declared_type_aligns);
static_assert(not zero_width_after_plain_member_aligns);
static_assert(unfixed_enum_bitfield_is_signed);
#else
static_assert(not type_change_starts_unit);
static_assert(not unnamed_declared_type_aligns);
static_assert(zero_width_after_plain_member_aligns);
static_assert(not unfixed_enum_bitfield_is_signed);
#endif
// the tested targets allocate bit-fields in their byte order
static_assert(endianness == std::endian::native);
static_assert(first_field_bit<std::uint32_t> ==
              ((std::endian::native == std::endian::little) ? 0 : 31));

namespace
{
/// @return the bit of a T value that the first bit-field of a T unit occupies, measured by the
///         generated code (Clang's @ref first_field_bit is derived, not measured)
template <typename T>
std::size_t generated_first_field_bit()
{
    struct s
    {
        T first : 1;
        T rest : std::numeric_limits<T>::digits - 1;
    };
    volatile T one = 1; // a run-time value, written by the generated code
    s val{};
    val.first = one;
    T unit{};
    std::memcpy(&unit, &val, sizeof(T));
    return static_cast<std::size_t>(std::countr_zero(unit));
}

enum generated_enum
{
    generated_0,
    generated_1,
    generated_2,
    generated_3,
};
} // namespace

const suite<"bitfield_traits"> bitfield_traits_suite = []
{
    "first_field_bit matches the generated code"_test = []
    {
        expect(first_field_bit<std::uint8_t> == generated_first_field_bit<std::uint8_t>());
        expect(first_field_bit<std::uint16_t> == generated_first_field_bit<std::uint16_t>());
        expect(first_field_bit<std::uint32_t> == generated_first_field_bit<std::uint32_t>());
        expect(first_field_bit<std::uint64_t> == generated_first_field_bit<std::uint64_t>());
    };

    "unfixed_enum_bitfield_is_signed matches the generated code"_test = []
    {
        struct s
        {
            generated_enum value : 2;
        };
        volatile auto three = generated_3; // a run-time value, written by the generated code
        s val{};
        val.value = three;
        expect((static_cast<int>(val.value) < 0) == unfixed_enum_bitfield_is_signed);
    };
};
