// Uses the macros with the owners of bitfilled/integer.hpp, which must provide the macros' types.
namespace bitfilled_header_check
{
#ifndef _MSC_VER
template <typename bf_ops>
struct integer_group
{
    BF_GROUP(integer_group);
    BF_BITS(std::uint8_t, 0, 3) low;
};
#endif

struct host_reg : bitfilled::host_integer<std::uint32_t>
{
    BF_OWNER(host_reg)
    BF_BITS(std::uint8_t, 0, 3) low;
    BF_BITSET(bool, 1, 4, 8) flags BF_BITSET_POSTFIX;
#ifndef _MSC_VER
    BF_VIEW(integer_group) view;
    BF_GROUPS(integer_group, 2, 16) groups;
#endif
};

struct packed_reg : bitfilled::packed_integer<std::endian::big, 3>
{
    BF_OWNER(packed_reg)
    BF_BITS(std::uint8_t, 0, 3) high;
    BF_BITSET(bool, 1, 4, 8) flags BF_BITSET_POSTFIX;
};
} // namespace bitfilled_header_check
