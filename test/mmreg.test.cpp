#include <bit>
#include "bitfilled.hpp"
#include "field_traits.hpp"
#include <boost/ut.hpp>
#include <type_traits>
#include <utility>
#ifdef __linux__
#include <sys/mman.h>
#endif

using namespace bitfilled;
using namespace boost::ut;

enum enumeration : std::uint8_t
{
    ENUMERATOR_0 = 0,
    ENUMERATOR_1 = 1,
    ENUMERATOR_2 = 2,
    ENUMERATOR_3 = 3,
};

struct memory_mapped_reg : BF_MMREG(std::uint8_t, rw)
{
    BF_OWNER(memory_mapped_reg)
    using superclass::operator=;

    BF_MMREGBITS(bool, r, 0) boolean;
    BF_MMREGBITS(std::endian, rw, 1, 2) enumerated;
    BF_MMREGBITS(std::int32_t, w, 3, 7) integer;
};
static_assert(sizeof(memory_mapped_reg) == sizeof(std::uint8_t));

template <enum bitfilled::access ACCESS>
struct mmr : public bitfilled::mmreg<std::uint8_t, ACCESS>
{
    using base_type = bitfilled::mmreg<std::uint8_t, ACCESS>;
    using base_type::operator=;
    BF_TEMPLATE_OWNER(mmr, base_type)

    // BF_MMREGBITS(bool, r, 0)  d;

    using boolean_t = bitfilled::regbitfield<bool, bf_ops, ACCESS, 0>;
    [[no_unique_address]] boolean_t boolean;

    using enumeration_t = bitfilled::regbitfield<enumeration, bf_ops, ACCESS, 1, 2>;
    [[no_unique_address]] enumeration_t enumerated;

    using integer_t = bitfilled::regbitfield<std::int32_t, bf_ops, ACCESS, 3, 7>;
    [[no_unique_address]] integer_t integer;
};
static_assert(sizeof(mmr<access::rw>) == sizeof(std::uint8_t));

// register definitions in the style of the svd2mmregmap.py generator
struct rw_reg : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(rw_reg)
    BF_MMREGBITS(bool, r, 16) COUNTFLAG;
    BF_MMREGBITS(bool, rw, 0) ENABLE;
    BF_MMREGBITS(std::uint32_t, rw, 4, 7) MODE;
    BF_MMREGBITSET(bool, rw, 1, 4, 8) LINES;
};
struct r_reg : BF_MMREG(std::uint32_t, r)
{
    BF_COPY_SUPERCLASS(r_reg)
    BF_MMREGBITS(bool, r, 31) NOREF;
    BF_MMREGBITS(std::uint32_t, rw, 0, 23) TENMS; // declared rw, but the register is read-only
    BF_MMREGBITSET(bool, r, 1, 4, 24) STATES;
};
struct w_reg : BF_MMREG(std::uint32_t, w)
{
    BF_COPY_SUPERCLASS(w_reg)
    BF_MMREGBITS(std::uint32_t, w, 0, 15) DATA;
    BF_MMREGBITSET(bool, w, 1, 4, 16) SET;
};

// whole bit field sets convert from and to integers, as their access allows
static_assert(std::is_assignable_v<decltype((std::declval<rw_reg&>().LINES)), std::uint32_t>);
static_assert(std::is_convertible_v<decltype((std::declval<rw_reg&>().LINES)), std::uint32_t>);
static_assert(!std::is_convertible_v<decltype((std::declval<w_reg&>().SET)), std::uint32_t>);
static_assert(!std::is_assignable_v<decltype((std::declval<r_reg&>().STATES)), std::uint32_t>);

// deprecated: the bit field operations as an argument of BF_MMREG, instead of bf_mmr_ops
struct ops_argument_reg : BF_MMREG(std::uint32_t, rw, ::bitfilled::bitband<0x4000'0000>)
{
    BF_COPY_SUPERCLASS(ops_argument_reg)
    BF_MMREGBITS(bool, rw, 0) EN;
};
static_assert(
    std::is_same_v<ops_argument_reg::superclass,
                   mmreg<std::uint32_t, access::rw, ::bitfilled::bitband<0x4000'0000>>>);

// construction and copying never executes bit field code
static_assert(bitfilled_test::passive_owner<memory_mapped_reg>);
static_assert(bitfilled_test::passive_owner<mmr<access::rw>>);
static_assert(bitfilled_test::passive_owner<rw_reg>);
static_assert(
    []
    {
        const rw_reg original{0x10003};
        const rw_reg copy{original};
        return copy == 0x10003;
    }());
// read-only and write-only registers can't be copied (regardless of their fields)
static_assert(sizeof(r_reg) == sizeof(std::uint32_t) and not std::is_copy_constructible_v<r_reg>);
static_assert(sizeof(w_reg) == sizeof(std::uint32_t) and not std::is_copy_constructible_v<w_reg>);

static_assert(StatelessField<decltype(rw_reg::COUNTFLAG)>);
static_assert(StatelessField<decltype(rw_reg::LINES)>);
static_assert(StatelessField<decltype(r_reg::STATES)>);
static_assert(StatelessField<decltype(w_reg::SET)>);
static_assert(StatelessField<mmr<access::r>::integer_t>);

// field access is limited by both the field's and the register's access rights
static_assert(decltype(rw_reg::COUNTFLAG)::access() == access::r);
static_assert(decltype(r_reg::TENMS)::access() == access::r);
static_assert(decltype(w_reg::DATA)::access() == access::w);
static_assert(ReadableField<BF_TEST_MEMBER_T(volatile rw_reg, COUNTFLAG)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(volatile rw_reg, COUNTFLAG)>);
static_assert(not BF_TEST_VALID(volatile rw_reg, self.COUNTFLAG = self.COUNTFLAG));
static_assert(BF_TEST_VALID(volatile rw_reg, self.ENABLE = self.ENABLE));
static_assert(ReadableItems<BF_TEST_MEMBER_T(volatile rw_reg, LINES)>);
static_assert(WritableItems<BF_TEST_MEMBER_T(volatile rw_reg, LINES)>);
static_assert(ReadableField<BF_TEST_MEMBER_T(volatile r_reg, TENMS)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(volatile r_reg, TENMS)>);
static_assert(ReadableItems<BF_TEST_MEMBER_T(volatile r_reg, STATES)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(volatile r_reg, STATES)>);
static_assert(not BF_TEST_VALID(volatile r_reg, self = 1U));
static_assert(WritableField<BF_TEST_MEMBER_T(volatile w_reg, DATA)>);
static_assert(not ReadableField<BF_TEST_MEMBER_T(volatile w_reg, DATA)>);
static_assert(WritableItems<BF_TEST_MEMBER_T(volatile w_reg, SET)>);
static_assert(not ReadableItems<BF_TEST_MEMBER_T(volatile w_reg, SET)>);
static_assert(not BF_TEST_VALID(volatile w_reg, self.SET[1] = self.SET[2]));
// bit fields of volatile registers can't be copied out either
static_assert(not BF_TEST_VALID(volatile rw_reg,
                                std::remove_cvref_t<decltype(self.ENABLE)>{self.ENABLE}));

// register ops are looked up from where the register is defined (bf_mmr_ops)
struct tagged_ops : bitfilled::base
{};
template <typename TReg, typename TOps, enum access ACCESS = access::rw>
consteval bool uses_ops()
{
    return std::is_base_of_v<bitfilled::mmreg<std::uint32_t, ACCESS, TOps>, TReg>;
}

struct global_reg : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(global_reg)
};
static_assert(uses_ops<global_reg, bitfilled::base>());

struct tagged_peripheral
{
    using bf_mmr_ops = tagged_ops;
    struct reg_t : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(reg_t)
        BF_MMREGBITS(bool, rw, 0) EN;
    } REG;
};
static_assert(uses_ops<tagged_peripheral::reg_t, tagged_ops>());

struct plain_peripheral
{
    struct outer_t : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(outer_t)
        using bf_mmr_ops = tagged_ops; // applies to the registers nested in this one
        struct inner_t : BF_MMREG(std::uint32_t, rw)
        {
            BF_COPY_SUPERCLASS(inner_t)
        };
    } REG;
};
static_assert(uses_ops<plain_peripheral::outer_t, bitfilled::base>());
static_assert(uses_ops<plain_peripheral::outer_t::inner_t, tagged_ops>());

template <std::uintptr_t BASE>
struct template_peripheral
{
    using bf_mmr_ops = bitfilled::bitband<BASE>;
    // the register's base is dependent, so it names its base explicitly
    struct reg_t : BF_MMREG(std::uint32_t, r)
    {
        BF_TEMPLATE_OWNER(reg_t, bitfilled::mmreg<std::uint32_t, access::r, bf_mmr_ops>)
        BF_MMREGBITS(bool, r, 0) READY;
    } REG;
    static_assert(sizeof(reg_t) == sizeof(std::uint32_t));
};
static_assert(uses_ops<template_peripheral<0x4000'0000>::reg_t, bitfilled::bitband<0x4000'0000>,
                       access::r>());

namespace ops_namespace
{
using bf_mmr_ops = tagged_ops;
struct reg_t : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(reg_t)
};
} // namespace ops_namespace
static_assert(uses_ops<ops_namespace::reg_t, tagged_ops>());

static_assert(not BF_TEST_VALID(volatile w_reg, self = std::declval<const w_reg&>()));

// bit-band ops: the alias region doesn't exist on the host, these types only exercise the paths
// that must not use it (any alias access would crash)
using test_bitband = bitfilled::bitband<0x4000'0000>;
struct bitband_int : bitfilled::host_integer<std::uint32_t, test_bitband>
{
    BF_COPY_SUPERCLASS(bitband_int)
    BF_BITS(bool, 3) FLAG;
    BF_BITSET(bool, 1, 4, 8) LINES;
};
static_assert(sizeof(bitband_int) == sizeof(std::uint32_t));
struct bitband_reg : bitfilled::mmreg<std::uint32_t, access::rw, test_bitband>
{
    BF_COPY_SUPERCLASS(bitband_reg)
    BF_MMREGBITS(bool, rw, 3) FLAG;
    BF_MMREGBITS(bool, rw, 9) EN;
    BF_MMREGBITS(std::uint8_t, rw, 4, 7) MODE;
    BF_MMREGBITSET(bool, rw, 1, 4, 16) LINES;
};

#ifdef __linux__
/// @brief  An emulation of the bit-band alias region of test_bitband, to observe alias accesses.
/// @details On Cortex-M3/M4, the bit-band alias region maps every bit of the bit-band region to
///          a 32-bit word of its own: writing 0 or 1 to the word clears or sets the bit, reading
///          it returns the bit. For test_bitband (bitband<0x4000'0000>), the alias region starts
///          at 0x4200'0000, and the word of bit N of the byte at A is at
///          0x4200'0000 + (A & 0xF'FFFF) * 32 + N * 4. The host has no such region, so an alias
///          access would hit unmapped memory and crash the test.
///
///          mmap() asks the operating system to map memory into the address space of the
///          process. Here it maps zero-filled (MAP_ANONYMOUS), private (MAP_PRIVATE), readable and
///          writeable (PROT_READ | PROT_WRITE) memory exactly at 0x4200'0000, and refuses
///          (MAP_FIXED_NOREPLACE) instead of replacing anything already mapped there.
///          The mapping covers the alias words of the whole 1 MiB bit-band region (32 MiB),
///          as the test objects can be anywhere in memory (only the low 20 bits of their address
///          are used, just as on the hardware). munmap() releases the memory.
///
///          The alias accesses of the bit-band ops then read and write this plain memory,
///          and the test reads and writes the same words through word(). Unlike on hardware,
///          the alias words and the owners are unrelated memory: an alias write doesn't change
///          the owner, and an alias read doesn't see the owner's bits. That's what makes the
///          tests tell apart whether a field was accessed through the alias or through its owner.
class alias_region
{
    static constexpr std::uintptr_t address = 0x4200'0000;
    static constexpr std::size_t size = std::size_t{0x10'0000} << 5U; // 1 MiB * 32 bits / byte

    void* memory_;

  public:
    alias_region()
        : memory_(::mmap(reinterpret_cast<void*>(address), size, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0))
    {}
    ~alias_region()
    {
        if (mapped())
        {
            ::munmap(memory_, size);
        }
    }
    alias_region(const alias_region&) = delete;
    alias_region& operator=(const alias_region&) = delete;
    alias_region(alias_region&&) = delete;
    alias_region& operator=(alias_region&&) = delete;

    /// @return whether the region is mapped (mmap() returns MAP_FAILED on failure, and a
    ///         different address if the kernel predates MAP_FIXED_NOREPLACE and the address is
    ///         taken)
    [[nodiscard]] bool mapped() const { return memory_ == reinterpret_cast<void*>(address); }
    /// @return the alias word of a bit of an object (only valid while the region is mapped)
    static volatile std::uint32_t& word(const volatile void* owner, std::size_t bit)
    {
        return *reinterpret_cast<volatile std::uint32_t*>(
            address | ((reinterpret_cast<std::uintptr_t>(owner) & 0xF'FFFF) << 5U) | (bit << 2U));
    }
};
#endif

const suite<"mmreg"> mmreg = []
{
    "mmregs assignment"_test = []
    {
        std::uint8_t values[static_cast<unsigned>(access::rw) + 1]{0, 42, 0, 0};
        volatile mmr<access::rw> rw1;
        auto& rw2 =
            reinterpret_cast<volatile mmr<access::rw>&>(values[static_cast<unsigned>(access::rw)]);
        auto& ro =
            reinterpret_cast<volatile mmr<access::r>&>(values[static_cast<unsigned>(access::r)]);
        auto& wo =
            reinterpret_cast<volatile mmr<access::w>&>(values[static_cast<unsigned>(access::w)]);

#if BITFILLED_ASSIGN_RETURNS_REF
        wo = rw1 = rw2 = ro;
#else
        rw2 = ro;
        rw1 = rw2;
        wo = rw1;
#endif
        expect(ro == 42);
        expect(rw2 == 42);
        expect(rw1 == 42);
    };

    "mmregs field assignment"_test = []
    {
        std::uint8_t values[static_cast<unsigned>(access::rw) + 1]{};
        volatile mmr<access::rw> rw1;
        auto& rw2 =
            reinterpret_cast<volatile mmr<access::rw>&>(values[static_cast<unsigned>(access::rw)]);
        auto& ro =
            reinterpret_cast<volatile mmr<access::r>&>(values[static_cast<unsigned>(access::r)]);
        auto& wo =
            reinterpret_cast<volatile mmr<access::w>&>(values[static_cast<unsigned>(access::w)]);

        values[static_cast<unsigned>(access::r)] = 3 << mmr<access::rw>::integer_t::offset();

        const int integer = ro.integer;
        expect(ro.integer == 3);
        expect(integer == 3);
        wo.integer = integer;

#if BITFILLED_ASSIGN_RETURNS_REF
        wo.integer = rw1.integer = rw2.integer = ro.integer;
#else
        rw2.integer = ro.integer;
        rw1.integer = rw2.integer;
        wo.integer = rw1.integer;
#endif
        expect(ro == (3 << ro.integer.offset()));
        expect(rw1 == (3 << rw1.integer.offset()));
        expect(rw2 == (3 << rw2.integer.offset()));
    };

    "mmregs reference"_test = []
    {
        std::uint8_t storage[static_cast<unsigned>(access::rw) + 1]{};
        volatile mmr<access::rw> rw1;
        auto& rw2 =
            reinterpret_cast<volatile mmr<access::rw>&>(storage[static_cast<unsigned>(access::rw)]);
        auto& ro =
            reinterpret_cast<volatile mmr<access::r>&>(storage[static_cast<unsigned>(access::r)]);
        auto& wo =
            reinterpret_cast<volatile mmr<access::w>&>(storage[static_cast<unsigned>(access::w)]);
        volatile std::uint8_t& raw_rw1 = rw1;
        volatile std::uint8_t& raw_rw2 = rw2;
        const volatile std::uint8_t& raw_ro = ro;

        expect(reinterpret_cast<std::uintptr_t>(&raw_rw1) ==
               reinterpret_cast<std::uintptr_t>(&rw1));
        expect(reinterpret_cast<std::uintptr_t>(&raw_rw2) ==
               reinterpret_cast<std::uintptr_t>(&rw2));
        expect(reinterpret_cast<std::uintptr_t>(&raw_ro) == reinterpret_cast<std::uintptr_t>(&ro));
        raw_rw1 = 0xaa;
        expect(rw1 == 0xaa);
        wo = 0xaa;
        wo = ro;
    };

    "mmregs bit field sets"_test = []
    {
        std::uint32_t values[3]{0x05000000, 0, 0};
        auto& ro = reinterpret_cast<volatile r_reg&>(values[0]);
        auto& wo = reinterpret_cast<volatile w_reg&>(values[1]);
        auto& rw = reinterpret_cast<volatile rw_reg&>(values[2]);

        expect(that % bitfilled_test::value_of(ro.STATES[0]) == true);
        expect(that % bitfilled_test::value_of(ro.STATES[1]) == false);
        expect(that % bitfilled_test::value_of(ro.STATES[2]) == true);

        // write-only: the other bits are written as zero, without reading the register first
        values[1] = 0xffffffff;
        wo.SET[2] = true;
        expect(that % values[1] == (1U << 18));

        rw.LINES[1] = true;
        rw.LINES[3] = true;
        rw.ENABLE = true;
        expect(that % values[2] == ((1U << 9) | (1U << 11) | 1U));
        rw.LINES[1] = false;
        expect(that % bitfilled_test::value_of(rw.LINES[1]) == false);
        expect(that % values[2] == ((1U << 11) | 1U));

        // all items at once, as an integer (e.g. a multi-bit value that the SVD splits into bits)
        rw.LINES = 0b0110U;
        expect(that % values[2] == ((0b0110U << 8) | 1U));
        expect(that % static_cast<std::uint32_t>(rw.LINES) == 0b0110U);
        expect(that % static_cast<std::uint32_t>(ro.STATES) == 0b0101U);
        values[1] = 0xffffffff;
        wo.SET = 0b1001U;
        expect(that % values[1] == (0b1001U << 16));
    };
    "bit-band ops without alias access"_test = []
    {
        // non-volatile owners (e.g. copies) never use the alias
        bitband_int value;
        value = 0;
        value.FLAG = true;
        value.LINES[2] = true;
        expect(that % static_cast<std::uint32_t>(value) == ((1U << 3) | (1U << 10)));
        expect(that % bitfilled_test::value_of(value.FLAG) == true);
        expect(that % bitfilled_test::value_of(value.LINES[2]) == true);
    };
#ifdef __linux__
    // checks which accesses use the bit-band alias region, see alias_region
    "bit-band alias access"_test = []
    {
        const alias_region alias;
        expect(fatal(alias.mapped())) << "the emulated alias region couldn't be mapped";

        std::uint32_t storage = 0;
        auto& reg = reinterpret_cast<volatile bitband_reg&>(storage);
        // volatile single bits use the alias (which doesn't update the owner on the host)
        reg.EN = true;
        reg.LINES[2] = true;
        expect(that % alias_region::word(&reg, 9) == 1U);
        expect(that % alias_region::word(&reg, 18) == 1U);
        expect(that % storage == 0U);
        alias_region::word(&reg, 3) = 1;
        alias_region::word(&reg, 17) = 1;
        expect(that % bitfilled_test::value_of(reg.FLAG) == true);
        expect(that % bitfilled_test::value_of(reg.LINES[1]) == true);
        // multi-bit fields use the owner
        reg.MODE = 0xAU;
        expect(that % storage == 0xA0U);
        expect(that % bitfilled_test::value_of(reg.MODE) == 0xAU);

        // non-volatile owners never use the alias
        bitband_reg copy;
        copy = 0;
        copy.FLAG = false;
        copy.EN = true;
        copy.LINES[0] = true;
        expect(that % static_cast<std::uint32_t>(copy) == ((1U << 9) | (1U << 16)));
        expect(that % alias_region::word(&copy, 9) == 0U);
        expect(that % alias_region::word(&copy, 16) == 0U);
        expect(that % bitfilled_test::value_of(copy.FLAG) == false);
        alias_region::word(&copy, 3) = 1;
        expect(that % bitfilled_test::value_of(copy.FLAG) == false);
    };
#endif
};
