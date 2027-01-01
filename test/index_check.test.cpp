// checks that every bit field set access checks its item index with BITFILLED_ASSERT,
// in its own executable, as BITFILLED_ASSERT is customized here (it must be the same in all
// translation units of a program)
#include <cstddef>
#include <cstdint>

namespace bitfilled_test
{
inline std::size_t index_failures = 0;
} // namespace bitfilled_test
#define BITFILLED_ASSERT(EXPR) ((EXPR) ? void() : void(++bitfilled_test::index_failures))

#include <bit>
#include "bitfilled.hpp"
#include <boost/ut.hpp>

using namespace boost::ut;
using bitfilled_test::index_failures;

namespace
{
struct host_set : bitfilled::host_integer<std::uint32_t>
{
    BF_OWNER(host_set)
    BF_BITSET(std::uint8_t, 4, 3, 4) NIBBLES BF_BITSET_POSTFIX;
};
struct bytes_set : bitfilled::bytes<4, std::endian::big>
{
    BF_OWNER(bytes_set)
    BF_BITSET(std::uint8_t, 4, 3, 4) NIBBLES BF_BITSET_POSTFIX;
};
// registers aren't supported on MSVC (as in mmreg.test.cpp)
#ifndef _MSC_VER
struct mm_set : bitfilled::mmreg<std::uint32_t, bitfilled::access::rw, bitfilled::base>
{
    BF_COPY_SUPERCLASS(mm_set)
    BF_MMREGBITSET(bool, rw, 1, 3, 4) LINES;
};
struct bb_set
    : bitfilled::mmreg<std::uint32_t, bitfilled::access::rw, bitfilled::bitband<0x4000'0000>>
{
    BF_COPY_SUPERCLASS(bb_set)
    BF_MMREGBITSET(bool, rw, 1, 3, 4) LINES;
};
// bit field groups aren't supported on MSVC either
template <typename bf_ops>
struct pair_group
{
    BF_GROUP(pair_group);
    BF_BITS(bool, 0) A;
    BF_BITSET(bool, 1, 2, 1) B;
};
struct host_groups : bitfilled::host_integer<std::uint32_t>
{
    BF_OWNER(host_groups)
    BF_GROUPS(pair_group, 3, 8) G;
};
// register arrays: spans, group arrays spanning the registers, and the registers themselves
struct mm_array : BF_MMREGARRAY(std::uint32_t, rw, 2)
{
    BF_OWNER(mm_array)
    BF_MMREGBITSPAN(std::uint8_t, rw, 4, 12, 0, 8) NIBBLES;
    BF_MMREGGROUPS(pair_group, rw, 5, 8, 3) G;
};
// atomic storage: the items are in several words, and accessed by their named operations
struct atomic_sets : bitfilled::atomic_storage<std::uint32_t, 2>
{
    BF_OWNER(atomic_sets)
    BF_BITSET(bool, 1, 40, 0) LINES;
    BF_GROUPS(pair_group, 3, 8) G;
};
#endif

/// @return the number of index check failures of the access
template <typename TAccess>
std::size_t failures_of(TAccess access)
{
    index_failures = 0;
    access();
    return index_failures;
}
} // namespace

int main()
{
    "valid indexes pass the check"_test = []
    {
        host_set h{};
        expect(that % failures_of([&] { h.NIBBLES[2] = 5; }) == 0U);
        expect(that % failures_of([&] { [[maybe_unused]] std::uint8_t v = h.NIBBLES[2]; }) == 0U);
        expect(that % static_cast<std::uint32_t>(h) == 0x0000'5000U);

#ifndef _MSC_VER
        // the last element and its last item
        host_groups g{};
        expect(that % failures_of([&] { g.G[2].A = true; }) == 0U);
        expect(that % failures_of([&] { g.G[2].B[1] = true; }) == 0U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = g.G[2].B[1]; }) == 0U);
        expect(that % static_cast<std::uint32_t>(g) == 0x0005'0000U);

        // the last item of a span, the last element of a group array spanning the registers,
        // and the last register
        mm_array a{};
        expect(that % failures_of([&] { a.NIBBLES[11] = 5; }) == 0U);
        expect(that % failures_of([&] { [[maybe_unused]] std::uint8_t v = a.NIBBLES[11]; }) == 0U);
        expect(that % failures_of([&] { a.G[4].B[1] = true; }) == 0U);
        expect(that % failures_of([&] { a[1] = a[1]; }) == 0U);
        expect(that % static_cast<std::uint32_t>(a[1]) == 0x0000'5400U);

        atomic_sets s{};
        expect(that % failures_of([&] { s.LINES[39].store(true); }) == 0U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = s.LINES[39].load(); }) == 0U);
        expect(that % failures_of([&] { s.G[2].B[1].store(true); }) == 0U);
        expect(that % s.LINES[18].load() == true);
#endif
    };
    "out of range indexes fail the check"_test = []
    {
        host_set h{};
        expect(that % failures_of([&] { h.NIBBLES[3] = 1; }) == 1U);
        expect(that % failures_of([&] { [[maybe_unused]] std::uint8_t v = h.NIBBLES[3]; }) == 1U);

        bytes_set b{};
        expect(that % failures_of([&] { b.NIBBLES[3] = 1; }) == 1U);
        expect(that % failures_of([&] { [[maybe_unused]] std::uint8_t v = b.NIBBLES[3]; }) == 1U);

#ifndef _MSC_VER
        std::uint32_t storage = 0;
        auto& m = reinterpret_cast<volatile mm_set&>(storage);
        expect(that % failures_of([&] { m.LINES[3] = true; }) == 1U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = m.LINES[3]; }) == 1U);

        // a non-volatile copy, as the host has no bit-band alias region
        bb_set copy;
        copy = 0;
        expect(that % failures_of([&] { copy.LINES[3] = true; }) == 1U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = copy.LINES[3]; }) == 1U);

        // group arrays check the element index, and the item index of their sets
        host_groups g{};
        expect(that % failures_of([&] { g.G[3].A = true; }) != 0U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = g.G[3].A; }) != 0U);
        expect(that % failures_of([&] { g.G[0].B[2] = true; }) == 1U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = g.G[0].B[2]; }) == 1U);

        // spans check the item index (and then access a valid register)
        std::uint32_t array_storage[2]{};
        auto& a = reinterpret_cast<volatile mm_array&>(array_storage);
        expect(that % failures_of([&] { a.NIBBLES[12] = 1; }) != 0U);
        expect(that % failures_of([&] { [[maybe_unused]] std::uint8_t v = a.NIBBLES[12]; }) != 0U);
        expect(that % failures_of([&] { a.G[5].A = true; }) != 0U);
        expect(that % failures_of([&] { a.G[0].B[2] = true; }) == 1U);

        // atomic storage checks the index where the item is located
        atomic_sets s{};
        const auto& reader = s;
        expect(that % failures_of([&] { s.LINES[40].store(true); }) == 1U);
        expect(that % failures_of([&] { [[maybe_unused]] bool v = reader.LINES[40].load(); }) ==
               1U);
        expect(that % failures_of([&] { s.G[3].A.store(true); }) != 0U);
        expect(that % failures_of([&] { s.G[0].B[2].store(true); }) == 1U);
#endif
    };
}
