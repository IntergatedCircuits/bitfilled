// SPDX-License-Identifier: Apache-2.0
// Bit fields at run-time positions of byte spans, e.g. the signals of a CAN message described by
// a database, with the bit numbering of bitfilled::bytes: MSB0 for big endian (Motorola),
// LSB0 for little endian (Intel).
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <bitfilled.hpp>

struct signal
{
    const char* name;
    std::size_t first_bit;
    std::size_t last_bit;
};

int main()
{
    std::array<std::uint8_t, 8> frame{};
    const std::array<signal, 3> signals{{
        {.name = "speed", .first_bit = 4, .last_bit = 19},
        {.name = "gear", .first_bit = 20, .last_bit = 23},
        {.name = "rpm", .first_bit = 32, .last_bit = 47},
    }};
    const std::array<std::uint16_t, 3> values{1234, 5, 3000};

    for (std::size_t i = 0; i < signals.size(); ++i)
    {
        // false, leaving the data unmodified, if the range doesn't fit
        if (not bitfilled::set_bits<std::endian::big>(frame, signals[i].first_bit,
                                                      signals[i].last_bit, values[i]))
        {
            return 1;
        }
    }
    for (const auto& s : signals)
    {
        const std::optional<std::uint16_t> value =
            bitfilled::get_bits<std::endian::big, std::uint16_t>(frame, s.first_bit, s.last_bit);
        std::printf("%s: %u\n", s.name, unsigned{value.value()});
    }

    // a range beyond the data is rejected
    const bool too_far = bitfilled::get_bits<std::endian::big>(frame, 60, 70).has_value();
    std::printf("bits 60..70 of 8 bytes: %s\n", too_far ? "read" : "rejected");

    // positions as template arguments: the byte layout is resolved at compile time
    const auto rpm = bitfilled::get_bits<std::endian::big, 32, 47, std::uint16_t>(frame);
    std::printf("rpm (static position): %u\n", unsigned{rpm.value()});
    return 0;
}
