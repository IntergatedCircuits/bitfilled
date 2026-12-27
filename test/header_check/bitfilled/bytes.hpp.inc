// Uses the macros with the owner of bitfilled/bytes.hpp, which must provide the macros' types.
namespace bitfilled_header_check
{
#ifndef _MSC_VER
template <typename bf_ops>
struct bytes_group
{
    BF_GROUP(bytes_group);
    BF_BITS(std::uint8_t, 0, 3) low;
};
#endif

struct header : bitfilled::bytes<4, std::endian::little>
{
    BF_OWNER(header)
    BF_BITS(std::uint16_t, 4, 15) length;
    BF_BITSET(bool, 1, 8, 16) flags BF_BITSET_POSTFIX;
#ifndef _MSC_VER
    BF_VIEW(bytes_group) view;
    BF_GROUPS(bytes_group, 4, 8) groups;
#endif
};
} // namespace bitfilled_header_check
