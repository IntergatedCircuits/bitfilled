// Minimal startup of the QEMU test firmware (mps2-an386, Cortex-M4):
// the vector table, the C/C++ runtime initialization, and the semihosting exit.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C"
{
    // linker script symbols
    extern std::uint32_t __stack_top;
    extern std::uint32_t __bss_start__;
    extern std::uint32_t __bss_end__;

    // newlib
    void __libc_init_array();
    // libgloss rdimon: opens the semihosting stdin, stdout and stderr
    void initialise_monitor_handles();

    // __libc_init_array calls these, they would come from crti.o, which isn't linked
    // (-nostartfiles)
    void _init() {}
    void _fini() {}

    int main();

    [[noreturn]] void reset_handler()
    {
        // QEMU loads .data from the ELF, but .bss isn't part of the image
        std::memset(&__bss_start__, 0,
                    static_cast<std::size_t>(reinterpret_cast<char*>(&__bss_end__) -
                                             reinterpret_cast<char*>(&__bss_start__)));
        initialise_monitor_handles();
        __libc_init_array();
        std::exit(main());
    }

    [[noreturn]] void fault_handler()
    {
        std::uint32_t ipsr{};
        asm volatile("mrs %0, ipsr" : "=r"(ipsr));
        std::printf("FAIL: unexpected exception %lu\n", static_cast<unsigned long>(ipsr));
        std::exit(2);
    }

    // defined by the firmware that enables the SysTick interrupt (atomic.cpp)
    [[gnu::weak]] void systick_handler()
    {
        fault_handler();
    }
}

using vector = void (*)();

// initial stack pointer, then the exception handlers (only the system exceptions:
// the tests don't enable device interrupts)
[[gnu::section(".vectors"), gnu::used]] const vector vector_table[16] = {
    reinterpret_cast<vector>(&__stack_top),
    reset_handler,
    fault_handler, // NMI
    fault_handler, // HardFault
    fault_handler, // MemManage
    fault_handler, // BusFault
    fault_handler, // UsageFault
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    fault_handler, // SVCall
    fault_handler, // DebugMonitor
    nullptr,
    fault_handler, // PendSV
    systick_handler,
};
