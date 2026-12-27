// SPDX-License-Identifier: Apache-2.0
// Registers with bits where a write triggers an action (SVD modifiedWriteValues), e.g.
// write-1-to-clear interrupt flags. A plain read-modify-write of another field writes the pending
// flags back as 1, clearing them; with the write-action masks of the register, field writes write
// them with their no-effect value instead.
// On an Arm target the registers are at their addresses, elsewhere (e.g. on a PC) the example runs
// on simulated registers in RAM, and shows the values written: the actions themselves only happen
// in the hardware.
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

// the flags RXNE and OVR (bits 0 and 1) are cleared by writing 1 (ONE_TO = 0x3)
struct isr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'0003, 0)
{
    BF_COPY_SUPERCLASS(isr)
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) RXNE; // RXNE.clear() writes 1 to it
    BF_MMREGBITS_ACT(bool, rw, clear, 1, 1) OVR;
    BF_MMREGBITS(std::uint8_t, rw, 4, 5) MODE;
};

// the same register, without the write-action masks: the hazard
struct naive_isr : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(naive_isr)
    BF_MMREGBITS(bool, rw, 0) RXNE;
    BF_MMREGBITS(bool, rw, 1) OVR;
    BF_MMREGBITS(std::uint8_t, rw, 4, 5) MODE;
};

// only write-1-to-clear flags (bits 0..3) and read-only bits: the bits other than the flags need
// no preserving (ZERO_FILL), so clearing a flag is a single store, without reading the register
struct sr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0, 0xFFFF'FFF0)
{
    BF_COPY_SUPERCLASS(sr)
    BF_MMREGBITSET_ACT(bool, rw, clear, 1, 4, 0) PENDING;
    BF_MMREGBITS(bool, r, 8) BUSY;
};

struct peripheral
{
    isr ISR;
    naive_isr NAIVE_ISR; // the same register as ISR, in a real peripheral
    sr SR;
};

#ifdef __arm__
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
inline auto& PERIPH = *reinterpret_cast<volatile peripheral*>(0x4000'1000);
#else
inline volatile peripheral simulated_peripheral{};
inline auto& PERIPH = simulated_peripheral;
#endif

void set_mode(std::uint8_t mode)
{
    PERIPH.ISR.MODE = mode; // reads ISR, writes the flags as 0: they stay pending
}

void set_mode_naive(std::uint8_t mode)
{
    PERIPH.NAIVE_ISR.MODE = mode; // reads ISR, writes the pending flags back as 1: clears them
}

void acknowledge_overrun()
{
    PERIPH.ISR.OVR.clear(); // writes 1 to OVR only, RXNE stays pending
}

void acknowledge(unsigned line)
{
    PERIPH.SR.PENDING.clear(line); // a single store of (1 << line)
}

int main()
{
    // both flags pending, as set by the hardware
    PERIPH.ISR = 0x3;
    PERIPH.NAIVE_ISR = 0x3;

    set_mode(2);
    set_mode_naive(2);
    std::printf("mode write, with the masks: 0x%02x, without: 0x%02x\n",
                static_cast<unsigned>(PERIPH.ISR), static_cast<unsigned>(PERIPH.NAIVE_ISR));

    PERIPH.ISR = 0x23;
    acknowledge_overrun();
    std::printf("overrun acknowledged: 0x%02x\n", static_cast<unsigned>(PERIPH.ISR));

    PERIPH.SR = 0x10F; // busy, all flags pending
    acknowledge(2);
    std::printf("line 2 acknowledged: 0x%03x\n", static_cast<unsigned>(PERIPH.SR));
    return 0;
}
