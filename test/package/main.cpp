// uses a field of each containing type that every compiler supports, from the packaged headers
#include <bit>
#include <cstdint>
#include <cstdio>
#include <string>
#include <bitfield_traits.hpp>
#include <bitfilled.hpp>
#include <bitfilled/version.hpp> // a single header of the library

struct host : bitfilled::host_integer<std::uint32_t>
{
    BF_OWNER(host)
    BF_BITS(std::uint8_t, 4, 11) value;
};
struct packed : bitfilled::packed_integer<std::endian::big, 3>
{
    BF_OWNER(packed)
    BF_BITS(std::uint8_t, 4, 11) value;
};
struct byte_array : bitfilled::bytes<4, std::endian::little>
{
    BF_OWNER(byte_array)
    BF_BITS(std::uint8_t, 4, 11) value;
};

template <typename T>
bool keeps_value()
{
    T owner{};
    owner.value = 0xA5;
    return owner.value == 0xA5;
}

int main()
{
    const std::string version = std::to_string(BITFILLED_VERSION_MAJOR) + "." +
                                std::to_string(BITFILLED_VERSION_MINOR) + "." +
                                std::to_string(BITFILLED_VERSION_PATCH);
    const bool passed = (version == EXPECTED_VERSION) && keeps_value<host>() &&
                        keeps_value<packed>() && keeps_value<byte_array>();
    std::printf("%s: bitfilled %s, expected %s\n", passed ? "PASS" : "FAIL", version.c_str(),
                EXPECTED_VERSION);
    return passed ? 0 : 1;
}
