// SPDX-License-Identifier: Apache-2.0
// Bit fields shared by an interrupt handler (or another thread) and the main loop: a write of a
// plain bit field also writes back the other bits of its integer, which loses what the interrupt
// handler wrote to them meanwhile. The fields of an atomic storage have named atomic operations,
// which change nothing but the field.
// The example calls the interrupt handler itself, so that it runs on a PC, with the same output
// every time.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

enum class link_state : std::uint8_t
{
    down,
    connecting,
    up,
};

// the fields are declared once, for the shared object and for its (plain) snapshot
template <typename STORAGE>
struct link_status_t : STORAGE
{
    BF_TEMPLATE_OWNER(link_status_t, STORAGE)
    BF_BITS(link_state, 0, 1) state;
    BF_BITS(bool, 2) overrun;
    BF_BITS(std::uint8_t, 8, 15) errors;
    BF_BITSET(bool, 1, 8, 16) events; // set by the interrupt handler, taken by the main loop
};
using link_status = link_status_t<bitfilled::host_integer<std::uint32_t>>;
using shared_link_status = link_status_t<bitfilled::atomic_storage<std::uint32_t>>;
static_assert(bitfilled::BitfieldOwner<shared_link_status>);

// more items than one word holds: each access is atomic, but not all of them together
struct buffer_pool : bitfilled::atomic_storage<std::uint32_t, 2>
{
    BF_OWNER(buffer_pool)
    BF_BITSET(bool, 1, 64, 0) used;
};

static shared_link_status radio{};
static buffer_pool pool{};

// claims a free buffer: only one of several concurrent callers gets the previous value `false`
static std::size_t claim_buffer()
{
    std::size_t index = 0;
    while ((index < pool.used.size()) and
           pool.used[index].exchange(true, std::memory_order_acquire))
    {
        ++index;
    }
    return index; // the number of buffers if none is free
}

static void receive_interrupt_handler(std::size_t channel, bool error)
{
    if (error)
    {
        radio.errors.fetch_add(1);
    }
    radio.events[channel].store(true, std::memory_order_release);
}

int main()
{
    radio.state.store(link_state::connecting);
    receive_interrupt_handler(3, false);
    receive_interrupt_handler(5, true);

    // takes all pending events at once, an event that is set from now on stays pending
    const auto events = radio.events.exchange(0, std::memory_order_acquire);
    std::printf("events: 0x%02x, then: 0x%02x\n", static_cast<unsigned>(events),
                static_cast<unsigned>(radio.events.load()));

    // changes several fields at once, calling the function again if any field changed meanwhile
    // (so it mustn't have side effects: here it only simulates the interrupt and counts the calls)
    int attempts = 0;
    radio.fetch_update<link_status>(
        [&attempts](link_status& s)
        {
            if (++attempts == 1)
            {
                receive_interrupt_handler(0, true); // in between
            }
            s.state = link_state::up;
            s.overrun = (s.errors > 1);
        });

    // a consistent view of all fields
    const auto now = radio.load<link_status>();
    std::printf("state: %d, errors: %u, overrun: %d, events: 0x%02x, attempts: %d\n",
                static_cast<int>(bitfilled::value_of(now.state)), unsigned{now.errors},
                static_cast<bool>(now.overrun), static_cast<unsigned>(now.events), attempts);

    // writes all fields at once, from a value made by the builder of the plain type
    constexpr auto b = bitfilled::builder<link_status>;
    radio.store(b.construct(b.state(link_state::down), b.events(7, true)));
    std::printf("word: 0x%08x\n", static_cast<unsigned>(radio.load<link_status>()));

    for (std::size_t i = 0; i < 40; ++i)
    {
        claim_buffer();
    }
    pool.used[33].store(false, std::memory_order_release);
    const auto first = claim_buffer();
    const auto second = claim_buffer();
    std::printf("claimed buffers: %u, %u\n", static_cast<unsigned>(first),
                static_cast<unsigned>(second));
    return 0;
}
