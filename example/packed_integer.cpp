// SPDX-License-Identifier: Apache-2.0
// An integer of a fixed byte order and size, stored as bytes (no alignment, no padding), e.g. a
// 24-bit big endian field of a protocol, with bit fields numbered as in the protocol's diagrams
// (MSB0 for big endian, LSB0 for little endian).
#include <bit>
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

// a 3-byte big endian value: bit 0 is the most significant bit
struct label_entry : bitfilled::packed_integer<std::endian::big, 3>
{
    BF_COPY_SUPERCLASS(label_entry) // assignable from its integer, like the superclass
    BF_BITS(std::uint32_t, 0, 19) label;
    BF_BITS(std::uint8_t, 20, 22) traffic_class;
    BF_BITS(bool, 23) bottom_of_stack;
};
static_assert(sizeof(label_entry) == 3);

int main()
{
    label_entry entry{};
    entry.label = 0x12345;
    entry.traffic_class = 5;
    entry.bottom_of_stack = true;

    std::printf("value: 0x%06x\n", static_cast<unsigned>(static_cast<std::uint32_t>(entry)));
    std::printf("bytes: %02x %02x %02x\n", entry.data()[0], entry.data()[1], entry.data()[2]);

    entry = 0xABCDE3; // the whole integer
    std::printf("label: 0x%05x, traffic class: %u, bottom of stack: %d\n",
                static_cast<unsigned>(entry.label), unsigned{entry.traffic_class},
                static_cast<bool>(entry.bottom_of_stack));
    return 0;
}
