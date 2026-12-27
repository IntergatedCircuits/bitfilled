// SPDX-License-Identifier: Apache-2.0
// Bit fields of a host integer: the same layout as a standard bit field struct, but portable,
// with absolute bit positions, and with bit field sets (arrays of bit fields).
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

// a standard bit field struct: the order and placement of the fields is implementation-defined
struct standard_flags
{
    unsigned boolean : 1;
    unsigned enumerated : 3;
    unsigned bits : 16;
};

// the same, with bitfilled: fields at absolute bit positions of an unsigned integer
struct flags : bitfilled::host_integer<unsigned>
{
    BF_OWNER(flags)                                     // must precede the bit fields
    BF_BITS(bool, 0) boolean;                           // 1 bit at offset 0
    BF_BITS(std::memory_order, 1, 3) enumerated;        // 3 bits at offset 1
    BF_BITSET(bool, 1, 16, 4) bitset BF_BITSET_POSTFIX; // 16 * 1 bits at offset 4
};
static_assert(sizeof(flags) == sizeof(unsigned)); // the fields take no space of their own
static_assert(sizeof(standard_flags) == sizeof(unsigned));

int main()
{
    flags f{}; // zero
    f.boolean = true;
    f.enumerated = std::memory_order_release;
    f.bitset[3] = true;
    f.bitset[15] = static_cast<bool>(f.bitset[3]);

    // the fields read as their value type
    const bool b = f.boolean;
    const auto order = static_cast<std::memory_order>(f.enumerated);
    std::printf("boolean: %d, enumerated: %d, bitset[3]: %d\n", b, static_cast<int>(order),
                static_cast<bool>(f.bitset[3]));

    // the owner converts to its integer
    std::printf("flags: 0x%08x\n", static_cast<unsigned>(f));

    standard_flags s{};
    s.boolean = 1;
    s.enumerated = static_cast<unsigned>(std::memory_order_release);
    s.bits = (1U << 3) | (1U << 15);
    // the layout of standard bit fields depends on the compiler (and its ABI), bitfilled's doesn't
    std::printf("standard bit fields on this compiler: 0x%08x\n", std::bit_cast<unsigned>(s));
    return 0;
}
