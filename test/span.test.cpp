// register arrays (BF_MMREGARRAY, BF_REGARRAY), bit field spans (BF_MMREGBITSPAN) and group arrays
// spanning registers (BF_MMREGGROUPS in a register array)
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include "bitfilled.hpp"
#include "field_traits.hpp"
#include <boost/ut.hpp>
#include <type_traits>

using namespace bitfilled;
using namespace boost::ut;
using bitfilled_test::value_of;

namespace
{
// STM32 GPIO AFRL / AFRH: 16 alternate function selections of 4 bits, 8 per register
enum class af_e : std::uint8_t
{
    AF0,
    AF1,
    AF3 = 3,
    AF5 = 5,
    AF7 = 7,
    AF15 = 15,
};
struct afr : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_OWNER(afr)
    BF_MMREGBITSPAN(af_e, rw, 4, 16, 0, 8) AFSEL;
};
static_assert(sizeof(afr) == 2 * sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<afr>);
static_assert(StatelessField<decltype(afr::AFSEL)>);
static_assert(FieldSet<decltype(afr::AFSEL)>);
static_assert(decltype(afr::AFSEL)::size() == 16);
static_assert(decltype(afr::AFSEL)::reg_items() == 8);
static_assert(afr::size() == 2);
// the span is accessed like a bit field set
static_assert(WritableItems<BF_TEST_MEMBER_T(afr, AFSEL)>);
static_assert(WritableItems<BF_TEST_MEMBER_T(volatile afr, AFSEL)>);
static_assert(ReadableItems<BF_TEST_MEMBER_T(const volatile afr, AFSEL)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(const afr, AFSEL)>);
// it can't be detached from its owner, nor converted from or to a single integer
static_assert(not BF_TEST_VALID(afr, std::remove_cvref_t<decltype(self.AFSEL)>(self.AFSEL)));
static_assert(not BF_TEST_VALID(afr, self.AFSEL = 0U));
static_assert(not BF_TEST_VALID(afr, static_cast<std::uint32_t>(self.AFSEL)));
// the registers are accessed by index
static_assert(std::is_same_v<decltype(std::declval<volatile afr&>()[0]),
                             volatile mmreg<std::uint32_t, access::rw, base>&>);

// SYSCFG EXTICR1..4: 4 lines of 4 bits per register, the upper halves are reserved
struct exticr : BF_MMREGARRAY(std::uint32_t, rw, 4)
{
    BF_COPY_SUPERCLASS(exticr)
    BF_MMREGBITSPAN(std::uint8_t, rw, 4, 16, 0, 4) EXTI;
};
static_assert(sizeof(exticr) == 4 * sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<exticr>);

// STM32F4 ADC SQR1..3: 16 sequence entries of 5 bits, 6 per register, the first ones in SQR3
// (the last register), the last block holds 4 entries; L (the sequence length) is in SQR1 only
struct sqr : BF_MMREGARRAY(std::uint32_t, rw, 3)
{
    BF_COPY_SUPERCLASS(sqr)
    BF_MMREGBITSPAN_REVERSE(std::uint8_t, rw, 5, 16, 0, 6) SQ;
    BF_MMREGBITS_AT(std::uint8_t, rw, 0, 20, 23) L;
};
static_assert(sizeof(sqr) == 3 * sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<sqr>);
static_assert(StatelessField<decltype(sqr::L)>);
static_assert(WritableField<BF_TEST_MEMBER_T(volatile sqr, L)>);
static_assert(ReadableField<BF_TEST_MEMBER_T(const volatile sqr, L)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(const sqr, L)>);
static_assert(not BF_TEST_VALID(sqr, std::remove_cvref_t<decltype(self.L)>(self.L)));
// the field's location is that of its register
static_assert(decltype(sqr::L)::ops_type::reg_index() == 0);
static_assert(decltype(sqr::L)::ops_type::storage_bits() == 32);
// the macros select the order, which is a span_order, not a flag
static_assert(std::is_same_v<decltype(sqr::SQ)::props_type,
                             regbitfieldspan_props<5, 16, 0, 6, 5, span_order::reverse>>);
static_assert(std::is_same_v<decltype(afr::AFSEL)::props_type,
                             regbitfieldspan_props<4, 16, 0, 8, 4, span_order::forward>>);
template <auto ORDER>
concept span_in_order = requires {
    typename regbitfieldspan<std::uint8_t, sqr::bf_ops, access::rw, ORDER, 5, 16, 0, 6>;
};
static_assert(span_in_order<span_order::forward>);
static_assert(span_in_order<span_order::reverse>);
static_assert(not span_in_order<true>);

// STM32G4 ADC SMPR1 / SMPR2: 19 sample times of 3 bits, 10 per register
struct smpr : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_COPY_SUPERCLASS(smpr)
    BF_MMREGBITSPAN(std::uint8_t, rw, 3, 19, 0, 10) SMP;
};

// RP2040 ROSC FREQA / FREQB: 8 drive strengths of 3 bits, 4 bits apart, and a field that every
// register has, on the register type
struct freq_reg : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(freq_reg)
    BF_MMREGBITS(std::uint16_t, rw, 16, 31) PASSWD;
};
struct freq : BF_REGARRAY(freq_reg, 2)
{
    BF_COPY_SUPERCLASS(freq)
    BF_MMREGBITSPAN(std::uint8_t, rw, 3, 8, 0, 4, 4) DS;
};
static_assert(sizeof(freq) == 2 * sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<freq>);
// the fields of the register type are fields of every register
static_assert(WritableField<BF_TEST_MEMBER_T(volatile freq, operator[](1).PASSWD)>);

// write-1-to-clear flags in two registers (e.g. Renesas DPSIFR0 / DPSIFR1), with enable bits
struct flags : BF_MMREGARRAY_MODWRITE(std::uint32_t, rw, 2, 0x0000'00FF, 0)
{
    BF_COPY_SUPERCLASS(flags)
    BF_MMREGBITSPAN_ACT(bool, rw, clear, 1, 16, 0, 8) IF;
    BF_MMREGBITSPAN(bool, rw, 1, 16, 8, 8) EN;
};
static_assert(ActionItems<BF_TEST_MEMBER_T(volatile flags, IF), write_action::clear>);
static_assert(ActionField<BF_TEST_MEMBER_T(volatile flags, IF), write_action::clear>);
static_assert(not ActionItems<BF_TEST_MEMBER_T(volatile flags, EN), write_action::clear>);

// XMC4500 LEDTS LINE0 / LINE1: 7 line patterns of 8 bits, 4 per register, and LINE_A in the
// bits of LINE1 where LINE0 holds LINE_3
struct line : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_OWNER(line)
    BF_MMREGBITSPAN(std::uint8_t, rw, 8, 7, 0, 4) LINE;
    BF_MMREGBITS_AT(std::uint8_t, rw, 1, 24, 31) LINE_A;
    BF_MMREGBITSET_AT(bool, rw, 1, 1, 4, 24) LINE_A_BITS; // the low bits of LINE_A, as a set
};
static_assert(sizeof(line) == 2 * sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<line>);
static_assert(WritableItems<BF_TEST_MEMBER_T(volatile line, LINE_A_BITS)>);

// fields of one register with write actions, and of read-only arrays
struct flags_at : BF_MMREGARRAY_MODWRITE(std::uint32_t, rw, 2, 0x8000'0000, 0)
{
    BF_COPY_SUPERCLASS(flags_at)
    BF_MMREGBITSPAN(std::uint8_t, rw, 4, 4, 0, 2) N;
    BF_MMREGBITS_AT_ACT(bool, rw, clear, 1, 31, 31) OVR;
    BF_MMREGBITSET_AT_ACT(bool, rw, clear, 0, 1, 1, 31) OVR0;
};
static_assert(ActionField<BF_TEST_MEMBER_T(volatile flags_at, OVR), write_action::clear>);
static_assert(ActionItems<BF_TEST_MEMBER_T(volatile flags_at, OVR0), write_action::clear>);
// the register index must be within the array, the bits within the register
template <std::size_t REG_INDEX, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept field_at = requires {
    typename regbitfield<std::uint8_t, reg_at_ops<line::bf_ops, REG_INDEX>, access::rw, FIRST_BIT,
                         LAST_BIT>;
};
static_assert(field_at<1, 24, 31>);
static_assert(not field_at<2, 24, 31>);
static_assert(not field_at<1, 28, 35>);
static_assert(not field_at<1, 20, 31>); // wider than the value type

// read-only and write-once arrays
struct status : BF_MMREGARRAY(std::uint32_t, r, 2)
{
    BF_OWNER(status)
    BF_MMREGBITSPAN(bool, r, 1, 63, 0, 32) PENDING;
    BF_MMREGBITS_AT(bool, rw, 1, 31) OVERFLOW; // limited by the array's access
};
static_assert(ReadableField<BF_TEST_MEMBER_T(volatile status, OVERFLOW)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(status, OVERFLOW)>);
static_assert(ReadableItems<BF_TEST_MEMBER_T(volatile status, PENDING)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(status, PENDING)>);
struct once : BF_MMREGARRAY(std::uint32_t, rw1, 2)
{
    BF_COPY_SUPERCLASS(once)
    BF_MMREGBITSPAN(std::uint8_t, rw, 8, 8, 0, 4) CFG;
};
static_assert(WritableItems<BF_TEST_MEMBER_T(once, CFG)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(volatile once, CFG)>);
static_assert(ReadableItems<BF_TEST_MEMBER_T(volatile once, CFG)>);

// the items must fill every register of the array, and the items of a register must fit it
template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t REG_ITEMS,
          std::size_t STRIDE = ITEM_SIZE>
concept span_fits = requires {
    typename regbitfieldspan<std::uint8_t, afr::bf_ops, access::rw, span_order::forward, ITEM_SIZE,
                             ITEM_COUNT, 0, REG_ITEMS, STRIDE>;
};
static_assert(span_fits<4, 16, 8>);
static_assert(span_fits<4, 9, 8>);      // a single item in the last register
static_assert(span_fits<4, 2, 1>);      // a single item in each register
static_assert(span_fits<3, 8, 4, 8>);   // stride
static_assert(not span_fits<4, 8, 8>);  // the last register is unused
static_assert(not span_fits<4, 17, 8>); // more items than registers
static_assert(not span_fits<4, 18, 9>); // 9 items don't fit a register
static_assert(not span_fits<3, 8, 4, 10>);
static_assert(not span_fits<4, 0, 8>);
static_assert(not span_fits<4, 16, 0>);
static_assert(not span_fits<0, 16, 8>);
static_assert(not span_fits<9, 2, 1>); // wider than the value type
// the operations of a register array are those of its registers
static_assert(SpanOps<afr::bf_ops>);
static_assert(not SpanOps<mmreg<std::uint32_t>::bf_ops>);
static_assert(afr::bf_ops::storage_bits() == 32);
static_assert(flags::bf_ops::one_to_mask() == 0xFFU);

// STM32F1 GPIO CRL / CRH: a group of MODE and CNF per pin, 8 pins per register
template <typename bf_ops>
struct pin_config
{
    BF_GROUP(pin_config);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) MODE;
    BF_MMREGBITS(std::uint8_t, rw, 2, 3) CNF;
    BF_MMREGBITSET(bool, rw, 1, 2, 2) CNF_BITS; // the CNF bits, as a set in the group
};
struct cr : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_COPY_SUPERCLASS(cr)
    BF_MMREGGROUPS(pin_config, rw, 16, 4, 8) PIN;
};
static_assert(sizeof(cr) == 2 * sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<cr>);
static_assert(decltype(cr::PIN)::size() == 16);
static_assert(WritableField<BF_TEST_MEMBER_T(volatile cr, PIN[0].MODE)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(const cr, PIN[0].MODE)>);

// group arrays spanning registers, with write-1-to-clear flags in every element
template <typename bf_ops>
struct channel_status
{
    BF_GROUP(channel_status);
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) DONE;
    BF_MMREGBITS(bool, rw, 1) EN;
};
struct channels : BF_MMREGARRAY_MODWRITE(std::uint32_t, rw, 2, 0x0101'0101, 0)
{
    BF_COPY_SUPERCLASS(channels)
    BF_MMREGGROUPS(channel_status, rw, 7, 8, 4) CH;
};
static_assert(ActionField<BF_TEST_MEMBER_T(volatile channels, CH[0].DONE), write_action::clear>);

// a group array in a register array must fill its registers
template <std::size_t COUNT, std::size_t STRIDE, std::size_t REG_ELEMS>
concept groups_fit = requires {
    typename regbitfieldgroups<pin_config, cr::bf_ops, access::rw, COUNT, STRIDE, REG_ELEMS>;
};
static_assert(groups_fit<16, 4, 8>);
static_assert(groups_fit<9, 4, 8>);
static_assert(not groups_fit<16, 4, 16>); // a single register
static_assert(not groups_fit<8, 4, 8>);   // the last register is unused
static_assert(not groups_fit<18, 4, 9>);  // 9 groups don't fit a register
static_assert(not groups_fit<16, 4, 0>);
// outside of a register array, all elements are in one storage
template <typename TOps, std::size_t REG_ELEMS>
concept groups_in =
    requires { typename regbitfieldgroups<pin_config, TOps, access::rw, 8, 4, REG_ELEMS>; };
static_assert(groups_in<mmreg<std::uint32_t>::bf_ops, 8>);
static_assert(not groups_in<mmreg<std::uint32_t>::bf_ops, 4>);

/// @return the value as a run-time value, which the compiler can't fold
std::size_t runtime(std::size_t value)
{
    volatile std::size_t copy = value;
    return copy;
}

template <std::size_t N>
using regs = std::array<std::uint32_t, N>;

/// @return the register values of an array object
template <typename TArray>
regs<TArray::size()> values_of(const TArray& array)
{
    regs<TArray::size()> values{};
    for (std::size_t i = 0; i < TArray::size(); ++i)
    {
        values.at(i) = static_cast<std::uint32_t>(array[i]);
    }
    return values;
}

/// @return the stored register values after a write through a volatile reference to them (as
///         plain memory): what the write wrote
template <typename TArray, typename TAssign>
regs<TArray::size()> written(regs<TArray::size()> before, TAssign assign)
{
    static_assert(sizeof(TArray) == sizeof(before));
    // a plain array of integers, which the registers may alias (std::array may not be)
    std::uint32_t storage[TArray::size()];
    std::copy(before.begin(), before.end(), storage);
    assign(reinterpret_cast<volatile TArray&>(storage));
    return std::to_array(storage);
}
/// @return the register values of an array object (a RAM copy) after a write
template <typename TArray, typename TAssign>
regs<TArray::size()> written_copy(regs<TArray::size()> before, TAssign assign)
{
    TArray array{};
    for (std::size_t i = 0; i < TArray::size(); ++i)
    {
        array[i] = before.at(i);
    }
    assign(array);
    return values_of(array);
}
/// @brief  Checks that a write through the array stores the expected values, on the registers
///         and on a RAM copy.
template <typename TArray, typename TAssign>
void expect_written(
    regs<TArray::size()> before, TAssign assign, regs<TArray::size()> expected,
    const reflection::source_location& location = reflection::source_location::current())
{
    expect(written<TArray>(before, assign) == expected, location);
    expect(written_copy<TArray>(before, assign) == expected, location);
}
} // namespace

const suite<"span"> span = []
{
    "span item writes"_test = []
    {
        // each item is in the register of its block, at the position of its index in the block
        expect_written<exticr>({}, [](auto& r) { r.EXTI[runtime(5)] = 2U; }, {0, 0x20U, 0, 0});
        expect_written<exticr>({}, [](auto& r) { r.EXTI[15] = 8U; }, {0, 0, 0, 0x8000U});
        expect_written<exticr>({}, [](auto& r) { r.EXTI[runtime(0)] = 0xFU; }, {0xFU, 0, 0, 0});
        // the other bits of the register are kept, the other registers aren't accessed
        expect_written<exticr>({0xFFFF'FFFFU, 0xAAAA'AAAAU, 0x5555'5555U, 0x1234'5678U},
                               [](auto& r) { r.EXTI[runtime(9)] = 0U; },
                               {0xFFFF'FFFFU, 0xAAAA'AAAAU, 0x5555'5505U, 0x1234'5678U});

        // the alternate functions of pins 0 to 7 are in AFRL, of pins 8 to 15 in AFRH
        afr a{};
        a.AFSEL[0] = af_e::AF1;
        a.AFSEL[runtime(7)] = af_e::AF15;
        a.AFSEL[8] = af_e::AF7;
        a.AFSEL[runtime(15)] = af_e::AF3;
        expect(values_of(a) == regs<2>{0xF000'0001U, 0x3000'0007U});
    };

    "span item reads"_test = []
    {
        exticr e{};
        e[2] = 0x0000'4321U;
        expect(that % value_of(e.EXTI[runtime(8)]) == 1U);
        expect(that % value_of(e.EXTI[11]) == 4U);
        expect(that % value_of(e.EXTI[runtime(7)]) == 0U);
        const volatile exticr& cv = e;
        expect(that % value_of(cv.EXTI[runtime(10)]) == 3U);

        // enums
        afr a{};
        a[1] = 0x0000'0050U;
        expect(a.AFSEL[runtime(9)] == af_e::AF5);
        expect(a.AFSEL[runtime(1)] == af_e::AF0);
    };

    "reversed spans"_test = []
    {
        // SQ1 (index 0) is in SQR3, SQ16 (index 15) in SQR1
        expect_written<sqr>({}, [](auto& r) { r.SQ[runtime(0)] = 0x1FU; }, {0, 0, 0x1FU});
        expect_written<sqr>({}, [](auto& r) { r.SQ[5] = 1U; }, {0, 0, 1U << 25});
        expect_written<sqr>({}, [](auto& r) { r.SQ[runtime(6)] = 1U; }, {0, 1U, 0});
        expect_written<sqr>({}, [](auto& r) { r.SQ[15] = 3U; }, {3U << 15, 0, 0});
        sqr s{};
        s[0] = 7U << 10;
        expect(that % value_of(s.SQ[runtime(14)]) == 7U);
    };

    "fields of one register"_test = []
    {
        // the field is in its register, with the register's bit numbers
        expect_written<sqr>({}, [](auto& r) { r.L = 0xFU; }, {0x00F0'0000U, 0, 0});
        expect_written<line>({}, [](auto& r) { r.LINE_A = 0xAAU; }, {0, 0xAA00'0000U});
        expect_written<line>({}, [](auto& r) { r.LINE_A_BITS[runtime(2)] = true; },
                             {0, 0x0400'0000U});
        // beside the span's items, which are in the same bits of the other register
        line l{};
        l.LINE[6] = 0x66U;
        l.LINE[3] = 0x33U;
        l.LINE_A = 0xAAU;
        expect(values_of(l) == regs<2>{0x3300'0000U, 0xAA66'0000U});
        expect(that % value_of(l.LINE_A) == 0xAAU);
        expect(that % value_of(l.LINE[3]) == 0x33U);
        sqr s{};
        s[0] = 0x00A0'0000U;
        expect(that % value_of(s.L) == 0xAU);

        // write actions use the masks of the register
        const regs<2> pending{0x8000'0001U, 0x8000'0020U};
        expect_written<flags_at>(pending, [](auto& r) { r.OVR.clear(); },
                                 {0x8000'0001U, 0x8000'0020U});
        expect_written<flags_at>(pending, [](auto& r) { r.N[3] = 5U; },
                                 {0x8000'0001U, 0x0000'0050U});
        expect_written<flags_at>(pending, [](auto& r) { r.OVR0.clear(0); },
                                 {0x8000'0001U, 0x8000'0020U});

        // read-only
        std::uint32_t storage[]{0, 0x8000'0000U};
        const auto& st = reinterpret_cast<const volatile status&>(storage);
        expect(that % value_of(st.OVERFLOW) == true);
    };

    "spans with a shorter last register"_test = []
    {
        expect_written<smpr>({}, [](auto& r) { r.SMP[runtime(9)] = 7U; }, {7U << 27, 0});
        expect_written<smpr>({}, [](auto& r) { r.SMP[18] = 5U; }, {0, 5U << 24});
    };

    "spans with a stride"_test = []
    {
        // the gaps between the items, and the fields of the registers, are kept
        expect_written<freq>({0x9696'8888U, 0x9696'8888U}, [](auto& r) { r.DS[runtime(6)] = 7U; },
                             {0x9696'8888U, 0x9696'8F88U});
        freq f{};
        f[1].PASSWD = 0x9696U;
        f.DS[5] = 3U;
        expect(values_of(f) == regs<2>{0, 0x9696'0030U});
        expect(that % value_of(f.DS[runtime(5)]) == 3U);
    };

    "spans of write-1-to-clear flags"_test = []
    {
        const regs<2> pending{0x0000'0081U, 0x0000'0018U};
        // flags pending in both registers: a write writes the other flags of its register as 0
        expect_written<flags>(pending, [](auto& r) { r.EN[runtime(12)] = true; },
                              {0x0000'0081U, 0x0000'1000U});
        expect_written<flags>(pending, [](auto& r) { r.IF.clear(runtime(11)); },
                              {0x0000'0081U, 0x0000'0008U});
        expect_written<flags>(pending, [](auto& r) { r.IF.clear(0); },
                              {0x0000'0001U, 0x0000'0018U});
        // all items, one write per register
        expect_written<flags>({0x0000'5581U, 0x0000'AA18U}, [](auto& r) { r.IF.clear(); },
                              {0x0000'55FFU, 0x0000'AAFFU});
    };

    "span copies"_test = []
    {
        // adjacent items are copied register by register, keeping the other bits
        exticr from{};
        for (std::size_t i = 0; i < from.EXTI.size(); ++i)
        {
            from.EXTI[i] = static_cast<std::uint8_t>(i);
        }
        expect_written<exticr>({0xFFFF'0000U, 0xFFFF'0000U, 0xFFFF'0000U, 0xFFFF'0000U},
                               [&](auto& r) { r.EXTI = from.EXTI; },
                               {0xFFFF'3210U, 0xFFFF'7654U, 0xFFFF'BA98U, 0xFFFF'FEDCU});
        // items with gaps are copied item by item
        freq ds{};
        ds.DS[1] = 7U;
        ds.DS[7] = 5U;
        expect_written<freq>({0x9696'8888U, 0x9696'8888U}, [&](auto& r) { r.DS = ds.DS; },
                             {0x9696'88F8U, 0x9696'D888U});
    };

    "register arrays"_test = []
    {
        // registers are accessed by index
        expect_written<afr>({}, [](auto& r) { r[runtime(1)] = 0x1234'5678U; }, {0, 0x1234'5678U});
        // copies, and snapshots of volatile registers
        std::uint32_t storage[]{1U, 2U, 3U, 4U};
        auto& reg = reinterpret_cast<volatile exticr&>(storage);
        exticr copy{};
        copy = reg;
        expect(values_of(copy) == regs<4>{1U, 2U, 3U, 4U});
        copy.EXTI[0] = 0xAU;
        const exticr copied = copy;
        expect(values_of(copied) == regs<4>{0xAU, 2U, 3U, 4U});
        reg = copy;
        expect(std::to_array(storage) == regs<4>{0xAU, 2U, 3U, 4U});
    };

    "write-once register arrays"_test = []
    {
        // fields are written on a copy, then stored register by register
        once copy{};
        copy.CFG[runtime(1)] = 0x11U;
        copy.CFG[6] = 0x66U;
        std::uint32_t storage[2]{};
        auto& reg = reinterpret_cast<volatile once&>(storage);
        reg = copy;
        expect(std::to_array(storage) == regs<2>{0x0000'1100U, 0x0066'0000U});
        expect(that % value_of(reg.CFG[runtime(6)]) == 0x66U);
    };

    "group arrays spanning registers"_test = []
    {
        expect_written<cr>({}, [](auto& r) { r.PIN[runtime(9)].MODE = 3U; }, {0, 0x30U});
        expect_written<cr>({}, [](auto& r) { r.PIN[2].CNF = 1U; }, {0x400U, 0});
        expect_written<cr>({0x4444'4444U, 0x4444'4444U},
                           [](auto& r) { r.PIN[runtime(15)].CNF_BITS[1] = true; },
                           {0x4444'4444U, 0xC444'4444U});
        cr c{};
        c[1] = 0x0000'00B0U;
        expect(that % value_of(c.PIN[runtime(9)].MODE) == 3U);
        expect(that % value_of(c.PIN[runtime(9)].CNF) == 2U);
        expect(that % static_cast<bool>(c.PIN[runtime(9)].CNF_BITS[1]) == true);
        expect(that % value_of(c.PIN[runtime(1)].MODE) == 0U);

        // write actions use the masks of the register, also in the last, partial register
        const regs<2> pending{0x0101'0101U, 0x0001'0101U};
        expect_written<channels>(pending, [](auto& r) { r.CH[runtime(5)].DONE.clear(); },
                                 {0x0101'0101U, 0x0000'0100U});
        expect_written<channels>(pending, [](auto& r) { r.CH[6].EN = true; },
                                 {0x0101'0101U, 0x0002'0000U});
    };

    "constructing register arrays"_test = []
    {
        constexpr auto b = builder<afr>;
        constexpr afr a = b.construct(b.AFSEL(9, af_e::AF7), b.AFSEL(1, af_e::AF3));
        static_assert(b.compose(b.AFSEL(9, af_e::AF7)) == regs<2>{0, 0x70U});
        expect(values_of(a) == regs<2>{0x30U, 0x70U});

        constexpr auto s = builder<sqr>;
        constexpr sqr q = s.construct(s.SQ(0, 1U), s.SQ(15, 2U));
        expect(values_of(q) == regs<3>{2U << 15, 0, 1U});

        // the fields of one register compose into their register
        constexpr auto ls = builder<line>;
        static_assert(ls.compose(ls.LINE(6, 0x66U), ls.LINE_A(0xAAU), ls.LINE(3, 0x33U)) ==
                      regs<2>{0x3300'0000U, 0xAA66'0000U});
        static_assert(ls.compose(ls.LINE_A_BITS(1, true)) == regs<2>{0, 0x0200'0000U});
        // the same bits of different registers don't overlap
        constexpr auto f = builder<flags_at>;
        static_assert(ComposableFrom<flags_at, decltype(f.OVR(true)), decltype(f.OVR0(1U))>);
        static_assert(f.compose(f.OVR(false), f.OVR0(0U)) == regs<2>{0, 0});
        static_assert(
            not ComposableFrom<line, decltype(ls.LINE_A(0U)), decltype(ls.LINE_A_BITS(1U))>);
        constexpr sqr sl = s.construct(s.SQ(0, 1U), s.L(15U));
        expect(values_of(sl) == regs<3>{0x00F0'0000U, 0, 1U});

        // write-action bits start with their no-effect value in every register
        struct zero_to : BF_MMREGARRAY_MODWRITE(std::uint32_t, rw, 2, 0, 0x8000'0000)
        {
            BF_OWNER(zero_to)
            BF_MMREGBITSPAN(std::uint8_t, rw, 4, 4, 0, 2) N;
        };
        constexpr auto z = builder<zero_to>;
        static_assert(z.compose(z.N(3, 0xAU)) == regs<2>{0x8000'0000U, 0x8000'00A0U});
    };
};
