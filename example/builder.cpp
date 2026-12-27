// SPDX-License-Identifier: Apache-2.0
// Constructing an owner from its field values, also in a constant expression: the builder of an
// owner type is a constant object, whose fields make field values when called.
// (Not available on MSVC, where fields are properties.)
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

enum class speed : std::uint8_t
{
    off = 0,
    slow = 2,
    fast = 5,
};

struct control : bitfilled::host_integer<std::uint16_t>
{
    BF_OWNER(control)
    BF_BITS(bool, 0) enable;
    BF_BITS(speed, 1, 3) fan;
    BF_BITSET(bool, 1, 8, 8) channels BF_BITSET_POSTFIX;
};

struct ipv4_start : bitfilled::bytes<4, std::endian::big>
{
    BF_OWNER(ipv4_start)
    BF_BITS(std::uint8_t, 0, 3) version;
    BF_BITS(std::uint8_t, 4, 7) ihl;
    BF_BITS(std::uint16_t, 16, 31) total_length;
};

constexpr auto ctrl = bitfilled::builder<control>;
// a constant: the fields not given are 0, set items are given by index
constexpr control initial = ctrl.construct(ctrl.enable(true), ctrl.fan(speed::slow),
                                           ctrl.channels(3, true), ctrl.channels(5, true));
static_assert(static_cast<std::uint16_t>(initial) == 0x2805);

// compose() gives the storage value instead: the integer, or the bytes
constexpr auto ip = bitfilled::builder<ipv4_start>;
constexpr std::array<std::uint8_t, 4> header_bytes =
    ip.compose(ip.version(4), ip.ihl(5), ip.total_length(1500));
static_assert(header_bytes == std::array<std::uint8_t, 4>{0x45, 0x00, 0x05, 0xdc});

int main()
{
    control c = initial;
    c.fan = speed::fast;
    std::printf("initial: 0x%04x, modified: 0x%04x\n",
                unsigned{static_cast<std::uint16_t>(initial)},
                unsigned{static_cast<std::uint16_t>(c)});
    std::printf("header: %02x %02x %02x %02x\n", header_bytes[0], header_bytes[1], header_bytes[2],
                header_bytes[3]);
    return 0;
}
