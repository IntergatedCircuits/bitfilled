// SPDX-License-Identifier: Apache-2.0
// Bit-band access (Arm Cortex-M3/M4): single bits of registers are read and written through their
// bit-band alias words, a single load or store instead of a read-modify-write. The operations of a
// peripheral's registers are selected by declaring `bf_mmr_ops` in the peripheral.
// Bit-band needs the hardware: this example is only compiled, not run (compare the generated code
// with and without bit-band, e.g. with arm-none-eabi-gcc -O2 -mcpu=cortex-m4).
#include <cstdint>
#include <bitfilled.hpp>

struct usart
{
    // the registers of this peripheral use bit-band access, for the peripheral region
    using bf_mmr_ops = ::bitfilled::bitband<0x4000'0000>;

    struct sr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(sr)
        BF_MMREGBITS(bool, r, 7) TXE;
        BF_MMREGBITS(bool, rw, 6) TC;
        BF_MMREGBITS(bool, r, 5) RXNE;
    } SR;
    struct dr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(dr)
        BF_MMREGBITS(std::uint16_t, rw, 0, 8) DR;
    } DR;
    std::uint32_t BRR;
    struct cr1 : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(cr1)
        BF_MMREGBITS(bool, rw, 13) UE;
        BF_MMREGBITS(std::uint8_t, rw, 2, 3) TE_RE; // two bits: a read-modify-write
        BF_MMREGBITS(bool, rw, 5) RXNEIE;
    } CR1;
};

// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
inline auto& USART1 = *reinterpret_cast<volatile usart*>(0x4001'1000);

void usart_enable()
{
    USART1.CR1.TE_RE = 3;     // read-modify-write of CR1
    USART1.CR1.UE = true;     // a single store to the alias word of bit 13
    USART1.CR1.RXNEIE = true; // a single store
}

void usart_send(std::uint8_t byte)
{
    while (not USART1.SR.TXE) // a single load of the alias word of bit 7
    {
    }
    USART1.DR.DR = byte;
}
