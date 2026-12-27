// Uses the macros with the owners of bitfilled/span.hpp, which must provide the macros' types.
// (MSVC doesn't support register fields.)
#ifndef _MSC_VER
namespace bitfilled_header_check_span
{
template <typename bf_ops>
struct span_group
{
    BF_GROUP(span_group);
    BF_MMREGBITS(std::uint8_t, rw, 0, 3) low;
};

struct ctrl_array : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_OWNER(ctrl_array)
    BF_MMREGBITSPAN(std::uint8_t, rw, 4, 16, 0, 8) items;
    BF_MMREGBITSPAN_REVERSE(std::uint8_t, rw, 4, 16, 0, 8) reversed;
    BF_MMREGGROUPS(span_group, rw, 16, 4, 8) groups;
    BF_MMREGBITS_AT(std::uint8_t, rw, 1, 0, 3) field_at;
    BF_MMREGBITSET_AT(bool, rw, 0, 1, 4, 0) set_at;
};

struct status_array : BF_MMREGARRAY_MODWRITE(std::uint32_t, rw, 2, 0x0000'00FF, 0)
{
    BF_OWNER(status_array)
    BF_MMREGBITSPAN_ACT(bool, rw, clear, 1, 16, 0, 8) flags;
    BF_MMREGBITS_AT_ACT(bool, rw, clear, 1, 0, 0) flag_at;
    BF_MMREGBITSET_AT_ACT(bool, rw, clear, 0, 1, 2, 0) flags_at;
};

struct reg_type : BF_MMREG(std::uint32_t, rw)
{
    BF_OWNER(reg_type)
    BF_MMREGBITS(std::uint8_t, rw, 24, 31) key;
};
struct typed_array : BF_REGARRAY(reg_type, 2)
{
    BF_OWNER(typed_array)
    BF_MMREGBITSPAN(std::uint8_t, rw, 4, 12, 0, 6) items;
};
} // namespace bitfilled_header_check_span
#endif
