#include "bitfilled/concepts.hpp"
#include <cstdint>
#include "bitfilled/bitband_ops.hpp"
#include "bitfilled/bits.hpp"
#include "bitfilled/bytes.hpp"
#include "bitfilled/integer.hpp"
#include "bitfilled/macros.hpp"
#include "bitfilled/mmreg.hpp"
#include <type_traits>

using namespace bitfilled;

namespace
{
// ---------------------------------------------------------------------------------------------
// FieldOps

// the operations of the library's storage types
static_assert(FieldOps<host_integer<std::uint32_t>::bf_ops>);
static_assert(FieldOps<host_integer<std::int8_t>::bf_ops>);
static_assert(FieldOps<packed_integer<std::endian::big, 3>::bf_ops>);
static_assert(FieldOps<bytes<20, std::endian::little>::bf_ops>);
static_assert(FieldOps<mmreg<std::uint32_t, access::r>::bf_ops>);
static_assert(FieldOps<mmreg<std::uint16_t, access::w1, base, 0x1, 0x2, 0x4>::bf_ops>);
static_assert(FieldOps<bitband<0x4000'0000>::bitfield_ops<mmreg<std::uint32_t>>>);
static_assert(FieldOps<owned_ops<host_integer<std::uint16_t>::bf_ops, struct some_owner>>);

// operations that don't provide the required interface
struct no_int_type
{
    static constexpr std::size_t storage_bits() { return 8; }
};
struct no_storage_bits
{
    using int_type = std::uint8_t;
};
struct non_integral_int_type
{
    using int_type = float;
    static constexpr std::size_t storage_bits() { return 32; }
};
struct runtime_storage_bits
{
    using int_type = std::uint8_t;
    static std::size_t storage_bits() { return 8; }
};
struct no_storage
{
    using int_type = std::uint8_t;
    static constexpr std::size_t storage_bits() { return 0; }
};
struct runtime_access
{
    using int_type = std::uint8_t;
    static constexpr std::size_t storage_bits() { return 8; }
    static enum access access() { return access::rw; }
};
struct non_access_access
{
    using int_type = std::uint8_t;
    static constexpr std::size_t storage_bits() { return 8; }
    static constexpr int access() { return 3; }
};
struct minimal_ops
{
    using int_type = std::uint8_t;
    static constexpr std::size_t storage_bits() { return 8; }
};
// deprecated: operations without int_type or storage_bits()
static_assert(FieldOps<no_int_type>);
static_assert(FieldOps<no_storage_bits>);
static_assert(not FieldOps<non_integral_int_type>);
static_assert(not FieldOps<runtime_storage_bits>);
static_assert(not FieldOps<no_storage>);
static_assert(not FieldOps<runtime_access>);
static_assert(not FieldOps<non_access_access>);
static_assert(FieldOps<minimal_ops>);

// the descriptors and the range concepts reject operations without the interface
template <typename TOps>
concept field_definable = requires { typename bitfield<bool, TOps, 0>; };
template <typename TOps>
concept set_definable = requires { typename bitfieldset<bool, TOps, 1, 2>; };
static_assert(field_definable<minimal_ops> and set_definable<minimal_ops>);
static_assert(field_definable<no_storage_bits> and set_definable<no_storage_bits>);
static_assert(field_definable<no_int_type> and set_definable<no_int_type>);
static_assert(not field_definable<runtime_storage_bits>);
// without storage_bits(), the storage is as wide as int_type
static_assert(BitRangeFitsStorage<no_storage_bits, 0, 7>);
static_assert(not BitRangeFitsStorage<no_storage_bits, 0, 8>);
static_assert(not ItemsFitStorage<no_storage_bits, 1, 9, 0>);

// ---------------------------------------------------------------------------------------------
// WriteActionOps

// the base operations provide (empty) write-action masks for every storage
static_assert(WriteActionOps<host_integer<std::uint32_t>::bf_ops>);
static_assert(WriteActionOps<mmreg<std::uint32_t, access::rw, base, 0x1, 0>::bf_ops>);
static_assert(WriteActionOps<bitband<0x4000'0000>::bitfield_ops<mmreg<std::uint32_t>>>);
static_assert(not WriteActionOps<bytes<2, std::endian::little>::bf_ops>);
static_assert(not WriteActionOps<minimal_ops>);
// so only fields without a write action can be defined on byte arrays
template <typename TOps, enum write_action ACTION>
concept action_field_definable =
    requires { typename regbitfield<bool, TOps, access::rw, 0, 0, ACTION>; };
static_assert(action_field_definable<bytes<2, std::endian::little>::bf_ops, write_action::none>);
static_assert(
    not action_field_definable<bytes<2, std::endian::little>::bf_ops, write_action::clear>);
static_assert(action_field_definable<mmreg<std::uint32_t, access::rw, base, 0x1, 0>::bf_ops,
                                     write_action::clear>);

// ---------------------------------------------------------------------------------------------
// OpsPolicy

struct tagged_policy : base
{};
struct not_a_policy
{};
struct non_ops_policy
{
    template <typename T, enum access ACCESS>
    struct bitfield_ops
    {};
};
static_assert(OpsPolicy<base>);
static_assert(OpsPolicy<bitband<0x4000'0000>>);
static_assert(OpsPolicy<tagged_policy>);
static_assert(not OpsPolicy<not_a_policy>);
static_assert(OpsPolicy<non_ops_policy>); // deprecated: operations without int_type
static_assert(not OpsPolicy<base::bitfield_ops<host_integer<std::uint32_t>>>);
template <typename P>
concept register_policy = requires { typename mmreg<std::uint32_t, access::rw, P>; };
template <typename P>
concept host_policy = requires { typename host_integer<std::uint32_t, P>; };
static_assert(register_policy<tagged_policy> and host_policy<tagged_policy>);

// ---------------------------------------------------------------------------------------------
// BitfieldStorage, BitfieldOwner

static_assert(BitfieldStorage<host_integer<std::uint32_t>>);
static_assert(BitfieldStorage<packed_integer<std::endian::little, 3>>);
static_assert(BitfieldStorage<bytes<20, std::endian::big>>);
static_assert(BitfieldStorage<mmreg<std::uint16_t, access::w>>);
static_assert(not BitfieldStorage<std::uint32_t>);
static_assert(not BitfieldStorage<minimal_ops>);
struct no_ops_storage
{
    using superclass = no_ops_storage;
};
static_assert(not BitfieldStorage<no_ops_storage>);

static_assert(BitfieldOwner<host_integer<std::uint8_t>>);
static_assert(BitfieldOwner<bytes<20, std::endian::big>>);
// write-only registers can't be copied, they are owners nevertheless
static_assert(BitfieldOwner<mmreg<std::uint32_t, access::w>>);
struct grown_owner : host_integer<std::uint8_t>
{
    std::uint8_t extra;
};
struct destructing_owner : host_integer<std::uint8_t>
{
    ~destructing_owner() {} // NOLINT(modernize-use-equals-default)
};
static_assert(BitfieldStorage<grown_owner> and not BitfieldOwner<grown_owner>);
static_assert(BitfieldStorage<destructing_owner> and not BitfieldOwner<destructing_owner>);

// ---------------------------------------------------------------------------------------------
// ValidWriteMasks, GroupsFitStorage

using u32 = std::uint32_t;
static_assert(ValidWriteMasks<u32{0x1}, u32{0x2}>);
static_assert(ValidWriteMasks<u32{0xFFFF'FFFF}, u32{0}>);
static_assert(ValidWriteMasks<u32{0x1}, u32{0x2}, u32{0xC}>);
static_assert(not ValidWriteMasks<u32{0x1}, u32{0x1}>);
static_assert(not ValidWriteMasks<u32{0x1}, u32{0}, u32{0x1}>);
static_assert(not ValidWriteMasks<u32{0}, u32{0x2}, u32{0x3}>);
static_assert(not ValidWriteMasks<u32{0x1}, std::uint16_t{0x2}>, "masks of different types");
static_assert(not ValidWriteMasks<1.0, 2.0>, "not integral");

using ops32 = host_integer<std::uint32_t>::bf_ops;
static_assert(GroupsFitStorage<ops32, 1, 32>);
static_assert(GroupsFitStorage<ops32, 32, 1>);
static_assert(GroupsFitStorage<ops32, 4, 10>);
static_assert(not GroupsFitStorage<ops32, 33, 1>);
static_assert(not GroupsFitStorage<ops32, 2, 32>);
static_assert(not GroupsFitStorage<ops32, 0, 1>);
static_assert(not GroupsFitStorage<ops32, 1, 0>);

// ---------------------------------------------------------------------------------------------
// DefinableField, DefinableItems

using ops8 = host_integer<std::uint8_t>::bf_ops;
using bytes20_ops = bytes<20, std::endian::big>::bf_ops;
static_assert(DefinableField<std::int8_t, ops8, 0, 7>);
static_assert(DefinableField<bool, ops8, 7, 7>);
static_assert(not DefinableField<int, ops8, 4, 8>, "exceeds storage");
static_assert(not DefinableField<bool, ops8, 0, 1>, "exceeds value type");
static_assert(not DefinableField<std::int8_t, ops8, 3, 2>, "reversed range");
static_assert(not DefinableField<float, ops8, 0, 7>, "not a bit field value");
static_assert(DefinableField<std::uint64_t, bytes20_ops, 96, 159>);
static_assert(not DefinableField<std::uint64_t, bytes20_ops, 96, 160>, "exceeds storage");
#ifdef __SIZEOF_INT128__
// the field must also fit in the integer type of the operations (64 bits for byte arrays)
__extension__ using int128 = __int128;
static_assert(not DefinableField<int128, bytes20_ops, 0, 64>);
#endif
static_assert(DefinableItems<std::uint8_t, ops8, 2, 4, 0>);
static_assert(DefinableItems<bool, ops8, 1, 4, 1, 2>, "strided: items at bits 1, 3, 5, 7");
static_assert(not DefinableItems<bool, ops8, 1, 4, 2, 2>, "strided: exceeds storage");
static_assert(not DefinableItems<bool, ops8, 2, 4, 0>, "item exceeds value type");
static_assert(not DefinableItems<std::uint8_t, ops8, 0, 4, 0>, "zero sized items");
static_assert(not DefinableItems<std::uint8_t, ops8, 4, 0, 0>, "no items");

// ---------------------------------------------------------------------------------------------
// descriptors and accessors (on MSVC the fields are `__declspec(property)` accessors)
#ifndef _MSC_VER

struct act_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'00F1, 0)
{
    BF_OWNER(act_reg)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) FLAG;
    BF_MMREGBITSET_ACT(bool, rw, toggle, 1, 4, 4) T;
    BF_MMREGBITS(std::uint8_t, r, 8, 15) STATUS;
    BF_MMREGBITS(std::uint8_t, w, 16, 23) DATA;
    BF_MMREGBITSET(bool, rw, 1, 4, 24) LINES;
    BF_MMREGBITSET(bool, r, 1, 4, 28) STATES;
};
using flag_t = decltype(act_reg::FLAG);
using t_t = decltype(act_reg::T);
using status_t = decltype(act_reg::STATUS);
using data_t = decltype(act_reg::DATA);
using lines_t = decltype(act_reg::LINES);
using states_t = decltype(act_reg::STATES);
using act_ops = act_reg::bf_ops;
static_assert(BitfieldOwner<act_reg>);
static_assert(WriteActionOps<act_ops>);

struct pdu : bytes<2, std::endian::little>
{
    BF_OWNER(pdu)
    BF_BITS(std::uint8_t, 0, 7) LOW;
    BF_BITSET(bool, 1, 8, 8) HIGH;
};
static_assert(BitfieldOwner<pdu>);

// StatelessField, Field, FieldSet
static_assert(StatelessField<flag_t> and StatelessField<lines_t> and
              StatelessField<decltype(pdu::LOW)>);
static_assert(not StatelessField<std::uint8_t>);
static_assert(Field<flag_t> and Field<const volatile status_t> and Field<decltype(pdu::LOW)>);
static_assert(FieldSet<lines_t> and FieldSet<volatile t_t> and FieldSet<decltype(pdu::HIGH)>);
static_assert(not Field<lines_t> and not FieldSet<flag_t>);
static_assert(not Field<std::uint8_t> and not FieldSet<act_reg>);

// ReadableField, WritableField: limited by the access rights and the cv-qualifiers
static_assert(ReadableField<const status_t> and ReadableField<const volatile status_t>);
static_assert(not WritableField<status_t> and not WritableField<volatile status_t>);
static_assert(WritableField<data_t> and WritableField<volatile data_t>);
static_assert(not ReadableField<data_t> and not ReadableField<const volatile data_t>);
static_assert(ReadableField<const volatile flag_t> and WritableField<volatile flag_t>);
static_assert(not WritableField<const flag_t> and not WritableField<const volatile flag_t>);

// ReadableItems, WritableItems
static_assert(ReadableItems<const volatile lines_t> and WritableItems<volatile lines_t>);
static_assert(not WritableItems<const lines_t>);
static_assert(ReadableItems<volatile states_t> and not WritableItems<volatile states_t>);

// byte arrays have no volatile operations, so their fields are only accessible non-volatile
static_assert(ReadableField<const decltype(pdu::LOW)> and WritableField<decltype(pdu::LOW)>);
static_assert(not ReadableField<const volatile decltype(pdu::LOW)>);
static_assert(not WritableField<volatile decltype(pdu::LOW)>);
static_assert(WritableItems<decltype(pdu::HIGH)> and
              not WritableItems<volatile decltype(pdu::HIGH)>);

// ActionField, ActionItems
static_assert(ActionField<volatile flag_t, write_action::clear>);
static_assert(not ActionField<volatile flag_t, write_action::set>);
static_assert(not ActionField<const flag_t, write_action::clear>);
static_assert(ActionItems<volatile t_t, write_action::toggle>);
static_assert(ActionField<volatile t_t, write_action::toggle>, "all items at once");
static_assert(not ActionItems<volatile t_t, write_action::clear>);
static_assert(not ActionItems<lines_t, write_action::toggle>);
static_assert(not ActionItems<flag_t, write_action::clear>, "not a set");

// ReadsField, WritesField, ReadsItems, WritesItems: the accessors of the operations
static_assert(ReadsField<act_ops, std::uint8_t, 8, 15> and
              ReadsField<act_ops, std::uint8_t, 8, 15, true>);
static_assert(WritesField<act_ops, std::uint8_t, 16, 23, true>);
static_assert(ReadsItems<act_ops, bool, 1, 4, 24> and
              WritesItems<act_ops, bool, 1, 4, 24, 1, true>);
using r_ops = mmreg<std::uint32_t, access::r>::bf_ops;
static_assert(ReadsField<r_ops, bool, 0, 0, true> and not WritesField<r_ops, bool, 0, 0>);
static_assert(ReadsItems<r_ops, bool, 1, 4, 0> and not WritesItems<r_ops, bool, 1, 4, 0>);
using w_ops = mmreg<std::uint32_t, access::w>::bf_ops;
static_assert(WritesField<w_ops, bool, 0, 0, true> and not ReadsField<w_ops, bool, 0, 0, true>);
// write-once registers are written whole: their fields only on a (non-volatile) copy
using w1_ops = mmreg<std::uint32_t, access::w1>::bf_ops;
static_assert(WritesField<w1_ops, bool, 0, 0> and not WritesField<w1_ops, bool, 0, 0, true>);
static_assert(WritesItems<w1_ops, bool, 1, 4, 0> and
              not WritesItems<w1_ops, bool, 1, 4, 0, 1, true>);
// bit-banding operations hide the volatile base operations, with the same interface
using bitband_ops = bitband<0x4000'0000>::bitfield_ops<mmreg<std::uint32_t>>;
static_assert(ReadsField<bitband_ops, bool, 3, 3, true> and
              WritesField<bitband_ops, bool, 3, 3, true>);
static_assert(ReadsItems<bitband_ops, bool, 1, 8, 0, 2, true> and
              WritesItems<bitband_ops, bool, 1, 8, 0, 2, true>);
using pdu_ops = pdu::bf_ops;
static_assert(ReadsField<pdu_ops, std::uint8_t, 0, 7> and
              not ReadsField<pdu_ops, std::uint8_t, 0, 7, true>);

// value_of
static_assert(std::is_same_v<decltype(value_of(std::declval<const volatile act_reg&>().STATUS)),
                             std::uint8_t>);
template <typename F>
concept has_value_of = requires(const F& field) { value_of(field); };
static_assert(has_value_of<flag_t> and not has_value_of<data_t> and not has_value_of<lines_t>);

#endif // _MSC_VER
} // namespace
