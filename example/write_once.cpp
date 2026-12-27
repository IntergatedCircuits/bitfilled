// SPDX-License-Identifier: Apache-2.0
// Registers where only the first write after reset takes effect (SVD writeOnce): their fields
// can't be written on the register, only on a copy (or with the builder), which is then stored
// in the register as a whole, in a single write.
// On an Arm target the registers are at their addresses, elsewhere (e.g. on a PC) the example runs
// on simulated registers in RAM.
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

struct watchdog
{
    // write-once configuration
    struct cfg : BF_MMREG(std::uint32_t, w1)
    {
        BF_COPY_SUPERCLASS(cfg)
        BF_MMREGBITS(std::uint16_t, w, 0, 11) TIMEOUT;
        BF_MMREGBITS(std::uint8_t, w, 12, 14) PRESCALER;
        BF_MMREGBITS(bool, w, 15) LOCK;
    } CFG;
    // write-only command register
    struct cmd : BF_MMREG(std::uint32_t, w)
    {
        BF_COPY_SUPERCLASS(cmd)
        BF_MMREGBITS(std::uint16_t, w, 0, 15) KEY;
    } CMD;
};

#ifdef __arm__
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
inline auto& WDT = *reinterpret_cast<volatile watchdog*>(0x4000'3000);

template <typename R>
void print_written(const char* /*name*/, const volatile R& /*reg*/)
{}
#else
inline volatile watchdog simulated_watchdog{};
inline auto& WDT = simulated_watchdog;

// prints what the simulated hardware sees, the program itself can't read these registers
template <typename R>
void print_written(const char* name, const volatile R& reg)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const std::uint32_t value = reinterpret_cast<const volatile std::uint32_t&>(reg);
    std::printf("%s: 0x%04x\n", name, static_cast<unsigned>(value));
}
#endif

void configure(std::uint16_t timeout)
{
    watchdog::cfg v{}; // a copy in RAM
    v.TIMEOUT = timeout;
    v.PRESCALER = 4;
    v.LOCK = true;
    WDT.CFG = v; // one store
    // WDT.CFG.TIMEOUT = timeout; // compile error: the field of a write-once register
}

void configure_constant()
{
    // in one statement: a store of a constant
    constexpr auto b = bitfilled::builder<watchdog::cfg>;
    WDT.CFG = b.construct(b.TIMEOUT(1000), b.PRESCALER(4), b.LOCK(true));
}

void refresh()
{
    // a write-only register can't be copied (read), it is written from the composed integer
    constexpr auto b = bitfilled::builder<watchdog::cmd>;
    WDT.CMD = b.compose(b.KEY(0xAAAA));
}

int main()
{
    configure(1000);
    print_written("CFG", WDT.CFG);
    configure_constant();
    print_written("CFG (constant)", WDT.CFG);
    refresh();
    print_written("CMD", WDT.CMD);
    return 0;
}
