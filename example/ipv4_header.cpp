// SPDX-License-Identifier: Apache-2.0
// A protocol header as a byte array with big endian bit fields, numbered as in the RFC 791
// diagram (MSB0: bit 0 is the most significant bit of byte 0), which may span several bytes.
// Fields may overlap: each address is a 32-bit field, and also a set of its four octets.
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

struct ipv4_header : bitfilled::bytes<20, std::endian::big>
{
    BF_OWNER(ipv4_header)
    BF_BITS(std::uint8_t, 0, 3) version;
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint8_t, 8, 13) dscp;
    BF_BITS(std::uint8_t, 14, 15) ecn;
    BF_BITS(std::uint16_t, 16, 31) total_length;
    BF_BITS(std::uint16_t, 32, 47) identification;
    BF_BITS(bool, 49) dont_fragment;
    BF_BITS(bool, 50) more_fragments;
    BF_BITS(std::uint16_t, 51, 63) fragment_offset; // spans bytes 6 and 7
    BF_BITS(std::uint8_t, 64, 71) time_to_live;
    BF_BITS(std::uint8_t, 72, 79) protocol;
    BF_BITS(std::uint16_t, 80, 95) header_checksum;
    BF_BITS(std::uint32_t, 96, 127) source;
    BF_BITS(std::uint32_t, 128, 159) destination;
    BF_BITSET(std::uint8_t, 8, 4, 96) source_octets BF_BITSET_POSTFIX;       // 4 * 8 bits
    BF_BITSET(std::uint8_t, 8, 4, 128) destination_octets BF_BITSET_POSTFIX; // 4 * 8 bits
};
static_assert(sizeof(ipv4_header) == 20); // no padding: copied from and to buffers as-is

int main()
{
    // a captured header: 192.168.0.1 -> 192.168.0.199, UDP, don't fragment
    const std::array<std::uint8_t, 20> captured{0x45, 0x00, 0x00, 0x73, 0x00, 0x00, 0x40,
                                                0x00, 0x40, 0x11, 0xb8, 0x61, 0xc0, 0xa8,
                                                0x00, 0x01, 0xc0, 0xa8, 0x00, 0xc7};
    ipv4_header header{};
    header.as_array() = captured;

    std::printf("version: %u, header length: %u words, total length: %u\n",
                unsigned{header.version}, unsigned{header.ihl}, unsigned{header.total_length});
    std::printf("don't fragment: %d, TTL: %u, protocol: %u\n",
                static_cast<bool>(header.dont_fragment), unsigned{header.time_to_live},
                unsigned{header.protocol});
    std::printf("source: %u.%u.%u.%u\n", unsigned{header.source_octets[0]},
                unsigned{header.source_octets[1]}, unsigned{header.source_octets[2]},
                unsigned{header.source_octets[3]});
    std::printf("destination: %u.%u.%u.%u\n", unsigned{header.destination_octets[0]},
                unsigned{header.destination_octets[1]}, unsigned{header.destination_octets[2]},
                unsigned{header.destination_octets[3]});

    // writing a field changes only its bits, in the bytes it spans
    header.source_octets[3] = 7; // 192.168.0.7
    std::printf("source after writing octet 3: 0x%08x\n", static_cast<unsigned>(header.source));
    header.fragment_offset = 0x1234;
    std::printf("bytes 6..7 after writing the fragment offset: %02x %02x\n", header.data()[6],
                header.data()[7]);
    return 0;
}
