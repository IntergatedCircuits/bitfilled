// Uses the macros with the owner of bitfilled/mmreg.hpp, which must provide the macros' types.
// (MSVC doesn't support register fields.)
#ifndef _MSC_VER
namespace bitfilled_header_check
{
template <typename bf_ops>
struct mmreg_group
{
    BF_GROUP(mmreg_group);
    BF_MMREGBITS(std::uint8_t, rw, 0, 3) low;
};

struct ctrl_reg : BF_MMREG(std::uint32_t, rw)
{
    BF_OWNER(ctrl_reg)
    BF_MMREGBITS(std::uint8_t, rw, 0, 3) low;
    BF_MMREGBITS_TYPE(std::uint8_t, r, high_type, 24, 31) high;
    BF_MMREGBITSET(bool, rw, 1, 4, 8) flags;
    BF_MMREGVIEW(mmreg_group, r) view;
    BF_MMREGGROUPS(mmreg_group, rw, 2, 16) groups;
};

struct status_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0)
{
    BF_OWNER(status_reg)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) flag0;
    BF_MMREGBITSET_ACT(bool, rw, clear, 1, 3, 1) flags;
};

struct peripheral
{
    ctrl_reg CTRL;
    BF_MMREG_RESERVED(4, 2)
    status_reg STATUS;
};
} // namespace bitfilled_header_check
#endif
