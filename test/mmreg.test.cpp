#include <array>
#include <bit>
#include <utility>
#include "bitfilled.hpp"
#include "field_traits.hpp"
#include <boost/ut.hpp>
#include <type_traits>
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
// readable registers can be copied into RAM snapshots, write-only registers can't be copied
static_assert(sizeof(r_reg) == sizeof(std::uint32_t) and std::is_copy_constructible_v<r_reg>);
static_assert(sizeof(w_reg) == sizeof(std::uint32_t) and not std::is_copy_constructible_v<w_reg>);
static_assert(not std::is_copy_assignable_v<w_reg>);
static_assert(bitfilled_test::passive_owner<r_reg>);
// read-only fields don't prevent copy assigning their owner, the storage copy carries their bits
static_assert(std::is_copy_assignable_v<rw_reg> and std::is_copy_assignable_v<r_reg>);
// a read-only register is snapshotted from the volatile register, but never written
static_assert(std::is_assignable_v<r_reg&, volatile r_reg&>);
static_assert(not std::is_assignable_v<volatile r_reg&, const r_reg&>);
static_assert(not std::is_assignable_v<volatile r_reg&, volatile r_reg&>);
// a register map with a gap between its registers: the gap keeps the offsets, and the map can be
// constructed (e.g. as simulated registers in RAM)
struct gapped_map
{
    rw_reg FIRST;
    BF_MMREG_RESERVED(4, 2)
    r_reg SECOND;
};
static_assert(sizeof(gapped_map) == 4 * sizeof(std::uint32_t));
static_assert(std::is_default_constructible_v<gapped_map>);
static_assert(std::is_copy_constructible_v<gapped_map>);
static_assert(sizeof(bitfilled::mmreg_reserved<2, 3>) == 3 * sizeof(std::uint16_t));

// the owner's copy assignment of read-only fields isn't available field by field
static_assert(not BF_TEST_VALID(rw_reg, self.COUNTFLAG = self.COUNTFLAG));
static_assert(not BF_TEST_VALID(r_reg, self.STATES = self.STATES));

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

// write-action masks (SVD modifiedWriteValues)
struct one_to_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0)
{
    BF_COPY_SUPERCLASS(one_to_reg)
    BF_MMREGBITS(bool, rw, 0) FLAG0; // oneToClear
    BF_MMREGBITS(bool, rw, 1) FLAG1; // oneToClear
    BF_MMREGBITS(std::uint8_t, rw, 8, 15) MODE;
    BF_MMREGBITSET(bool, rw, 1, 8, 8) ITEM;
};
struct zero_to_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0, 0x0000'000F)
{
    BF_COPY_SUPERCLASS(zero_to_reg)
    BF_MMREGBITS(std::uint8_t, rw, 8, 15) MODE;
};
struct flags_only_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0xFFFF'00FF, 0)
{
    BF_COPY_SUPERCLASS(flags_only_reg)
    BF_MMREGBITS(std::uint8_t, rw, 8, 15) MODE;
};
// write-only register with zeroTo* bits
struct zero_to_w_reg : BF_MMREG_MODWRITE(std::uint32_t, w, 0, 0x0000'000F)
{
    BF_COPY_SUPERCLASS(zero_to_w_reg)
    BF_MMREGBITS(std::uint8_t, w, 8, 15) MODE;
};
// zero-fill bits (read-only or reserved) are written as 0 when the write doesn't read the register
struct zero_fill_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0, 0xFFFF'0000)
{
    BF_COPY_SUPERCLASS(zero_fill_reg)
    BF_MMREGBITS_ACT(bool, rw, clear, 1, 1) FLAG1; // oneToClear
    BF_MMREGBITS(std::uint8_t, rw, 8, 15) MODE;
    BF_MMREGBITS(std::uint8_t, r, 16, 23) STATUS;
};
// every bit is an action or zero-fill bit: field writes don't read the register
struct zero_fill_flags_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'00FF, 0, 0xFFFF'FF00)
{
    BF_COPY_SUPERCLASS(zero_fill_flags_reg)
    BF_MMREGBITS_ACT(bool, rw, clear, 1, 1) FLAG1;  // oneToClear
    BF_MMREGBITSET_ACT(bool, rw, set, 1, 4, 4) REQ; // oneToSet
    BF_MMREGBITS(std::uint8_t, r, 24, 31) STATUS;
};
static_assert(sizeof(one_to_reg) == sizeof(std::uint32_t));
static_assert(sizeof(zero_fill_reg) == sizeof(std::uint32_t));
static_assert(sizeof(zero_fill_flags_reg) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<zero_fill_reg>);
static_assert(sizeof(zero_to_reg) == sizeof(std::uint32_t));
static_assert(sizeof(flags_only_reg) == sizeof(std::uint32_t));
static_assert(sizeof(zero_to_w_reg) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<one_to_reg>);
static_assert(bitfilled_test::passive_owner<zero_to_reg>);
static_assert(StatelessField<decltype(one_to_reg::FLAG0)>);
static_assert(StatelessField<decltype(one_to_reg::ITEM)>);
static_assert(StatelessField<decltype(zero_to_w_reg::MODE)>);
static_assert(one_to_reg::one_to_mask == 0x0000'000F and one_to_reg::zero_to_mask == 0);
static_assert(zero_to_reg::one_to_mask == 0 and zero_to_reg::zero_to_mask == 0x0000'000F);
static_assert(rw_reg::one_to_mask == 0 and rw_reg::zero_to_mask == 0);
static_assert(zero_fill_reg::zero_fill_mask == 0xFFFF'0000 and one_to_reg::zero_fill_mask == 0);
static_assert(rw_reg::zero_fill_mask == 0);

// fields with write actions (oneTo* / zeroTo*) provide the action member function
struct action_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'00FF, 0x0000'FF00)
{
    BF_COPY_SUPERCLASS(action_reg)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) PE;                 // oneToClear
    BF_MMREGBITSET_ACT(bool, rw, set, 1, 4, 4) FLAG;            // oneToSet
    BF_MMREGBITS_ACT(std::uint8_t, rw, toggle, 8, 11) T;        // zeroToToggle
    BF_MMREGBITSET_ACT(bool, rw, clear, 1, 4, 12) ZC;           // zeroToClear
    BF_MMREGBITS(std::uint8_t, rw, 16, 23) MODE;
};
static_assert(bitfilled_test::passive_owner<action_reg>);
static_assert(StatelessField<decltype(action_reg::PE)>);
static_assert(StatelessField<decltype(action_reg::FLAG)>);
static_assert(ActionField<BF_TEST_MEMBER_T(volatile action_reg, PE), write_action::clear>);
static_assert(not ActionField<BF_TEST_MEMBER_T(volatile action_reg, PE), write_action::set>);
static_assert(not ActionField<BF_TEST_MEMBER_T(volatile action_reg, PE), write_action::toggle>);
static_assert(ActionItems<BF_TEST_MEMBER_T(volatile action_reg, FLAG), write_action::set>);
static_assert(ActionField<BF_TEST_MEMBER_T(volatile action_reg, FLAG), write_action::set>);
static_assert(not ActionField<BF_TEST_MEMBER_T(volatile action_reg, FLAG), write_action::clear>);
static_assert(ActionField<BF_TEST_MEMBER_T(volatile action_reg, T), write_action::toggle>);
static_assert(not ActionField<BF_TEST_MEMBER_T(volatile action_reg, MODE), write_action::clear>);

// a bit can't be in more than one mask
template <std::uint32_t ONE_TO, std::uint32_t ZERO_TO, std::uint32_t ZERO_FILL = 0>
concept valid_masks = requires {
    typename bitfilled::mmreg<std::uint32_t, access::rw, bitfilled::base, ONE_TO, ZERO_TO,
                              ZERO_FILL>;
};
static_assert(valid_masks<0x1, 0x2>);
static_assert(valid_masks<0xFFFF'FFFF, 0>);
static_assert(not valid_masks<0x1, 0x1>);
static_assert(not valid_masks<0xF0, 0x1F>);
static_assert(valid_masks<0x1, 0x2, 0xFFFF'FFFC>);
static_assert(not valid_masks<0x1, 0, 0x1>);
static_assert(not valid_masks<0, 0x2, 0x3>);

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
    struct modwrite_t : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x1, 0)
    {
        BF_COPY_SUPERCLASS(modwrite_t)
        BF_MMREGBITS(bool, rw, 0) FLAG;
    } SR;
};
static_assert(uses_ops<tagged_peripheral::reg_t, tagged_ops>());
static_assert(std::is_base_of_v<bitfilled::mmreg<std::uint32_t, access::rw, tagged_ops, 0x1, 0>,
                                tagged_peripheral::modwrite_t>);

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

// write-once registers (SVD writeOnce, read-writeOnce): written whole, fields only on a copy
struct w1_reg : BF_MMREG(std::uint32_t, w1)
{
    BF_COPY_SUPERCLASS(w1_reg)
    BF_MMREGBITS(std::uint8_t, rw, 0, 3) MODE;
    BF_MMREGBITS(bool, rw, 4) LOCK;
    BF_MMREGBITSET(bool, rw, 1, 2, 5) EN;
};
struct rw1_reg : BF_MMREG(std::uint32_t, rw1)
{
    BF_COPY_SUPERCLASS(rw1_reg)
    BF_MMREGBITS(std::uint8_t, rw, 0, 3) MODE;
    BF_MMREGBITS(bool, rw, 4) LOCK;
    BF_MMREGBITSET(bool, rw, 1, 2, 5) EN;
};
// a write-once field in an ordinary register
struct once_field_reg : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(once_field_reg)
    BF_MMREGBITS(bool, rw1, 0) KEY;
    BF_MMREGBITS(bool, rw, 1) EN;
};
static_assert(sizeof(w1_reg) == sizeof(std::uint32_t));
static_assert(sizeof(once_field_reg) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<rw1_reg>);
static_assert(bitfilled_test::passive_owner<once_field_reg>);
static_assert(StatelessField<decltype(w1_reg::MODE)>);
static_assert(StatelessField<decltype(rw1_reg::EN)>);
static_assert(StatelessField<decltype(once_field_reg::KEY)>);
// write-only registers can't be copied, write-once ones neither
static_assert(not std::is_copy_constructible_v<w1_reg>);

// the once property is kept from either side
static_assert(is_once<access::w1> and is_once<access::rw1> and not is_once<access::rw>);
static_assert(is_writeonly<access::w1> and is_readwrite<access::rw1>);
static_assert(decltype(w1_reg::MODE)::access() == access::w1);
static_assert(decltype(rw1_reg::MODE)::access() == access::rw1);
static_assert(decltype(once_field_reg::KEY)::access() == access::rw1);
static_assert(decltype(once_field_reg::EN)::access() == access::rw);

// fields are written on a copy, not on the register
static_assert(WritableField<BF_TEST_MEMBER_T(w1_reg, MODE)>);
static_assert(WritableItems<BF_TEST_MEMBER_T(w1_reg, EN)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(volatile w1_reg, MODE)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(volatile w1_reg, EN)>);
static_assert(not ReadableField<BF_TEST_MEMBER_T(w1_reg, MODE)>);
static_assert(WritableField<BF_TEST_MEMBER_T(rw1_reg, MODE)>);
static_assert(BF_TEST_VALID(rw1_reg, self.EN = self.EN));
static_assert(not WritableField<BF_TEST_MEMBER_T(volatile rw1_reg, MODE)>);
static_assert(not BF_TEST_VALID(volatile rw1_reg, self.MODE = self.MODE));
static_assert(not WritableItems<BF_TEST_MEMBER_T(volatile rw1_reg, EN)>);
static_assert(not BF_TEST_VALID(volatile rw1_reg, self.EN = self.EN));
static_assert(ReadableField<BF_TEST_MEMBER_T(volatile rw1_reg, MODE)>);
static_assert(ReadableItems<BF_TEST_MEMBER_T(volatile rw1_reg, EN)>);
static_assert(WritableField<BF_TEST_MEMBER_T(once_field_reg, KEY)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(volatile once_field_reg, KEY)>);
static_assert(WritableField<BF_TEST_MEMBER_T(volatile once_field_reg, EN)>);
// the copy is stored in the register as a whole
static_assert(BF_TEST_VALID(volatile w1_reg, self = std::declval<const w1_reg&>()));
static_assert(BF_TEST_VALID(volatile rw1_reg, self = std::declval<const rw1_reg&>()));
static_assert(BF_TEST_VALID(volatile w1_reg, self = 1U));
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
struct bitband_sr : bitfilled::mmreg<std::uint32_t, access::rw, test_bitband, 0x0000'000F, 0>
{
    BF_COPY_SUPERCLASS(bitband_sr)
    BF_MMREGBITS(bool, rw, 1) FLAG1;
    BF_MMREGBITS(bool, rw, 9) EN;
    BF_MMREGBITSET(bool, rw, 1, 4, 16) LINES;
};
static_assert(sizeof(bitband_int) == sizeof(std::uint32_t));
static_assert(sizeof(bitband_sr) == sizeof(std::uint32_t));
// zero-fill bits don't prevent bit-band access, unlike action bits
struct bitband_fill_reg
    : bitfilled::mmreg<std::uint32_t, access::rw, test_bitband, 0, 0, 0xFFFF'0000>
{
    BF_COPY_SUPERCLASS(bitband_fill_reg)
    BF_MMREGBITS(bool, rw, 9) EN;
    BF_MMREGBITSET(bool, rw, 1, 4, 4) LINES;
};
// action and zero-fill bits only: the bit-band ops fall back to a single store, without a read
struct bitband_fill_sr
    : bitfilled::mmreg<std::uint32_t, access::rw, test_bitband, 0x0000'000F, 0, 0xFFFF'FFF0>
{
    BF_COPY_SUPERCLASS(bitband_fill_sr)
    BF_MMREGBITS_ACT(bool, rw, clear, 1, 1) FLAG1;
};
static_assert(sizeof(bitband_fill_reg) == sizeof(std::uint32_t));
static_assert(sizeof(bitband_fill_sr) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<bitband_sr>);
// bit field group arrays use the bit-band ops of their register for their strided items
template <typename bf_ops>
struct bitband_channel
{
    BF_GROUP(bitband_channel);
    BF_MMREGBITS(bool, rw, 0) EN;
    BF_MMREGBITS(std::uint8_t, rw, 1, 3) MODE;
};
struct bitband_groups : bitfilled::mmreg<std::uint32_t, access::rw, test_bitband>
{
    BF_COPY_SUPERCLASS(bitband_groups)
    BF_MMREGGROUPS(bitband_channel, rw, 4, 8) CH;
};
static_assert(sizeof(bitband_groups) == sizeof(std::uint32_t));
// bit field spans and group arrays spanning registers use the bit-band ops of their registers,
// with the alias of the register that holds the item
struct bitband_span
    : bitfilled::mmreg_array<bitfilled::mmreg<std::uint32_t, access::rw, test_bitband>, 2>
{
    BF_COPY_SUPERCLASS(bitband_span)
    BF_MMREGBITSPAN(bool, rw, 1, 16, 4, 8) LINES;
    BF_MMREGGROUPS(bitband_channel, rw, 6, 4, 3) CH; // EN at bits 0, 4, 8 of each register
    BF_MMREGBITS_AT(bool, rw, 1, 31) LAST;           // a field of register 1 only
};
static_assert(sizeof(bitband_span) == 2 * sizeof(std::uint32_t));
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

// the stored value of a register (as plain memory) after a write: what the write wrote
template <typename TReg, typename TAssign>
std::uint32_t written(std::uint32_t before, TAssign assign)
{
    std::uint32_t storage = before;
    assign(reinterpret_cast<volatile TReg&>(storage));
    return storage;
}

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
    "mmregs write-action masks"_test = []
    {
        // H1: action bits outside the field are written as 0, the other bits are kept
        expect(that % written<one_to_reg>(0x0000'550F, [](auto& reg) { reg.MODE = 0xAA; }) ==
               0x0000'AA00U);
        // H2, H3: writing a flag only acts on that flag
        expect(that % written<one_to_reg>(0x0000'550F, [](auto& reg) { reg.FLAG1 = true; }) ==
               0x0000'5502U);
        expect(that % written<one_to_reg>(0x0000'550F, [](auto& reg) { reg.FLAG1 = false; }) ==
               0x0000'5500U);
        // H4: zeroTo bits are written as 1
        expect(that % written<zero_to_reg>(0x0000'5500, [](auto& reg) { reg.MODE = 0xAA; }) ==
               0x0000'AA0FU);
        // H5: nothing to preserve, the register isn't read
        expect(that % written<flags_only_reg>(0xDEAD'BEEF, [](auto& reg) { reg.MODE = 0xAA; }) ==
               0x0000'AA00U);
        // H6: write-only register, zeroTo bits are written as 1, the others as 0
        expect(that % written<zero_to_w_reg>(0xDEAD'BEEF, [](auto& reg) { reg.MODE = 0xAA; }) ==
               0x0000'AA0FU);
        // H7: bit field set items
        expect(that % written<one_to_reg>(0x0000'550F, [](auto& reg) { reg.ITEM[1] = true; }) ==
               0x0000'5700U);
        // H9: the register is read for the preserved bits, the zero-fill bits keep their value
        // (writing them back changes nothing either), only the action bits are masked
        expect(that % written<zero_fill_reg>(0xDEAD'55FF, [](auto& reg) { reg.MODE = 0xAA; }) ==
               0xDEAD'AAF0U);
        expect(that % written<zero_fill_reg>(0xDEAD'55FF, [](auto& reg) { reg.FLAG1.clear(); }) ==
               0xDEAD'55F2U);
        // H10: action and zero-fill bits only, nothing to preserve, the register isn't read
        expect(that % written<zero_fill_flags_reg>(0xDEAD'BEEF,
                                                   [](auto& reg) { reg.FLAG1.clear(); }) ==
               0x0000'0002U);
        expect(that %
                   written<zero_fill_flags_reg>(0xDEAD'BEEF, [](auto& reg) { reg.REQ.set(2); }) ==
               0x0000'0040U);
        // H8: no masks, unchanged behaviour
        expect(that % written<rw_reg>(0x0000'550F, [](auto& reg) { reg.MODE = 0xAU; }) ==
               0x0000'55AFU);

        // write actions: the trigger value of the action, the other action bits without effect
        expect(that % written<action_reg>(0x00AA'FFFF, [](auto& reg) { reg.PE.clear(); }) ==
               0x00AA'FF01U);
        expect(that % written<action_reg>(0x00AA'FFFF, [](auto& reg) { reg.FLAG.set(2); }) ==
               0x00AA'FF40U);
        expect(that % written<action_reg>(0x00AA'FFFF, [](auto& reg) { reg.FLAG.set(); }) ==
               0x00AA'FFF0U);
        expect(that % written<action_reg>(0x00AA'0000, [](auto& reg) { reg.T.toggle(); }) ==
               0x00AA'F000U);
        expect(that % written<action_reg>(0x00AA'0000, [](auto& reg) { reg.ZC.clear(1); }) ==
               0x00AA'DF00U);
        expect(that % written<action_reg>(0x00AA'0000, [](auto& reg) { reg.ZC.clear(); }) ==
               0x00AA'0F00U);

        // non-volatile registers behave the same
        one_to_reg sr;
        sr = 0x0000'550F;
        sr.MODE = 0xAA;
        expect(that % static_cast<std::uint32_t>(sr) == 0x0000'AA00U);
        zero_to_reg zr;
        zr = 0x0000'5500;
        zr.MODE = 0xAA;
        expect(that % static_cast<std::uint32_t>(zr) == 0x0000'AA0FU);
    };
    "mmregs write-once"_test = []
    {
        std::uint32_t storage[2]{};
        auto& w1 = reinterpret_cast<volatile w1_reg&>(storage[0]);
        auto& rw1 = reinterpret_cast<volatile rw1_reg&>(storage[1]);

        // H9: fields set on a copy keep each other, then the copy is stored whole
        w1_reg w1_copy{};
        w1_copy.MODE = 5U;
        w1_copy.LOCK = true;
        w1 = w1_copy;
        expect(that % storage[0] == 0x0000'0015U);
        w1_copy.EN[1] = true;
        w1 = w1_copy;
        expect(that % storage[0] == 0x0000'0055U);

        // H10: a readable register is loaded once, modified, and stored whole
        storage[0] = 0x0000'0015U;
        rw1_reg rw1_copy;
        rw1_copy = reinterpret_cast<volatile rw1_reg&>(storage[0]);
        rw1 = rw1_copy;
        expect(that % storage[1] == 0x0000'0015U);
        expect(that % bitfilled_test::value_of(rw1.MODE) == 5U);
        rw1_copy.EN[0] = true;
        rw1_copy.MODE = 3U;
        rw1 = rw1_copy;
        expect(that % storage[1] == 0x0000'0033U);

        // a write-once field of an ordinary register
        std::uint32_t ordinary = 0x0000'0002U;
        auto& reg = reinterpret_cast<volatile once_field_reg&>(ordinary);
        once_field_reg copy{reg};
        copy.KEY = true;
#if BITFILLED_ASSIGN_RETURNS_REF
        [[maybe_unused]] auto& stored = (reg = copy);
#else
        reg = copy;
#endif
        expect(that % ordinary == 0x0000'0003U);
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
        bitband_sr copy;
        copy = 0x0000'550F;
        copy.EN = true;
        expect(that % static_cast<std::uint32_t>(copy) == 0x0000'5700U);
        expect(that % bitfilled_test::value_of(copy.EN) == true);

        // single-bit writes of a register with action bits outside of the bit don't use the
        // alias, as the bus read-modify-write would trigger them (bitband ops fall back)
        expect(that % written<bitband_sr>(0x0000'550F, [](auto& reg) { reg.FLAG1 = true; }) ==
               0x0000'5502U);
        expect(that % written<bitband_sr>(0x0000'550F, [](auto& reg) { reg.EN = true; }) ==
               0x0000'5700U);
        expect(that % written<bitband_sr>(0x0000'550F, [](auto& reg) { reg.LINES[1] = true; }) ==
               0x0002'5500U);
        // ... and with zero-fill bits only, they don't read the register
        expect(that % written<bitband_fill_sr>(0xDEAD'BEEF, [](auto& reg) { reg.FLAG1.clear(); }) ==
               0x0000'0002U);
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

        // registers with action bits outside of the written bit don't use the alias
        std::uint32_t sr_storage = 0x0000'550F;
        auto& sr = reinterpret_cast<volatile bitband_sr&>(sr_storage);
        sr.EN = true;
        sr.LINES[1] = true;
        expect(that % alias_region::word(&sr, 9) == 0U);
        expect(that % alias_region::word(&sr, 17) == 0U);
        expect(that % sr_storage == 0x0002'5700U);

        // zero-fill bits don't prevent alias access
        std::uint32_t fill_storage = 0;
        auto& fill = reinterpret_cast<volatile bitband_fill_reg&>(fill_storage);
        fill.EN = true;
        fill.LINES[3] = true;
        expect(that % alias_region::word(&fill, 9) == 1U);
        expect(that % alias_region::word(&fill, 7) == 1U);
        expect(that % fill_storage == 0U);

        // single-bit fields of group array elements use the alias of the indexed element's bit
        std::uint32_t groups_storage = 0;
        auto& groups = reinterpret_cast<volatile bitband_groups&>(groups_storage);
        volatile std::size_t index = 2;
        groups.CH[index].EN = true;
        expect(that % alias_region::word(&groups, 16) == 1U);
        expect(that % groups_storage == 0U);
        alias_region::word(&groups, 24) = 1;
        expect(that % bitfilled_test::value_of(groups.CH[3].EN) == true);
        // multi-bit fields use the owner
        index = 1;
        groups.CH[index].MODE = 0x5U;
        expect(that % groups_storage == 0x0000'0A00U);
        expect(that % bitfilled_test::value_of(groups.CH[index].MODE) == 0x5U);

        // single-bit span items and group fields use the alias of their register's bit
        std::uint32_t span_storage[2]{};
        auto& span = reinterpret_cast<volatile bitband_span&>(span_storage);
        index = 10;
        span.LINES[index] = true;
        expect(that % alias_region::word(&span[1], 6) == 1U);
        expect(that % alias_region::word(&span[0], 6) == 0U);
        alias_region::word(&span[0], 11) = 1;
        expect(that % bitfilled_test::value_of(span.LINES[7]) == true);
        index = 4;
        span.CH[index].EN = true;
        expect(that % alias_region::word(&span[1], 4) == 1U);
        span.CH[index].MODE = 0x3U;
        expect(std::to_array(span_storage) == std::array<std::uint32_t, 2>{0, 0x0000'0060U});
        // a field of one register uses the alias of its register's bit
        span.LAST = true;
        expect(that % alias_region::word(&span[1], 31) == 1U);
        expect(that % alias_region::word(&span[0], 31) == 0U);
    };
#endif
};
