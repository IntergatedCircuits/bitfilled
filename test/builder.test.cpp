#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include "bitfilled.hpp"
#include "field_traits.hpp"
#include <boost/ut.hpp>
#include <type_traits>

// constructing owners from their field values: the builder bitfilled::builder<OWNER>,
// whose fields make values when called, and which constructs (or composes) owners from them
namespace
{
using bitfilled::builder;

enum class mode : std::uint8_t
{
    off = 0,
    slow = 2,
    fast = 5,
};

// an aggregate owner (BF_OWNER)
struct host_reg : bitfilled::host_integer<std::uint16_t>
{
    BF_OWNER(host_reg)
    BF_BITS(std::uint8_t, 0, 3) low;
    BF_BITS(std::int8_t, 8, 11) signed_nibble;
    BF_BITS(mode, 12, 14) speed;
    BF_BITSET(bool, 1, 3, 4) flags BF_BITSET_POSTFIX;
};
static_assert(std::is_aggregate_v<host_reg>);
// a field constructible from a value would be a detached descriptor (e.g. a `5` argument of a
// field-typed parameter), so designated initializers aren't supported, use bitfilled::builder
// instead
static_assert(bitfilled::StatelessField<decltype(host_reg::low)>);
static_assert(not std::is_convertible_v<int, decltype(host_reg::low)>);
static_assert(not std::is_constructible_v<decltype(host_reg::speed), mode>);

// a register inheriting the superclass constructors (BF_COPY_SUPERCLASS)
struct csr : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(csr)
    BF_MMREGBITS(bool, r, 16) COUNTFLAG;
    BF_MMREGBITS(bool, rw, 2) CLKSOURCE;
    BF_MMREGBITS(bool, rw, 0) ENABLE;
    BF_MMREGBITS(std::uint8_t, rw, 4, 7) MODE;
    BF_MMREGBITS(std::uint8_t, rw, 6, 9) OVERLAPPING;
};
static_assert(not std::is_aggregate_v<csr>);

// write-1-to-clear flags in bits 0..1, a write-0-to-clear flag in bit 8
struct sr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'0003, 0x0000'0100)
{
    BF_COPY_SUPERCLASS(sr)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) FLAG0;
    BF_MMREGBITS(std::uint8_t, rw, 4, 7) MODE;
};

// write-once register: its fields are only written on a copy, stored as a whole
struct cfg : BF_MMREG(std::uint32_t, w1)
{
    BF_COPY_SUPERCLASS(cfg)
    BF_MMREGBITS(std::uint8_t, w, 0, 7) KEY;
    BF_MMREGBITS(bool, w, 8) LOCK;
};

// write-only register, written from the composed integer
struct cmd : BF_MMREG(std::uint32_t, w)
{
    BF_COPY_SUPERCLASS(cmd)
    BF_MMREGBITS(std::uint8_t, w, 0, 7) OPCODE;
    BF_MMREGBITSET(bool, w, 1, 4, 8) LINES;
};

// bit-band operations compose the same values (the value isn't written through the alias)
struct bb_reg
    : bitfilled::mmreg<std::uint32_t, bitfilled::access::rw, bitfilled::bitband<0x4000'0000>>
{
    BF_COPY_SUPERCLASS(bb_reg)
    BF_MMREGBITS(bool, rw, 3) BIT;
    BF_MMREGBITS(std::uint8_t, rw, 8, 15) BYTE;
};

struct ipv4_header : bitfilled::bytes<4, std::endian::big>
{
    BF_OWNER(ipv4_header)
    BF_BITS(std::uint8_t, 0, 3) version;
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint16_t, 16, 31) total_length;
    BF_BITSET(bool, 1, 8, 8) flags BF_BITSET_POSTFIX;
};

struct packed24 : bitfilled::packed_integer<std::endian::little, 3>
{
    BF_COPY_SUPERCLASS(packed24)
    BF_BITS(std::uint16_t, 4, 19) middle;
};

template <std::endian ENDIAN>
struct template_owner : bitfilled::bytes<2, ENDIAN>
{
    BF_TEMPLATE_OWNER(template_owner, bitfilled::bytes<2, ENDIAN>)
    BF_BITS(std::uint16_t, 0, 11) value;
};

// another owner of the same storage type
struct other : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(other)
    BF_MMREGBITS(bool, rw, 0) ENABLE;
};

// views of one register (overlapping), and a group array
template <typename bf_ops>
struct out_view
{
    BF_GROUP(out_view);
    BF_MMREGBITS(std::uint8_t, rw, 0, 3) MODE;
};
template <typename bf_ops>
struct in_view
{
    BF_GROUP(in_view);
    BF_MMREGBITS(std::uint8_t, rw, 2, 5) FILTER;
};
template <typename bf_ops>
struct channel
{
    BF_GROUP(channel);
    BF_MMREGBITS(bool, rw, 0) EN;
};
struct ccmr : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(ccmr)
    BF_MMREGVIEW(out_view, rw) Output;
    BF_MMREGVIEW(in_view, rw) Input;
    BF_MMREGBITS(bool, rw, 8) EN;
    BF_MMREGGROUPS(channel, rw, 4, 1) CH;
};

struct host_reg2 : bitfilled::host_integer<std::uint16_t>
{
    BF_OWNER(host_reg2)
    BF_BITS(std::uint8_t, 4, 7) high;
};

// BF_OWNER: a narrow interface, constructed from a storage value only explicitly, and assigned
// from its own type only
template <typename T, typename U>
concept assignable_from = requires(T target, U& source) { target = source; };
static_assert(std::is_constructible_v<host_reg, std::uint16_t>);
static_assert(not std::is_convertible_v<std::uint16_t, host_reg>);
static_assert(not assignable_from<host_reg, std::uint16_t>);
static_assert(not assignable_from<host_reg, host_reg2>);
// BF_COPY_SUPERCLASS: used like its superclass, also converted from values and other owners
static_assert(std::is_convertible_v<std::uint32_t, csr>);
static_assert(assignable_from<csr, std::uint32_t>);
static_assert(assignable_from<csr, volatile csr>);
static_assert(assignable_from<csr, other>);

// the storage value
constexpr std::uint32_t raw(const auto& reg)
{
    return static_cast<std::uint32_t>(reg);
}

// aggregate owner, signed and enum values, set items
constexpr auto& h = builder<host_reg>;
static_assert(h.compose() == 0);
static_assert(h.compose(h.low(0xF), h.signed_nibble(-1), h.speed(mode::fast)) == 0x5F0F);
static_assert(h.compose(h.flags(0, true), h.flags(2, true)) == 0x0050);
static_assert(h.compose(h.flags(0b101)) == 0x0050);
static_assert(h.construct(h.low(3)) == 3);
static_assert(bitfilled_test::passive_owner<host_reg>);

// non-aggregate owner, the value is truncated to the field
constexpr auto& c = builder<csr>;
constexpr csr csr_value = c.construct(c.ENABLE(true), c.MODE(0x15), c.CLKSOURCE(true));
static_assert(raw(csr_value) == 0x55);

// write actions: the ZERO_TO bit is written with its no-effect value 1, the ONE_TO bits with 0,
// unless the field is initialized
static_assert(builder<sr>.compose(builder<sr>.MODE(2)) == 0x120);
static_assert(builder<sr>.compose(builder<sr>.FLAG0(true)) == 0x101);

// write-once and write-only registers
static_assert(builder<cfg>.compose(builder<cfg>.KEY(0xA5), builder<cfg>.LOCK(true)) == 0x1A5);
static_assert(builder<cmd>.compose(builder<cmd>.OPCODE(0x42), builder<cmd>.LINES(3, true)) ==
              0x842);
static_assert(builder<bb_reg>.compose(builder<bb_reg>.BIT(true), builder<bb_reg>.BYTE(0xAB)) ==
              0xAB08);

// views: their fields belong to the register holding them
constexpr auto& v = builder<ccmr>;
static_assert(v.compose(v.Output.MODE(5), v.EN(true)) == 0x105);
static_assert(v.compose(v.Input.FILTER(0xF)) == 0x3C);

// byte arrays and packed integers, in their bit numbering
constexpr auto& ip = builder<ipv4_header>;
static_assert(ip.compose(ip.version(4), ip.ihl(5), ip.total_length(0x1234), ip.flags(1, true)) ==
              std::array<std::uint8_t, 4>{0x45, 0x40, 0x12, 0x34});
static_assert(ip.construct(ip.flags(0xC0)).as_array() ==
              std::array<std::uint8_t, 4>{0x00, 0xC0, 0x00, 0x00});
static_assert(static_cast<std::uint32_t>(
                  builder<packed24>.construct(builder<packed24>.middle(0xABCD))) == 0x0ABCD0);
constexpr auto& t = builder<template_owner<std::endian::little>>;
static_assert(t.construct(t.value(0x123)).as_array() == std::array<std::uint8_t, 2>{0x23, 0x01});

// the builder holds no value: a (const) copy works the same as a reference,
// also of owners that can't be copied, such as write-only registers
constexpr auto cmd_copy = builder<cmd>;
static_assert(cmd_copy.compose(cmd_copy.OPCODE(0x42)) == 0x42);
constexpr auto csr_copy = builder<csr>;
static_assert(raw(csr_copy.construct(csr_copy.ENABLE(true))) == 1);

// a field makes a value only on a const owner, so it can't be mistaken for a write
// (the requirements are checked in concepts, outside of templates they would be hard errors)
template <typename T>
concept makes_enable = requires(T& reg) { reg.ENABLE(true); };
template <typename T>
concept makes_countflag = requires(T& reg) { reg.COUNTFLAG(true); };
template <typename T>
concept makes_flag = requires(T& reg) { reg.flags(0, true); };
template <typename T>
concept makes_flag_of_3_args = requires(T& reg) { reg.flags(0, 1, true); };
template <typename T>
concept makes_channel_enable = requires(T& reg) { reg.CH[0].EN(true); };
static_assert(makes_enable<const csr>);
static_assert(not makes_enable<csr>, "non-const owner");
static_assert(not makes_enable<volatile csr>, "volatile register");
static_assert(not makes_enable<const volatile csr>, "volatile register");
static_assert(makes_flag<const host_reg>);
static_assert(not makes_flag<host_reg>, "non-const owner");
static_assert(not makes_countflag<const csr>, "read-only field");
static_assert(not makes_flag_of_3_args<const host_reg>, "too many arguments");
// group array elements find their storage through the owner cast at run time
static_assert(not makes_channel_enable<const ccmr>, "group array element");

// rejected owners and combinations
template <typename TOwner, typename... TInits>
concept composable = requires(TInits... inits) { builder<TOwner>.compose(inits...); };
using enable_init = decltype(c.ENABLE(true));
using mode_init = decltype(c.MODE(1));
using overlapping_init = decltype(c.OVERLAPPING(1));
static_assert(composable<csr, enable_init, mode_init>);
static_assert(not composable<other, enable_init>, "a field of another owner");
static_assert(not composable<csr, enable_init, enable_init>, "the same field twice");
static_assert(not composable<csr, mode_init, overlapping_init>, "overlapping fields");
static_assert(not composable<ccmr, decltype(v.Output.MODE(1)), decltype(v.Input.FILTER(1))>,
              "overlapping views");
// the items of a set are checked by index when composing
using item_init = decltype(h.flags(0, true));
static_assert(composable<host_reg, item_init, item_init>);
} // namespace

namespace
{
using namespace boost::ut;

const suite<"builder"> builder_suite = []
{
    "run-time values"_test = []
    {
        volatile std::uint8_t mode_value = 6;
        volatile bool enable = true;
        const auto reg = c.construct(c.MODE(mode_value), c.ENABLE(enable));
        expect(that % raw(reg) == 0x61U);
        expect(that % bitfilled::value_of(reg.MODE) == 6);
    };

    "single store to a volatile register"_test = []
    {
        volatile csr reg{};
        reg = csr_value;
        expect(that % raw(const_cast<const csr&>(reg)) == 0x55U);

        volatile cfg once{};
        once = builder<cfg>.construct(builder<cfg>.KEY(0x5A), builder<cfg>.LOCK(true));
        volatile cmd command{};
        command = builder<cmd>.compose(builder<cmd>.OPCODE(1));
    };
};
} // namespace
