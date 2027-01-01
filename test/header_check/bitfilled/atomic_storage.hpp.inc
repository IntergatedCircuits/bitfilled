// Uses the macros with the owner of bitfilled/atomic_storage.hpp, which must provide the macros'
// types, and the named operations of its fields. (MSVC doesn't support atomic storage.)
#ifndef _MSC_VER
namespace bitfilled_header_check_atomic
{
template <typename bf_ops>
struct atomic_group
{
    BF_GROUP(atomic_group);
    BF_BITS(std::uint8_t, 0, 3) low;
};

struct shared_state : bitfilled::atomic_storage<std::uint32_t, 2>
{
    BF_OWNER(shared_state)
    BF_BITS(std::uint8_t, 0, 3) low;
    BF_BITSET(bool, 1, 40, 8) flags;
    BF_MMREGBITS(bool, r, 4) read_only;
    BF_VIEW(atomic_group) view;
    BF_MMREGVIEW(atomic_group, r) read_only_view;
    BF_GROUPS(atomic_group, 8, 8) groups;
};

inline bool use(shared_state& shared)
{
    shared.low.store(1, std::memory_order_relaxed);
    shared.groups[2].low.fetch_add(1);
    return shared.flags[33].exchange(true) and shared.read_only.load() and
           (shared.read_only_view.low.load() == 1);
}
} // namespace bitfilled_header_check_atomic
#endif
