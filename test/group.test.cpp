// bit field groups: views (BF_VIEW, BF_MMREGVIEW) and group arrays (BF_GROUPS, BF_MMREGGROUPS)
#include <bit>
#include "bitfilled.hpp"
#include "field_traits.hpp"
#include <boost/ut.hpp>
#include <type_traits>

using namespace bitfilled;
using namespace boost::ut;
using bitfilled_test::value_of;

namespace
{
// views of one register (STM32 TIMx_CCMR1), CC1S has the same range in both
template <typename bf_ops>
struct ccmr1_output
{
    BF_GROUP(ccmr1_output);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) CC1S;
    BF_MMREGBITS(std::uint8_t, rw, 4, 6) OC1M;
};
template <typename bf_ops>
struct ccmr1_input
{
    BF_GROUP(ccmr1_input);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) CC1S;
    BF_MMREGBITS(std::uint8_t, rw, 4, 7) IC1F;
};
struct ccmr1 : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(ccmr1)
    BF_MMREGVIEW(ccmr1_output, rw) Output;
    BF_MMREGVIEW(ccmr1_input, rw) Input;
};
static_assert(sizeof(ccmr1) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<ccmr1>);
static_assert(StatelessField<decltype(ccmr1::Output)>);
static_assert(StatelessField<decltype(ccmr1::Input.IC1F)>);
// a view can't be detached from its register
static_assert(not BF_TEST_VALID(ccmr1, std::remove_cvref_t<decltype(self.Output)>(self.Output)));
// the views' fields of equal ranges are of different types
static_assert(not std::is_same_v<decltype(ccmr1::Output.CC1S), decltype(ccmr1::Input.CC1S)>);

// views with their own access rights (read and write views of one register)
template <typename bf_ops>
struct prescale_rd
{
    BF_GROUP(prescale_rd);
    BF_MMREGBITS(std::uint16_t, rw, 0, 15) VALUE;
};
template <typename bf_ops>
struct prescale_wr
{
    BF_GROUP(prescale_wr);
    BF_MMREGBITS(std::uint16_t, rw, 0, 15) VALUE;
};
struct prescale : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(prescale)
    BF_MMREGVIEW(prescale_rd, r) RD;
    BF_MMREGVIEW(prescale_wr, w) WR;
};
static_assert(sizeof(prescale) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<prescale>);
static_assert(decltype(prescale::RD.VALUE)::access() == access::r);
static_assert(decltype(prescale::WR.VALUE)::access() == access::w);
static_assert(ReadableField<BF_TEST_MEMBER_T(prescale, RD.VALUE)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(prescale, RD.VALUE)>);
static_assert(WritableField<BF_TEST_MEMBER_T(prescale, WR.VALUE)>);
static_assert(not ReadableField<BF_TEST_MEMBER_T(prescale, WR.VALUE)>);
// the view's fields can't be copied by value, but the owner can be copied
static_assert(not BF_TEST_VALID(prescale, self.RD.VALUE = self.RD.VALUE));
static_assert(std::is_copy_assignable_v<prescale>);

// a group array (bxCAN CAN_TSR): the per-mailbox bits repeat at a stride of 8 bits
template <typename bf_ops>
struct tx_mailbox_status
{
    BF_GROUP(tx_mailbox_status);
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) RQCP; // oneToClear
    BF_MMREGBITS(bool, r, 1) TXOK;
    BF_MMREGBITS(bool, r, 2) ALST;
    BF_MMREGBITS(bool, r, 3) TERR;
    BF_MMREGBITSET(bool, rw, 1, 2, 4) EN; // a set in the group (not in the real register)
    BF_MMREGBITS(bool, rw, 7) ABRQ;
};
struct tsr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0001'0101, 0)
{
    BF_COPY_SUPERCLASS(tsr)
    BF_MMREGGROUPS(tx_mailbox_status, rw, 3, 8) MB;
    BF_MMREGBITSET(bool, r, 1, 3, 26) TME;
};
static_assert(sizeof(tsr) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<tsr>);
static_assert(StatelessField<decltype(tsr::MB)>);
static_assert(decltype(tsr::MB)::size() == 3);

using tsr_groups = decltype(tsr::MB);
using tsr_element = decltype(std::declval<tsr&>().MB[0]);
template <typename TStorage>
using tsr_group_ops = group_ops<tsr::bf_ops, tx_mailbox_status, access::rw, 3, 8, TStorage>;

// the proxy can't be copied or moved, nor can elements be assigned to each other
static_assert(not std::is_copy_constructible_v<tsr_element>);
static_assert(not std::is_move_constructible_v<tsr_element>);
static_assert(not BF_TEST_VALID(tsr, self.MB[0] = self.MB[1]));
// fields of a temporary element are xvalues: assign their value, or name the element
static_assert(not BF_TEST_VALID(tsr, self.MB[0].ABRQ = self.MB[1].ABRQ));
static_assert(BF_TEST_VALID(tsr, self.MB[0].ABRQ = static_cast<bool>(self.MB[1].ABRQ)));
// element fields follow their access rights
static_assert(not WritableField<BF_TEST_MEMBER_T(tsr, MB[0].TXOK)>);
static_assert(WritableField<BF_TEST_MEMBER_T(tsr, MB[0].ABRQ)>);
static_assert(ActionField<BF_TEST_MEMBER_T(tsr, MB[0].RQCP), write_action::clear>);
static_assert(WritableField<BF_TEST_MEMBER_T(volatile tsr, MB[0].ABRQ)>);
// const registers can be read, not written
static_assert(ReadableField<BF_TEST_MEMBER_T(const tsr, MB[0].TXOK)>);
static_assert(ReadableItems<BF_TEST_MEMBER_T(const volatile tsr, MB[0].EN)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(const tsr, MB[0].ABRQ)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(const tsr, MB[0].EN)>);
static_assert(
    not ActionField<BF_TEST_MEMBER_T(const volatile tsr, MB[0].RQCP), write_action::clear>);

// the element operations are bit field operations, also when they grant no access
// (fields of a const element of write-only groups), so they mustn't require the accessors
static_assert(FieldOps<tsr_group_ops<tsr_groups>>);
static_assert(FieldOps<tsr_group_ops<const volatile tsr_groups>>);
static_assert(
    FieldOps<group_ops<tsr::bf_ops, tx_mailbox_status, access::w, 3, 8, const tsr_groups>>);
static_assert(
    group_ops<tsr::bf_ops, tx_mailbox_status, access::w, 3, 8, const tsr_groups>::access() ==
    access::none);

// the fields of element 0 leave room for the other elements
static_assert(tsr_group_ops<tsr_groups>::storage_bits() == 16);
static_assert(BitRangeFitsStorage<tsr_group_ops<tsr_groups>, 15, 15>);
static_assert(not BitRangeFitsStorage<tsr_group_ops<tsr_groups>, 16, 16>);
// write-action bits are those that are action bits in every element
static_assert(tsr_group_ops<tsr_groups>::one_to_mask() == 0x01);
static_assert(tsr_group_ops<tsr_groups>::zero_to_mask() == 0);
struct partial_one_to_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'0101, 0)
{
    BF_COPY_SUPERCLASS(partial_one_to_reg)
};
static_assert(group_ops<partial_one_to_reg::bf_ops, tx_mailbox_status, access::rw, 3, 8,
                        tsr_groups>::one_to_mask() == 0);

// the elements must start within the storage
template <std::size_t COUNT, std::size_t STRIDE>
concept groups_fit = requires {
    typename regbitfieldgroups<tx_mailbox_status, tsr::bf_ops, access::rw, COUNT, STRIDE>;
};
static_assert(groups_fit<3, 8>);
static_assert(groups_fit<4, 10>);
static_assert(groups_fit<1, 32>);
static_assert(groups_fit<32, 1>);
static_assert(not groups_fit<5, 8>);
static_assert(not groups_fit<33, 1>);
static_assert(not groups_fit<0, 8>);
static_assert(not groups_fit<3, 0>);
static_assert(not groups_fit<2, std::size_t{1} << 63U>);

// group arrays of write-once registers: fields are written on a copy, not on the register
template <typename bf_ops>
struct mailbox_ctrl
{
    BF_GROUP(mailbox_ctrl);
    BF_MMREGBITS(std::int8_t, rw, 4, 6) PRIO; // signed
    BF_MMREGBITS(bool, rw, 7) ABRQ;
};
struct once_groups : BF_MMREG(std::uint32_t, rw1)
{
    BF_COPY_SUPERCLASS(once_groups)
    BF_MMREGGROUPS(mailbox_ctrl, rw, 3, 8) MB;
};
static_assert(sizeof(once_groups) == sizeof(std::uint32_t));
static_assert(WritableField<BF_TEST_MEMBER_T(once_groups, MB[0].ABRQ)>);
static_assert(not WritableField<BF_TEST_MEMBER_T(volatile once_groups, MB[0].ABRQ)>);
static_assert(ReadableField<BF_TEST_MEMBER_T(volatile once_groups, MB[0].ABRQ)>);
static_assert(is_once<decltype(std::declval<volatile once_groups&>().MB[0].ABRQ)::access()>);

// groups of other owners: host integers and byte arrays
template <typename bf_ops>
struct channel
{
    BF_GROUP(channel);
    BF_BITS(std::uint8_t, 0, 3) LEVEL;
    BF_BITS(bool, 4) ON;
};
struct host_channels : host_integer<std::uint32_t>
{
    BF_COPY_SUPERCLASS(host_channels)
    BF_GROUPS(channel, 4, 8) CH;
    BF_VIEW(channel) FIRST; // the same group as a view of element 0
};
static_assert(sizeof(host_channels) == sizeof(std::uint32_t));
static_assert(bitfilled_test::passive_owner<host_channels>);

template <typename bf_ops>
struct sample
{
    BF_GROUP(sample);
    BF_BITS(std::uint16_t, 0, 11) VALUE; // spans bytes in every other element
};
struct samples : bytes<5, std::endian::big>
{
    BF_OWNER(samples)
    BF_GROUPS(sample, 3, 12) S;
    BF_BITS(std::uint16_t, 12, 23) S1; // element 1, as a plain field
};
static_assert(sizeof(samples) == 5);
static_assert(bitfilled_test::passive_owner<samples>);

/// @return the value as a run-time value, which the compiler can't fold
std::size_t runtime(std::size_t value)
{
    volatile std::size_t copy = value;
    return copy;
}

/// @return the stored value of a register (as plain memory) after a write through a volatile
///         reference: what the write wrote
template <typename TReg, typename TAssign>
std::uint32_t written(std::uint32_t before, TAssign assign)
{
    std::uint32_t storage = before;
    assign(reinterpret_cast<volatile TReg&>(storage));
    return storage;
}
/// @return the value of a register object (a RAM copy) after a write
template <typename TReg, typename TAssign>
std::uint32_t written_copy(std::uint32_t before, TAssign assign)
{
    TReg reg;
    reg = before;
    assign(reg);
    return static_cast<std::uint32_t>(reg);
}
/// @brief  Checks that a write through a group array element stores the expected value, with a
///         run-time and a constant index, on a register and on a RAM copy.
template <typename TReg, std::size_t INDEX, typename TAssign>
void expect_written(
    std::uint32_t before, TAssign assign, std::uint32_t expected,
    const reflection::source_location& location = reflection::source_location::current())
{
    const auto at_runtime = [&](auto& reg)
    {
        assign(reg.MB[runtime(INDEX)]);
    };
    const auto at_constant = [&](auto& reg)
    {
        assign(reg.MB[INDEX]);
    };
    expect(that % written<TReg>(before, at_runtime) == expected, location);
    expect(that % written<TReg>(before, at_constant) == expected, location);
    expect(that % written_copy<TReg>(before, at_runtime) == expected, location);
    expect(that % written_copy<TReg>(before, at_constant) == expected, location);
}
} // namespace

const suite<"group"> group = []
{
    "views"_test = []
    {
        ccmr1 a{};
        a.Input.IC1F = 0xAU;
        a.Output.CC1S = 1U;
        expect(that % static_cast<std::uint32_t>(a) == 0x0000'00A1U);
        expect(that % value_of(a.Output.OC1M) == 2U);
        expect(that % value_of(a.Input.CC1S) == 1U);

        // copying the register copies all views
        const ccmr1 copy = a;
        expect(that % value_of(copy.Input.IC1F) == 0xAU);
        ccmr1 assigned{};
        assigned = a;
        expect(that % static_cast<std::uint32_t>(assigned) == 0x0000'00A1U);

        // assigning a view copies its fields only (bit 7 is outside of the output view)
        ccmr1 b{};
        b = 0x0000'0070U;
        b.Output = a.Output;
        expect(that % static_cast<std::uint32_t>(b) == 0x0000'0021U);

        // volatile views
        expect(that % written<ccmr1>(0xFFFF'FF00U, [](auto& reg) { reg.Input.IC1F = 0x5U; }) ==
               0xFFFF'FF50U);

        // read and write views of one register
        prescale p{};
        p.WR.VALUE = 0x1234U;
        expect(that % value_of(p.RD.VALUE) == 0x1234U);
    };

    "group array field writes"_test = []
    {
        // flags pending in every element: the write writes them as 0
        expect_written<tsr, 1>(0x0001'0101U, [](auto&& mb) { mb.ABRQ = true; }, 0x0000'8000U);
        expect_written<tsr, 2>(0x0001'0101U, [](auto&& mb) { mb.RQCP.clear(); }, 0x0001'0000U);
        expect_written<tsr, 0>(0x0001'0101U, [](auto&& mb) { mb.RQCP = true; }, 0x0000'0001U);
        // other bits are kept
        expect_written<tsr, 0>(0x1C00'8282U, [](auto&& mb) { mb.ABRQ = true; }, 0x1C00'8282U);
        expect_written<tsr, 2>(0x1C00'8282U, [](auto&& mb) { mb.ABRQ = true; }, 0x1C80'8282U);
        expect_written<tsr, 1>(0x1C00'8282U, [](auto&& mb) { mb.ABRQ = false; }, 0x1C00'0282U);
        // set items in an element, and the whole set
        expect_written<tsr, 1>(0x0001'0101U, [](auto&& mb) { mb.EN[1] = true; }, 0x0000'2000U);
        expect_written<tsr, 2>(0x0001'0101U, [](auto&& mb) { mb.EN = 0b11U; }, 0x0030'0000U);
        expect_written<tsr, 0>(0x0000'0030U, [](auto&& mb) { mb.EN[0] = false; }, 0x0000'0020U);
    };

    "group array field reads"_test = []
    {
        tsr reg{};
        reg = 0x0000'0200U;
        expect(that % value_of(reg.MB[0].TXOK) == false);
        expect(that % value_of(reg.MB[runtime(1)].TXOK) == true);
        expect(that % value_of(reg.MB[2].TXOK) == false);

        reg = 0x0020'1000U;
        expect(that % static_cast<bool>(reg.MB[runtime(1)].EN[0]) == true);
        expect(that % static_cast<bool>(reg.MB[runtime(1)].EN[1]) == false);
        expect(that % static_cast<std::uint32_t>(reg.MB[2].EN) == 0b10U);
        expect(that % static_cast<std::uint32_t>(reg.MB[0].EN) == 0U);

        const volatile tsr& cv = reg;
        expect(that % static_cast<bool>(cv.MB[runtime(2)].EN[1]) == true);

        // signed fields are sign-extended
        once_groups ctrl{};
        ctrl.MB[runtime(2)].PRIO = -2;
        expect(that % value_of(ctrl.MB[2].PRIO) == -2);
        expect(that % value_of(ctrl.MB[1].PRIO) == 0);
        expect(that % static_cast<std::uint32_t>(ctrl) == 0x0060'0000U);
    };

    "group array elements"_test = []
    {
        tsr reg{};
        reg = 0U;
        // an element can be named, and refers to the register
        auto mb = reg.MB[runtime(1)];
        mb.ABRQ = true;
        mb.EN[0] = true;
        expect(that % static_cast<std::uint32_t>(reg) == 0x0000'9000U);
        // the fields are located at the address of their proxy
        expect(static_cast<const void*>(&mb.ABRQ) == static_cast<const void*>(&mb));
        expect(static_cast<const void*>(&mb.EN) == static_cast<const void*>(&mb));

        // fields and sets of different elements are assigned by value, from a named element
        // (a field of a temporary element is an xvalue, fields can't be move assigned)
        reg.MB[2].ABRQ = mb.ABRQ;
        reg.MB[0].EN = mb.EN;
        expect(that % static_cast<std::uint32_t>(reg) == 0x0080'9010U);

        // copying the register copies all elements
        const tsr copy = reg;
        expect(that % static_cast<std::uint32_t>(copy) == 0x0080'9010U);
        tsr assigned{};
        assigned = reg;
        expect(that % static_cast<std::uint32_t>(assigned) == 0x0080'9010U);

        for (std::size_t i = 0; i < reg.MB.size(); ++i)
        {
            reg.MB[i].ABRQ = false;
        }
        expect(that % static_cast<std::uint32_t>(reg) == 0x0000'1010U);
    };

    "group arrays of write-once registers"_test = []
    {
        // fields are written on a copy, which keeps all of them
        once_groups copy{};
        copy.MB[runtime(1)].ABRQ = true;
        copy.MB[2].ABRQ = true;
        expect(that % static_cast<std::uint32_t>(copy) == 0x0080'8000U);
        // and stored whole
        std::uint32_t storage = 0;
        auto& reg = reinterpret_cast<volatile once_groups&>(storage);
        reg = copy;
        expect(that % storage == 0x0080'8000U);
        expect(that % static_cast<bool>(reg.MB[runtime(2)].ABRQ) == true);
    };

    "groups of host integers"_test = []
    {
        host_channels h{};
        h.CH[runtime(2)].LEVEL = 0x9U;
        h.CH[3].ON = true;
        h.FIRST.LEVEL = 0x5U;
        expect(that % static_cast<std::uint32_t>(h) == 0x1009'0005U);
        expect(that % value_of(h.CH[runtime(0)].LEVEL) == 0x5U);
        expect(that % value_of(h.CH[runtime(3)].ON) == true);
        expect(that % value_of(h.CH[runtime(2)].ON) == false);
    };

    "groups of byte arrays"_test = []
    {
        samples s{};
        s.S[runtime(1)].VALUE = 0xABCU;
        expect(that % value_of(s.S1) == 0xABCU);
        expect(that % s.data()[1] == 0x0AU);
        expect(that % s.data()[2] == 0xBCU);
        s.S[0].VALUE = 0x123U;
        s.S[runtime(2)].VALUE = 0xFEDU;
        expect(that % value_of(s.S[runtime(0)].VALUE) == 0x123U);
        expect(that % value_of(s.S[runtime(1)].VALUE) == 0xABCU);
        expect(that % value_of(s.S[runtime(2)].VALUE) == 0xFEDU);
        expect(that % s.data()[0] == 0x12U);
        expect(that % s.data()[1] == 0x3AU);
        expect(that % s.data()[3] == 0xFEU);
        expect(that % s.data()[4] == 0xD0U);
    };
};
