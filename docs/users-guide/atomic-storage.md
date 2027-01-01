# Atomic storage

A field write reads the storage, changes the field's bits and writes the storage back. If two threads,
or a thread and an interrupt handler, write different fields of one integer at the same time, one of
the writes can be lost. The fields of an `atomic_storage` (`bitfilled/atomic_storage.hpp`) have
**named atomic operations** instead, which change nothing but the field:

```cpp
struct shared_state : bitfilled::atomic_storage<std::uint32_t, 3>
{
    BF_OWNER(shared_state)
    BF_BITS(bool, 0) ready;
    BF_BITS(mode_e, 1, 3) mode;
    BF_BITS(std::uint8_t, 8, 15) count;
    BF_BITSET(bool, 1, 64, 32) slots; // items in two words
};
shared_state shared{};

shared.ready.store(true);                              // the other fields are untouched
shared.mode.store(mode_e::run, std::memory_order_release);
shared.count.fetch_add(1);                             // wraps within the field
bool taken = shared.slots[40].exchange(true);          // one item, returns its previous value
if (shared.ready.load() and not taken) { /* ... */ }
```

The operators of other fields are missing: `shared.ready = true;` and `if (shared.ready)` don't
compile. So each atomic access is visible, and `count = count + 1`, which is two of them, can't be
written by mistake.

Not available on MSVC.

## Storage

`atomic_storage<WORD, COUNT>` is an array of `COUNT` atomic words (1 by default) of the unsigned integer
`WORD`. Bit `b` is bit `b % W` of word `b / W`, where `W` is the width of `WORD`.

- **A field can't cross words**, nor can an item of a set, or a field of a group array in any of its
  elements. The declaration is a compile error (`BitRangeInOneWord`, `ItemsInOneWord`), for a group
  where an element is accessed. A set or a group array as a whole may span words.
- **Consistency ends at the word.** Fields in different words can't be read or written together, so put
  those that belong together in one word.
- Use a `WORD` that is lock-free on the target (`std::atomic<WORD>::is_always_lock_free`), usually
  `std::uint32_t`. Other atomics use a lock or library functions, which an interrupt handler can't.
- The owner is zero-initialized, also before any dynamic initialization, and can't be copied, like
  `std::atomic`.

## Field operations

They're available for fields, the items of [sets](fields.md), and the fields of
[views and group arrays](groups-and-views.md) (`shared.channel[i].enable.store(true)`):

| Operation | Available for |
|---|---|
| `load()` | readable fields, also of `const` owners |
| `store(value)` | writeable fields |
| `exchange(value)` | read-write fields; returns the previous value |
| `compare_exchange(expected, value)` | read-write fields; returns whether `value` was written, otherwise `expected` receives the field's value |
| `fetch_add(value)`, `fetch_sub(value)` | read-write fields of integers other than `bool`; wrap within the field, and return the previous value |

- Each operation takes a `std::memory_order` as its last argument, `std::memory_order_seq_cst` by
  default. It has the meaning that it has for `std::atomic`.
- `compare_exchange` compares the field only: it doesn't fail because other bits have changed, nor
  spuriously. A failed one uses the load part of the given order.
- A write of a single bit is one `fetch_or` or `fetch_and`, that of a field as wide as the word one
  `exchange`. Any other write is a compare-exchange loop, which repeats if the word has changed
  meanwhile. It's lock-free, but not wait-free.
- An indexed item is a reference to its word, and can be named: `auto slot = shared.slots[i];`. The
  index is checked with `BITFILLED_ASSERT`.
- A field with fewer rights is declared with the register macros:
  `BF_MMREGBITS(bool, r, 4) read_only;`.

A **whole set** that lies in one word also has `load()`, `store(items)` and `exchange(items)`, with the
items as an integer. `events.exchange(0)` takes all pending events at once, without losing one that is
set meanwhile.

## Several fields at once

Two `load()` calls can see different states of the word. A consistent view of several fields is a
**snapshot**: a plain owner with the same fields, which a template of the storage declares only once:

```cpp
template <typename STORAGE>
struct status_t : STORAGE
{
    BF_TEMPLATE_OWNER(status_t, STORAGE)
    BF_BITS(bool, 0) ready;
    BF_BITS(mode_e, 1, 3) mode;
    BF_BITS(std::uint8_t, 8, 15) count;
};
using status        = status_t<bitfilled::host_integer<std::uint32_t>>;
using shared_status = status_t<bitfilled::atomic_storage<std::uint32_t>>;

shared_status shared{};

status now = shared.load<status>();
if (now.ready and (now.mode == mode_e::run)) { /* ... */ }

shared.fetch_update<status>([](status& s) {
    s.mode = mode_e::run;
    s.count = 0;
});

constexpr auto b = bitfilled::builder<status>;
shared.store(b.construct(b.ready(true), b.mode(mode_e::run)));
```

| Operation | Effect |
|---|---|
| `load<PLAIN>()` | returns a snapshot |
| `store(plain)` | writes all fields, e.g. a value made by the [builder](builder.md) |
| `exchange(plain)` | the same, and returns the previous values |
| `fetch_update<PLAIN>(fn)` | calls `fn` with a snapshot to change, and stores it if no field has changed meanwhile, otherwise repeats with a new one; returns the previous values |

- They exist only for a storage of one word.
- `PLAIN` is an owner of a plain integer as wide as the word (the `SnapshotOwner` concept): a
  `host_integer`, signed or not, or a readable `mmreg` without write-action or zero-fill bits
  (`BF_MMREG_MODWRITE`), as writing a field of those changes other bits too. That its fields match
  those of the atomic owner isn't checked, which the template takes care of.
- `fn` takes its argument by (non-const) reference and returns nothing, others are rejected. It must
  not have side effects, as it may run several times.
- A field named `load`, `store`, `exchange` or `fetch_update` hides the function of the storage, which is
  still available as `shared.superclass::load<status>()`.

## Targets without atomic read-modify-write

ARMv6-M (Cortex-M0, M0+) only has atomic loads and stores. There `std::atomic` calls library functions
such as `__atomic_fetch_or_4`, which the bare-metal toolchain doesn't provide, so linking fails.

The third parameter of `atomic_storage` replaces `std::atomic`. It's a class template that is default
constructible to 0, and has these member functions with the signatures of `std::atomic`, which are
always called with explicit memory orders: `load`, `store`, `exchange`, `fetch_or`, `fetch_and`, and
`compare_exchange_weak` with two orders. The library uses nothing else of it.

On a single core, masking the interrupts around the read-modify-write makes it atomic:

```cpp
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
    T exchange(T desired, std::memory_order) { return modify([=](T) { return desired; }); }
    T fetch_or(T bits, std::memory_order) { return modify([=](T old) { return T(old | bits); }); }
    T fetch_and(T bits, std::memory_order) { return modify([=](T old) { return T(old & bits); }); }
    bool compare_exchange_weak(T& expected, T desired, std::memory_order, std::memory_order)
    {
        const T old = modify([&](T current) { return (current == expected) ? desired : current; });
        const bool exchanged = (old == expected);
        expected = old;
        return exchanged;
    }
};

struct shared_state : bitfilled::atomic_storage<std::uint32_t, 3, irq_masked> { /* ... */ };
```

It ignores the memory orders of the read-modify-write operations, as the compiler barriers of the
`asm` statements are all that a single core needs. It isn't atomic on several cores (e.g. the RP2040),
nor towards DMA, and code that runs unprivileged can't mask interrupts.

## Limitations

- **Registers** aren't covered: exclusive accesses to device memory aren't portable, and a repeated
  read may have side effects. For single bits, see [bit-band](operations.md#bit-banding).
- **Existing objects** aren't covered: the storage is atomic for its whole lifetime.
- **Byte order**: there's no atomic counterpart of `packed_integer` or `bytes`.
- **The builder** makes values of the plain owner, not of the atomic one.
- `volatile` objects have no operations; atomic ones don't need the qualifier.
- `field.store(field.load() + 1)` still compiles: it's two accesses, use `fetch_add`.

See [`example/atomic_storage.cpp`](../../example/atomic_storage.cpp).
