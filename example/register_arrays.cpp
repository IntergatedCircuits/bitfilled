// SPDX-License-Identifier: Apache-2.0
// Register arrays and bit field spans: arrays of fields that continue in the next register, e.g.
// the alternate function selection of the STM32 GPIO pins (16 items of 4 bits, pins 0 to 7 in
// AFRL, pins 8 to 15 in AFRH). An item access is a single access to the register holding the item.
// On an Arm target the registers are at their addresses, elsewhere (e.g. on a PC) the example runs
// on simulated registers in RAM.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <bitfilled.hpp>

enum class af_e : std::uint8_t
{
    AF0 = 0,
    AF7 = 7, // e.g. USART1..3
    AF15 = 15,
};

struct gpio
{
    struct afr : BF_MMREGARRAY(std::uint32_t, rw, 2)
    {
        BF_COPY_SUPERCLASS(afr)
        BF_MMREGBITSPAN(af_e, rw, 4, 16, 0, 8)
        AFSEL; // 16 items of 4 bits, from bit 0, 8 per register
    } AFR;
};

struct adc
{
    // the regular sequence: SQ1..SQ16 of 5 bits, 6 per register, starting in the last register,
    // and the sequence length L in bits 20..23 of the first register only
    struct sqr : BF_MMREGARRAY(std::uint32_t, rw, 3)
    {
        BF_COPY_SUPERCLASS(sqr)
        BF_MMREGBITSPAN_REVERSE(std::uint8_t, rw, 5, 16, 0, 6) SQ;
        BF_MMREGBITS_AT(std::uint8_t, rw, 0, 20, 23) L; // a field of register 0
    } SQR;
};

#ifdef __arm__
// NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
inline auto& GPIOA = *reinterpret_cast<volatile gpio*>(0x4002'0020);
inline auto& ADC1 = *reinterpret_cast<volatile adc*>(0x4001'202C);
// NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
#else
inline volatile gpio simulated_gpio{};
inline auto& GPIOA = simulated_gpio;
inline volatile adc simulated_adc{};
inline auto& ADC1 = simulated_adc;
#endif

void select_alternate_function(unsigned pin, af_e function)
{
    GPIOA.AFR.AFSEL[pin] = function; // one read-modify-write of AFR[pin / 8]
}

void set_sequence(std::span<const std::uint8_t> channels)
{
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        ADC1.SQR.SQ[i] = channels[i];
    }
    ADC1.SQR.L = static_cast<std::uint8_t>(channels.size() - 1);
}

int main()
{
    select_alternate_function(2, af_e::AF7);  // USART2 TX
    select_alternate_function(10, af_e::AF7); // USART1 RX
    std::printf("AFRL: 0x%08x, AFRH: 0x%08x\n", static_cast<unsigned>(GPIOA.AFR[0]),
                static_cast<unsigned>(GPIOA.AFR[1]));

    const std::array<std::uint8_t, 7> channels{3, 1, 4, 1, 5, 9, 2};
    set_sequence(channels);
    std::printf("SQR1: 0x%08x, SQR2: 0x%08x, SQR3: 0x%08x\n", static_cast<unsigned>(ADC1.SQR[0]),
                static_cast<unsigned>(ADC1.SQR[1]), static_cast<unsigned>(ADC1.SQR[2]));
    return 0;
}
