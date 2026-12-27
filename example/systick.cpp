// SPDX-License-Identifier: Apache-2.0
// A memory-mapped register map: the SysTick timer of Arm Cortex-M CPUs. The access rights of the
// registers and of their fields are part of their types, so a write to a read-only field doesn't
// compile.
// On an Arm target the register map is at its address, elsewhere (e.g. on a PC) the example runs
// on a simulated register map in RAM.
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

struct systick
{
    struct csr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(csr)
        BF_MMREGBITS(bool, r, 16) COUNTFLAG; // read-only in a read-write register
        BF_MMREGBITS(bool, rw, 2) CLKSOURCE;
        BF_MMREGBITS(bool, rw, 1) TICKINT;
        BF_MMREGBITS(bool, rw, 0) ENABLE;
    } CSR;
    struct rvr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(rvr)
        BF_MMREGBITS(std::uint32_t, rw, 0, 23) RELOAD;
    } RVR;
    struct cvr : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(cvr)
        BF_MMREGBITS(std::uint32_t, rw, 0, 23) CURRENT; // any write clears it and COUNTFLAG
    } CVR;
    struct calib : BF_MMREG(std::uint32_t, r) // a read-only register: all its fields are read-only
    {
        BF_COPY_SUPERCLASS(calib)
        BF_MMREGBITS(bool, r, 31) NOREF;
        BF_MMREGBITS(bool, r, 30) SKEW;
        BF_MMREGBITS(std::uint32_t, r, 0, 23) TENMS;
    } CALIB;
};
static_assert(sizeof(systick) == 4 * sizeof(std::uint32_t));

#ifdef __arm__
inline auto& SYSTICK = *reinterpret_cast<volatile systick*>(0xE000'E010);
#else
inline volatile systick simulated_systick{};
inline auto& SYSTICK = simulated_systick;
#endif

// starts the timer, with an interrupt every `ticks` CPU clock cycles
void start_systick(std::uint32_t ticks)
{
    SYSTICK.RVR.RELOAD = ticks - 1;
    SYSTICK.CVR = 0;
    SYSTICK.CSR.CLKSOURCE = true;
    SYSTICK.CSR.TICKINT = true;
    SYSTICK.CSR.ENABLE = true;
    // SYSTICK.CSR.COUNTFLAG = false; // compile error: read-only field
    // SYSTICK.CALIB.TENMS = 0;       // compile error: read-only register
}

bool systick_wrapped()
{
    return SYSTICK.CSR.COUNTFLAG;
}

int main()
{
    start_systick(1000);
    std::printf("CSR: 0x%08x, RVR: 0x%08x\n", static_cast<unsigned>(SYSTICK.CSR),
                static_cast<unsigned>(SYSTICK.RVR));

    // a snapshot of a register: one read, its fields are then read from RAM
    systick::csr csr{};
    csr = SYSTICK.CSR;
    std::printf("enabled: %d, interrupt: %d, wrapped: %d\n", static_cast<bool>(csr.ENABLE),
                static_cast<bool>(csr.TICKINT), systick_wrapped());
    return 0;
}
