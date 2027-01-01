// QEMU test of atomic bit field storage (bitfilled::atomic_storage), shared by an interrupt handler
// and the main loop: both write fields of the same words, and no write may be lost.
//
// Compiled twice: for Cortex-M4, whose std::atomic uses exclusive accesses, and for Cortex-M0+,
// which has none, so the ATOMIC parameter is replaced by a type that masks the interrupts. The
// latter also runs on the emulated Cortex-M4 (ARMv7E-M executes ARMv6-M code). It wouldn't link
// with std::atomic, as the toolchain has no library functions for its read-modify-write operations.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include "bitfilled.hpp"

namespace
{
#ifdef __ARM_ARCH_6M__
// the word type of docs/users-guide/atomic-storage.md, keep them in sync
template <typename T>
class irq_masked
{
    std::atomic<T> value_{}; // only its load and store, which are single instructions

    // masks the interrupts during its lifetime, unless they were already masked
    struct irq_lock
    {
        std::uint32_t primask;
        irq_lock() { asm volatile("mrs %0, primask\n cpsid i" : "=r"(primask) : : "memory"); }
        ~irq_lock() { asm volatile("msr primask, %0" : : "r"(primask) : "memory"); }
        irq_lock(const irq_lock&) = delete;
        irq_lock& operator=(const irq_lock&) = delete;
    };
    // writes the result of change(value), and returns the previous value
    template <typename FN>
    T modify(FN change)
    {
        const irq_lock lock;
        const T old = value_.load(std::memory_order_relaxed);
        value_.store(change(old), std::memory_order_relaxed);
        return old;
    }

  public:
    T load(std::memory_order order) const { return value_.load(order); }
    void store(T desired, std::memory_order order) { value_.store(desired, order); }
    T exchange(T desired, std::memory_order)
    {
        return modify([=](T) { return desired; });
    }
    T fetch_or(T bits, std::memory_order)
    {
        return modify([=](T old) { return T(old | bits); });
    }
    T fetch_and(T bits, std::memory_order)
    {
        return modify([=](T old) { return T(old & bits); });
    }
    bool compare_exchange_weak(T& expected, T desired, std::memory_order, std::memory_order)
    {
        const T old = modify([&](T current) { return (current == expected) ? desired : current; });
        const bool exchanged = (old == expected);
        expected = old;
        return exchanged;
    }
};
template <typename WORD, std::size_t COUNT = 1>
using atomic_words = bitfilled::atomic_storage<WORD, COUNT, irq_masked>;
#else
template <typename WORD, std::size_t COUNT = 1>
using atomic_words = bitfilled::atomic_storage<WORD, COUNT>;
#endif

template <typename bf_ops>
struct channel
{
    BF_GROUP(channel);
    BF_BITS(bool, 0) enable;
    BF_BITS(std::uint8_t, 1, 3) level;
};

// one word, with a snapshot type
template <typename STORAGE>
struct status_t : STORAGE
{
    BF_TEMPLATE_OWNER(status_t, STORAGE)
    BF_BITS(std::uint8_t, 0, 7) irq_count;
    BF_BITS(std::uint8_t, 8, 15) main_count;
    BF_BITSET(bool, 1, 8, 16) events;
};
using status = status_t<bitfilled::host_integer<std::uint32_t>>;

struct shared_state : atomic_words<std::uint32_t, 3>
{
    BF_OWNER(shared_state)
    BF_GROUPS(channel, 16, 4) channels; // words 0 and 1
    BF_BITSET(bool, 1, 64, 0) slots;    // the same bits
    BF_BITS(std::uint32_t, 64, 95) total;
};

status_t<atomic_words<std::uint32_t>> shared{};
shared_state state{};
std::atomic<std::uint32_t> ticks{0};

// the main loop writes the even channels, the interrupt handler the odd ones
constexpr std::size_t MAIN_CHANNEL = 8;
constexpr std::size_t IRQ_CHANNEL = 9;

volatile std::uint32_t& raw(std::uintptr_t address)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
    return *reinterpret_cast<volatile std::uint32_t*>(address);
}
constexpr std::uintptr_t SYST_CSR = 0xE000'E010;
constexpr std::uintptr_t SYST_RVR = 0xE000'E014;
constexpr std::uintptr_t SYST_CVR = 0xE000'E018;

int failures{};
void check(bool condition, const char* expression)
{
    if (!condition)
    {
        std::printf("FAIL: %s\n", expression);
        ++failures;
    }
}
#define CHECK(EXPRESSION) check((EXPRESSION), #EXPRESSION)

/// @brief  Waits until the interrupt handler has run.
void wait_tick()
{
    const std::uint32_t start = ticks.load();
    for (std::uint32_t i = 0; i < 100'000'000; ++i)
    {
        if (ticks.load() != start)
        {
            return;
        }
    }
    CHECK(!"the interrupt handler runs");
}
} // namespace

// the exception handler in the vector table (startup.cpp)
extern "C" void systick_handler()
{
    const std::uint32_t tick = ticks.load(std::memory_order_relaxed) + 1;
    ticks.store(tick, std::memory_order_relaxed); // the only writer
    shared.irq_count.fetch_add(1);
    shared.events[1].store(true);
    state.channels[IRQ_CHANNEL].enable.store((tick % 2) != 0);
    state.channels[IRQ_CHANNEL].level.store(static_cast<std::uint8_t>(tick % 8));
    state.total.fetch_add(1);
}

int main()
{
    raw(SYST_RVR) = 999; // an interrupt every 1000 cycles
    raw(SYST_CVR) = 0;
    raw(SYST_CSR) = 7; // enable, interrupt, processor clock

    // the interrupt handler preempts writes of the other fields of its words at any point
    std::uint32_t rounds = 0;
    std::uint32_t lost = 0;
    while (ticks.load() < 2000)
    {
        ++rounds;
        const bool enable = (rounds % 2) != 0;
        const auto level = static_cast<std::uint8_t>(rounds % 8);
        state.channels[MAIN_CHANNEL].enable.store(enable);
        state.channels[MAIN_CHANNEL].level.store(level);
        shared.main_count.fetch_add(1);
        state.total.fetch_add(1);
        lost += (state.channels[MAIN_CHANNEL].enable.load() == enable) ? 0U : 1U;
        lost += (state.channels[MAIN_CHANNEL].level.load() == level) ? 0U : 1U;
        lost += (shared.main_count.load() == static_cast<std::uint8_t>(rounds)) ? 0U : 1U;
    }
    CHECK(lost == 0);

    // an update of several fields, which the interrupt handler always preempts the first time
    int calls = 0;
    shared.events.store(0);
    const auto previous = shared.fetch_update<status>(
        [&](status& s)
        {
            if (++calls == 1)
            {
                wait_tick();
            }
            s.main_count = static_cast<std::uint8_t>(rounds + 1);
            s.events[0] = true;
        });
    CHECK(calls >= 2);
    CHECK(previous.events[1]);                  // the handler's write is in the snapshot
    CHECK((shared.events.load() & 0x3) == 0x3); // and kept

    raw(SYST_CSR) = 0;
    const std::uint32_t tick = ticks.load();
    CHECK(shared.irq_count.load() == static_cast<std::uint8_t>(tick));
    CHECK(shared.main_count.load() == static_cast<std::uint8_t>(rounds + 1));
    CHECK(state.channels[IRQ_CHANNEL].enable.load() == ((tick % 2) != 0));
    CHECK(state.channels[IRQ_CHANNEL].level.load() == tick % 8);
    CHECK(state.total.load() == rounds + tick);

    // the control: a separate load and store lose the interrupt handler's write between them
    raw(SYST_CSR) = 7;
    wait_tick();
    shared.events.store(0);
    auto copy = shared.load<status>();
    copy.events[1] = false;
    wait_tick();
    raw(SYST_CSR) = 0;
    CHECK(shared.events[1].load());
    shared.store(copy);
    CHECK(!shared.events[1].load());

    std::printf("%s: %d failure(s), %lu rounds, %lu interrupts\n",
                (failures == 0) ? "PASS" : "FAIL", failures, static_cast<unsigned long>(rounds),
                static_cast<unsigned long>(tick));
    return (failures == 0) ? 0 : 1;
}
