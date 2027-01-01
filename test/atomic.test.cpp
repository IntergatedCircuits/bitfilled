// atomic bit field storage (bitfilled::atomic_storage) and the named operations of its fields
#include <array>
#include <atomic>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <thread>
#include <vector>
#include "bitfilled.hpp"
#include "field_traits.hpp"
#include <boost/ut.hpp>
#include <type_traits>

using namespace bitfilled;
using namespace boost::ut;

namespace
{
enum class mode : std::uint8_t
{
    idle,
    run,
    stop,
};

template <typename bf_ops>
struct channel
{
    BF_GROUP(channel);
    BF_BITS(bool, 0) enable;
    BF_BITS(unsigned, 1, 3) level;
    BF_BITSET(std::uint8_t, 2, 2, 4) pairs;
};
template <typename bf_ops>
struct ready_view
{
    BF_GROUP(ready_view);
    BF_BITS(bool, 0) ready;
    BF_BITSET(bool, 1, 3, 1) mode_bits;
};

// one word: the fields are declared once for the atomic owner and its snapshot
template <typename STORAGE>
struct status_t : STORAGE
{
    BF_TEMPLATE_OWNER(status_t, STORAGE)
    BF_BITS(bool, 0) ready;
    BF_BITS(mode, 1, 3) state;
    BF_BITS(int, 4, 7) offset;
    BF_BITS(std::uint8_t, 8, 15) count;
    BF_BITSET(bool, 1, 8, 16) events;
    BF_MMREGBITS(bool, r, 24) read_only;
    BF_MMREGBITS(bool, w, 25) write_only;
    BF_MMREGBITSET(bool, r, 1, 4, 24) read_only_set;
    BF_VIEW(ready_view) view;
    BF_MMREGVIEW(ready_view, r) read_only_view;
};
using status = status_t<host_integer<std::uint32_t>>;
using shared_status = status_t<atomic_storage<std::uint32_t>>;

// several words
struct shared_state : atomic_storage<std::uint32_t, 4>
{
    BF_OWNER(shared_state)
    BF_BITSET(bool, 1, 64, 0) slots; // words 0 and 1
    BF_BITS(std::uint8_t, 64, 71) count;
    BF_BITS(std::int16_t, 72, 81) signed_count;
    BF_BITSET(std::uint8_t, 4, 4, 48) nibbles; // in one word
    BF_BITSET(bool, 1, 32, 48) straddling;     // the set crosses the words, its items don't
    BF_GROUPS(channel, 8, 8) channels;         // words 0 and 1
    BF_MMREGGROUPS(channel, r, 8, 8) monitors; // the same, read-only
    BF_BITS(std::uint32_t, 96, 127) whole;     // a whole word
};
static_assert(BitfieldOwner<atomic_storage<std::uint32_t>>);
static_assert(BitfieldOwner<shared_status>);
static_assert(BitfieldOwner<shared_state>);
static_assert(sizeof(shared_status) == 4);
static_assert(sizeof(shared_state) == 16);
static_assert(StatelessField<decltype(shared_state::count)>);
static_assert(StatelessField<decltype(shared_state::slots)>);
static_assert(StatelessField<decltype(shared_state::channels)>);

// the storage is constant initialized, so it can be used before the dynamic initialization
constinit shared_state global_state{};

// the operations locate the fields, and have no accessors (which would provide operators)
using state_ops = shared_state::bf_ops;
static_assert(FieldOps<state_ops>);
static_assert(WordOps<state_ops>);
static_assert(not WordOps<host_integer<std::uint32_t>::bf_ops>);
static_assert(
    not std::derived_from<state_ops, base::bitfield_ops<atomic_storage<std::uint32_t, 4>>>);
static_assert(LocatesField<state_ops, bitfield_props<0, 7>>);
static_assert(LocatesField<state_ops, const bitfield_props<64, 95>>);
static_assert(not LocatesField<state_ops, bitfield_props<31, 32>>);
static_assert(not LocatesField<state_ops, volatile bitfield_props<0, 7>>);
static_assert(not LocatesField<host_integer<std::uint32_t>::bf_ops, bitfield_props<0, 7>>);
static_assert(LocatesItems<state_ops, regbitfieldset_props<1, 64, 0, 1>>);
static_assert(LocatesItems<state_ops, const regbitfieldset_props<1, 64, 0, 1>>);
static_assert(
    not LocatesItems<host_integer<std::uint32_t>::bf_ops, regbitfieldset_props<1, 8, 0, 1>>);
static_assert(not ReadsField<state_ops, bool, 0, 0>);
static_assert(not WritesField<state_ops, bool, 0, 0>);
static_assert(not ReadsItems<state_ops, bool, 1, 8, 0>);
static_assert(not WritesItems<state_ops, bool, 1, 8, 0>);
static_assert(not ComposingOps<state_ops>);
static_assert(not WriteActionOps<state_ops>);

// ---------------------------------------------------------------------------------------------
// rejected definitions

// a field can't cross words, nor can the items of a set
static_assert(bitfilled_test::definable_field<std::uint8_t, state_ops, 24, 31>());
static_assert(bitfilled_test::definable_field<std::uint8_t, state_ops, 32, 39>());
static_assert(not bitfilled_test::definable_field<std::uint8_t, state_ops, 28, 35>());
static_assert(not bitfilled_test::definable_field<std::uint64_t, state_ops, 0, 63>());
static_assert(not bitfilled_test::definable_field<bool, state_ops, 128, 128>());
static_assert(bitfilled_test::definable_items<std::uint8_t, state_ops, 4, 32, 0>());
static_assert(bitfilled_test::definable_items<std::uint8_t, state_ops, 3, 10, 2>());
static_assert(not bitfilled_test::definable_items<std::uint8_t, state_ops, 3, 11, 0>());
static_assert(not bitfilled_test::definable_items<std::uint8_t, state_ops, 4, 16, 2>());
static_assert(not bitfilled_test::definable_items<bool, state_ops, 1, 129, 0>());
static_assert(not BitRangeInOneWord<state_ops, 28, 35>);
static_assert(not ItemsInOneWord<state_ops, 4, 16, 2>);
// other storage isn't accessed by words
static_assert(BitRangeInOneWord<bytes<8, std::endian::little>::bf_ops, 28, 35>);
static_assert(ItemsInOneWord<bytes<8, std::endian::little>::bf_ops, 4, 8, 2>);

// a field of a group can't cross words in any element
template <std::size_t COUNT, std::size_t STRIDE>
using element_ops = group_ops<state_ops, channel, access::rw, COUNT, STRIDE,
                              regbitfieldgroups<channel, state_ops, access::rw, COUNT, STRIDE>>;
static_assert(WordOps<element_ops<8, 8>>);
static_assert(not WordOps<group_ops<host_integer<std::uint32_t>::bf_ops, channel, access::rw, 2, 8,
                                    host_integer<std::uint32_t>>>);
static_assert(bitfilled_test::definable_field<std::uint8_t, element_ops<8, 8>, 0, 7>());
static_assert(not bitfilled_test::definable_field<std::uint8_t, element_ops<8, 8>, 1, 8>());
static_assert(bitfilled_test::definable_field<std::uint8_t, element_ops<5, 6>, 0, 5>());
static_assert(not bitfilled_test::definable_field<std::uint8_t, element_ops<6, 6>, 0, 5>());
static_assert(bitfilled_test::definable_items<std::uint8_t, element_ops<8, 8>, 2, 4, 0>());
static_assert(not bitfilled_test::definable_items<std::uint8_t, element_ops<8, 8>, 3, 3, 0>());

// the words are unsigned integers, and there is at least one
template <typename WORD, std::size_t COUNT>
concept valid_storage = requires { typename atomic_storage<WORD, COUNT>; };
static_assert(valid_storage<std::uint8_t, 1>);
static_assert(not valid_storage<std::uint32_t, 0>);
static_assert(not valid_storage<std::int32_t, 1>);
static_assert(not valid_storage<bool, 1>);

// ---------------------------------------------------------------------------------------------
// rejected accesses

template <typename F>
concept loads = requires(F& field) { field.load(); };
template <typename F, typename T = int>
concept stores = requires(F& field, T value) { field.store(static_cast<F::value_type>(value)); };
template <typename F>
concept exchanges = requires(F& field, std::remove_cv_t<F>::value_type value) {
    field.exchange(value);
    field.compare_exchange(value, value);
};
template <typename F>
concept counts = requires(F& field, std::remove_cv_t<F>::value_type value) {
    field.fetch_add(value);
    field.fetch_sub(value);
};

// operators, which hide that an access is atomic (or that two accesses aren't)
template <typename F>
concept has_operators = ReadableField<F> or WritableField<F>;
static_assert(not has_operators<BF_TEST_MEMBER_T(shared_status, count)>);
static_assert(not has_operators<BF_TEST_MEMBER_T(shared_status, view.ready)>);
static_assert(not has_operators<BF_TEST_MEMBER_T(shared_state, channels[0].enable)>);
static_assert(not ReadableItems<BF_TEST_MEMBER_T(shared_status, events)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(shared_status, events)>);
static_assert(not ReadableItems<BF_TEST_MEMBER_T(shared_state, channels[0].pairs)>);
static_assert(not WritableItems<BF_TEST_MEMBER_T(shared_state, channels[0].pairs)>);
static_assert(not BF_TEST_VALID(shared_status, self.count = 1));
static_assert(not BF_TEST_VALID(shared_status, self.count = std::uint8_t{1}));
static_assert(not BF_TEST_VALID(shared_status, static_cast<unsigned>(self.count)));
static_assert(not BF_TEST_VALID(shared_status, value_of(self.count)));
static_assert(not BF_TEST_VALID(shared_status, self.ready and self.events[0]));
static_assert(not BF_TEST_VALID(shared_status, self.ready ? 1 : 0));
static_assert(BF_TEST_VALID(shared_status, self.ready.load() and self.events[0].load()));
static_assert(not BF_TEST_VALID(shared_status, self.ready = self.view.ready));
static_assert(not BF_TEST_VALID(shared_status, self.ready = self.ready));
static_assert(not BF_TEST_VALID(shared_status, self.view = self.view));
static_assert(not BF_TEST_VALID(shared_status, self.events = self.events));
static_assert(not BF_TEST_VALID(shared_status, self.events = 1U));
static_assert(not BF_TEST_VALID(shared_status, static_cast<std::uint32_t>(self.events)));
static_assert(not BF_TEST_VALID(shared_status, self.events[0] = true));
static_assert(not BF_TEST_VALID(shared_status, self.events[0] = self.events[1]));
static_assert(not BF_TEST_VALID(shared_state, self.channels[0].enable = true));
static_assert(not BF_TEST_VALID(shared_state, static_cast<bool>(self.channels[0].enable)));
static_assert(not BF_TEST_VALID(shared_state, self.channels[0].pairs[0] = std::uint8_t{1}));

// access rights, and those of views and group arrays
using status_field = BF_TEST_MEMBER_T(shared_status, count);
static_assert(loads<status_field> and stores<status_field> and exchanges<status_field> and
              counts<status_field>);
using const_field = BF_TEST_MEMBER_T(const shared_status, count);
static_assert(loads<const_field>);
static_assert(not stores<const_field> and not exchanges<const_field> and not counts<const_field>);
using read_only_field = BF_TEST_MEMBER_T(shared_status, read_only);
static_assert(loads<read_only_field>);
static_assert(not stores<read_only_field> and not exchanges<read_only_field>);
using write_only_field = BF_TEST_MEMBER_T(shared_status, write_only);
static_assert(stores<write_only_field>);
static_assert(not loads<write_only_field> and not exchanges<write_only_field>);
using read_only_view_field = BF_TEST_MEMBER_T(shared_status, read_only_view.ready);
static_assert(loads<read_only_view_field> and not stores<read_only_view_field>);
static_assert(stores<BF_TEST_MEMBER_T(shared_status, view.ready)>);
static_assert(loads<BF_TEST_MEMBER_T(shared_state, monitors[0].enable)>);
static_assert(not stores<BF_TEST_MEMBER_T(shared_state, monitors[0].enable)>);
static_assert(not stores<BF_TEST_MEMBER_T(const shared_state, channels[0].enable)>);
static_assert(loads<BF_TEST_MEMBER_T(const shared_state, channels[0].enable)>);

// items, which indexing returns as a reference
static_assert(BF_TEST_VALID(shared_state, self.slots[0].exchange(true)));
static_assert(BF_TEST_VALID(const shared_state, self.slots[0].load()));
static_assert(not BF_TEST_VALID(const shared_state, self.slots[0].store(true)));
static_assert(not BF_TEST_VALID(const shared_state, self.channels[0].pairs[0].store(1)));
static_assert(BF_TEST_VALID(shared_state, self.channels[0].pairs[0].store(1)));
static_assert(BF_TEST_VALID(shared_state, self.monitors[0].pairs[0].load()));
static_assert(not BF_TEST_VALID(shared_state, self.monitors[0].pairs[0].store(1)));
static_assert(BF_TEST_VALID(shared_status, self.read_only_set[0].load()));
static_assert(not BF_TEST_VALID(shared_status, self.read_only_set[0].store(true)));
static_assert(not BF_TEST_VALID(shared_status, self.read_only_view.mode_bits[0].store(true)));

// only integers other than bool can be added to
static_assert(not counts<BF_TEST_MEMBER_T(shared_status, ready)>);
static_assert(not counts<BF_TEST_MEMBER_T(shared_status, state)>);
static_assert(not BF_TEST_VALID(shared_state, self.slots[0].fetch_add(true)));
static_assert(counts<BF_TEST_MEMBER_T(shared_status, offset)>);

// a volatile owner has no operations: atomic operations don't need it
static_assert(not loads<BF_TEST_MEMBER_T(volatile shared_status, count)>);
static_assert(not BF_TEST_VALID(volatile shared_state, self.slots[0]));

// the shared object can't be copied
static_assert(not std::is_copy_constructible_v<shared_status>);
static_assert(not std::is_move_constructible_v<shared_status>);
static_assert(not std::is_copy_assignable_v<shared_status>);
static_assert(not std::is_move_assignable_v<shared_state>);

// a plain owner has no named operations
static_assert(not loads<BF_TEST_MEMBER_T(status, count)>);
static_assert(not stores<BF_TEST_MEMBER_T(status, count)>);
static_assert(not exchanges<BF_TEST_MEMBER_T(status, count)>);
static_assert(not counts<BF_TEST_MEMBER_T(status, count)>);
static_assert(not BF_TEST_VALID(status, self.events.load()));
static_assert(not BF_TEST_VALID(status, self.events.exchange(0U)));
static_assert(not BF_TEST_VALID(status, self.events[0].load()));

// whole sets are only accessed at once if they are in one word
static_assert(BF_TEST_VALID(shared_state, self.nibbles.exchange(0U)));
static_assert(BF_TEST_VALID(const shared_state, self.nibbles.load()));
static_assert(not BF_TEST_VALID(const shared_state, self.nibbles.store(0U)));
static_assert(not BF_TEST_VALID(shared_state, self.slots.load()));
static_assert(not BF_TEST_VALID(shared_state, self.slots.exchange(0U)));
static_assert(not BF_TEST_VALID(shared_state, self.straddling.load()));
static_assert(not BF_TEST_VALID(shared_state, self.straddling.store(0U)));
static_assert(not BF_TEST_VALID(shared_state, self.straddling.exchange(0U)));
static_assert(not BF_TEST_VALID(shared_status, self.read_only_set.store(0U)));
static_assert(BF_TEST_VALID(shared_status, self.read_only_set.load()));

// ---------------------------------------------------------------------------------------------
// snapshots

template <typename TPlain, typename TShared>
concept snapshot_of = requires(TShared& shared, const TPlain& plain) {
    shared.template load<TPlain>();
    shared.store(plain);
    shared.exchange(plain);
    shared.template fetch_update<TPlain>([](TPlain&) {});
};
struct signed_status : host_integer<std::int32_t>
{
    BF_COPY_SUPERCLASS(signed_status)
    BF_BITS(bool, 0) ready;
    BF_BITS(mode, 1, 3) state;
};
struct status_reg : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(status_reg)
    BF_MMREGBITS(bool, rw, 0) ready;
};
struct write_only_reg : BF_MMREG(std::uint32_t, w)
{
    BF_COPY_SUPERCLASS(write_only_reg)
};
// writing a field of these changes other bits too
struct one_to_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0xFF, 0)
{
    BF_COPY_SUPERCLASS(one_to_reg)
};
struct zero_to_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0, 0xFF)
{
    BF_COPY_SUPERCLASS(zero_to_reg)
};
struct zero_fill_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0, 0, 0xFF)
{
    BF_COPY_SUPERCLASS(zero_fill_reg)
};
struct no_action_reg : BF_MMREG_MODWRITE(std::uint32_t, rw, 0, 0)
{
    BF_COPY_SUPERCLASS(no_action_reg)
};
static_assert(snapshot_of<status, shared_status>);
static_assert(snapshot_of<signed_status, shared_status>);
static_assert(snapshot_of<status_reg, shared_status>);
static_assert(snapshot_of<no_action_reg, shared_status>);
static_assert(snapshot_of<host_integer<std::uint32_t>, shared_status>);
static_assert(not snapshot_of<status, shared_state>, "several words");
static_assert(not BF_TEST_VALID(shared_state, self.template load<status>()));
static_assert(not BF_TEST_VALID(shared_state, self.store(status{})));
static_assert(not BF_TEST_VALID(shared_state, self.exchange(status{})));
static_assert(not BF_TEST_VALID(const shared_status, self.store(status{})));
static_assert(BF_TEST_VALID(const shared_status, self.template load<status>()));
static_assert(not SnapshotOwner<host_integer<std::uint16_t>, std::uint32_t>);
static_assert(not SnapshotOwner<host_integer<std::uint64_t>, std::uint32_t>);
static_assert(not SnapshotOwner<host_integer<bool>, std::uint8_t>, "holds a single bit");
static_assert(not SnapshotOwner<shared_status, std::uint32_t>, "not a plain owner");
static_assert(not SnapshotOwner<std::uint32_t, std::uint32_t>, "not an owner");
static_assert(not SnapshotOwner<write_only_reg, std::uint32_t>, "can't be read");
static_assert(not SnapshotOwner<one_to_reg, std::uint32_t>, "write-1 action bits");
static_assert(not SnapshotOwner<zero_to_reg, std::uint32_t>, "write-0 action bits");
static_assert(not SnapshotOwner<zero_fill_reg, std::uint32_t>, "zero-fill bits");
static_assert(not SnapshotOwner<packed_integer<std::endian::big, 4>, std::uint32_t>,
              "other bit numbers");
static_assert(not SnapshotOwner<bytes<4, std::endian::little>, std::uint32_t>);
static_assert(not BF_TEST_VALID(shared_status, self.store(5U)));
// the update function changes its argument, so it takes it by reference, and returns nothing
// (Clang rejects any lambda within BF_TEST_VALID, so the functions are named here)
template <typename FN>
concept updates_status =
    requires(shared_status& shared, FN change) { shared.template fetch_update<status>(change); };
constexpr auto by_reference = [](status& s)
{
    s.count = 1U;
};
constexpr auto by_auto_reference = [](auto& s)
{
    s.count = 1U;
};
constexpr auto by_value = [](status s)
{
    s.count = 1U;
};
constexpr auto by_const_reference = [](const status&) {};
constexpr auto returning = [](status& s)
{
    return static_cast<bool>(s.ready);
};
static_assert(updates_status<decltype(by_reference)>);
static_assert(updates_status<decltype(by_auto_reference)>);
static_assert(not updates_status<decltype(by_value)>, "changes a copy");
static_assert(not updates_status<decltype(by_const_reference)>);
static_assert(not updates_status<decltype(returning)>);

// ---------------------------------------------------------------------------------------------
// owners

// an atomic word with nothing but the interface that atomic_storage documents
template <typename T>
class minimal_atomic
{
    std::atomic<T> value_{};

  public:
    T load(std::memory_order order) const { return value_.load(order); }
    void store(T desired, std::memory_order order) { value_.store(desired, order); }
    T exchange(T desired, std::memory_order order) { return value_.exchange(desired, order); }
    T fetch_or(T bits, std::memory_order order) { return value_.fetch_or(bits, order); }
    T fetch_and(T bits, std::memory_order order) { return value_.fetch_and(bits, order); }
    bool compare_exchange_weak(T& expected, T desired, std::memory_order success,
                               std::memory_order failure)
    {
        return value_.compare_exchange_weak(expected, desired, success, failure);
    }
};
using minimal_status = status_t<atomic_storage<std::uint32_t, 1, minimal_atomic>>;
static_assert(BitfieldOwner<minimal_status>);
static_assert(sizeof(minimal_status) == 4);

// fields named like the functions of the storage hide them
struct hiding_owner : atomic_storage<std::uint32_t>
{
    BF_COPY_SUPERCLASS(hiding_owner)
    BF_BITS(bool, 0) load;
    BF_BITS(bool, 1) store;
};
static_assert(BitfieldOwner<hiding_owner>);
static_assert(not std::is_copy_constructible_v<hiding_owner>);
static_assert(not std::is_copy_assignable_v<hiding_owner>);

// ---------------------------------------------------------------------------------------------

/// @return the value of the only word
template <typename TShared>
auto raw(const TShared& shared)
{
    using word_type = TShared::word_type;
    return static_cast<word_type>(shared.template load<host_integer<word_type>>());
}

// every operation of a field of any word type, next to fields whose bits are all ones or zeroes
template <typename WORD, typename T, std::size_t FIRST_BIT, std::size_t LAST_BIT>
struct field_owner : atomic_storage<WORD>
{
    BF_TEMPLATE_OWNER(field_owner, atomic_storage<WORD>)
    BF_BITS(T, FIRST_BIT, LAST_BIT) field;
};

template <typename WORD, typename T, std::size_t FIRST_BIT, std::size_t LAST_BIT>
void test_field()
{
    constexpr std::size_t size = 1 + LAST_BIT - FIRST_BIT;
    using props = bitfield_props<0, size - 1>;
    constexpr auto ones = std::numeric_limits<WORD>::max();
    constexpr auto low_mask = static_cast<WORD>(ones >> (value_bits<WORD> - size));
    constexpr auto field_mask = static_cast<WORD>(low_mask << FIRST_BIT);
    constexpr auto others_mask = static_cast<WORD>(ones ^ field_mask);

    // the value that a plain owner reads from the same bits
    const auto value_of_bits = [](WORD bits)
    {
        return props::sign_extend(static_cast<T>(bits & low_mask));
    };
    for (const WORD others : {WORD{}, others_mask})
    {
        for (const WORD bits : {WORD{}, WORD{1}, static_cast<WORD>(low_mask >> 1U), low_mask})
        {
            const T value = value_of_bits(bits);
            const T inverse = value_of_bits(static_cast<WORD>(~static_cast<std::uint64_t>(bits)));
            const auto word_of = [&](WORD field_bits)
            {
                return static_cast<WORD>(others | ((field_bits & low_mask) << FIRST_BIT));
            };

            field_owner<WORD, T, FIRST_BIT, LAST_BIT> shared{};
            shared.store(
                host_integer<WORD>(word_of(static_cast<WORD>(~static_cast<std::uint64_t>(bits)))));
            expect(that % (shared.field.load() == inverse));
            shared.field.store(value);
            expect(that % raw(shared) == word_of(bits));
            expect(that % (shared.field.load() == value));

            expect(that % (shared.field.exchange(inverse) == value));
            expect(that % (shared.field.load() == inverse));

            T expected = value;
            expect(not shared.field.compare_exchange(expected, value));
            expect(that % (expected == inverse));
            expect(that % (shared.field.load() == inverse));
            expect(shared.field.compare_exchange(expected, value));
            expect(that % raw(shared) == word_of(bits));

            if constexpr (std::integral<T> and not std::same_as<T, bool>)
            {
                // wraps within the field, the neighbours never change
                expect(that % (shared.field.fetch_add(T{1}) == value));
                expect(that % raw(shared) == word_of(static_cast<WORD>(bits + 1U)));
                expect(that % (shared.field.fetch_sub(T{1}) ==
                               value_of_bits(static_cast<WORD>(bits + 1U))));
                expect(that % raw(shared) == word_of(bits));
                expect(that % (shared.field.fetch_sub(T{1}) == value));
                expect(that % raw(shared) == word_of(static_cast<WORD>(bits - 1U)));
                expect(that % (shared.field.fetch_add(std::numeric_limits<T>::max()) ==
                               value_of_bits(static_cast<WORD>(bits - 1U))));
            }
        }
    }
}

template <typename WORD>
void test_word()
{
    constexpr std::size_t top = value_bits<WORD> - 1;
    using signed_word = std::make_signed_t<WORD>;
    test_field<WORD, bool, 0, 0>();
    test_field<WORD, bool, top, top>();
    test_field<WORD, int, 3, 3>();
    test_field<WORD, mode, 1, 3>();
    test_field<WORD, mode, top - 2, top>();
    test_field<WORD, std::uint8_t, 1, 6>();
    test_field<WORD, std::int8_t, top - 4, top>();
    test_field<WORD, std::int64_t, 2, top>();
    test_field<WORD, std::uint64_t, 0, top - 1>();
    test_field<WORD, WORD, 0, top>();
    test_field<WORD, signed_word, 0, top>();
}

const suite<"atomic_storage"> atomic_suite = []
{
    "field operations of each word type"_test = []
    {
        test_word<std::uint8_t>();
        test_word<std::uint16_t>();
        test_word<std::uint32_t>();
        test_word<std::uint64_t>();
    };

    "fields of one word"_test = []
    {
        shared_status shared{};
        shared.ready.store(true);
        shared.state.store(mode::stop, std::memory_order_release);
        shared.offset.store(-3);
        shared.write_only.store(true);
        expect(that % raw(shared) == 0x0200'00D5U);
        expect(that % shared.offset.load(std::memory_order_acquire) == -3);
        expect(shared.state.load() == mode::stop);
        expect(that % shared.read_only.load() == false);

        // wraps without changing the neighbours
        shared.count.store(255);
        expect(that % shared.count.fetch_add(1) == 255);
        expect(that % raw(shared) == 0x0200'00D5U);
        expect(that % shared.count.fetch_sub(1) == 0);
        expect(that % raw(shared) == 0x0200'FFD5U);
        expect(that % shared.offset.fetch_sub(6) == -3);
        expect(that % shared.offset.load() == 7);
        expect(that % shared.count.load() == 255);

        const auto& reader = shared;
        expect(that % reader.offset.load() == 7);
    };

    "memory orders"_test = []
    {
        // the orders of the loads that a write consists of are derived from it
        static_assert(bitfilled::detail::load_order(std::memory_order_acq_rel) ==
                      std::memory_order_acquire);
        static_assert(bitfilled::detail::load_order(std::memory_order_release) ==
                      std::memory_order_relaxed);
        static_assert(bitfilled::detail::load_order(std::memory_order_acquire) ==
                      std::memory_order_acquire);
        static_assert(bitfilled::detail::load_order(std::memory_order_relaxed) ==
                      std::memory_order_relaxed);
        static_assert(bitfilled::detail::load_order(std::memory_order_seq_cst) ==
                      std::memory_order_seq_cst);

        shared_status shared{};
        std::uint8_t count = 0;
        for (const auto order :
             {std::memory_order_relaxed, std::memory_order_acquire, std::memory_order_release,
              std::memory_order_acq_rel, std::memory_order_seq_cst})
        {
            expect(that % shared.ready.exchange(true, order) == false);
            expect(that % shared.ready.exchange(false, order) == true);
            shared.count.store(count, order);
            expect(shared.count.compare_exchange(count, std::uint8_t{9}, order));
            expect(that % shared.count.fetch_add(1, order) == 9);
            expect(that % shared.count.fetch_sub(8, order) == 10);
            shared.fetch_update<status>([](status& s) { s.count = 0; }, order);
            expect(that % shared.count.load() == 0);
        }
        shared.fetch_update<status>([](status& s) { s.count = 1; }, std::memory_order_release);
        shared.count.fetch_add(1, std::memory_order_acq_rel);
        std::uint8_t expected = 2;
        expect(shared.count.compare_exchange(expected, 3, std::memory_order_release));
        expected = 3;
        expect(shared.count.compare_exchange(expected, 4, std::memory_order_acq_rel));
        expect(that % shared.count.load(std::memory_order_relaxed) == 4);
    };

    "fields and sets in several words"_test = []
    {
        shared_state shared{};
        shared.slots[33].store(true);
        shared.slots[0].store(true);
        expect(that % shared.slots[33].load() == true);
        expect(that % shared.slots[1].load() == false);
        expect(that % shared.slots[33].exchange(true) == true);
        expect(that % shared.slots[63].exchange(true) == false);
        bool expected = true;
        expect(shared.slots[63].compare_exchange(expected, false));
        expect(that % shared.slots[63].load() == false);

        shared.count.store(0xAB);
        shared.signed_count.store(-512);
        expect(that % shared.signed_count.fetch_sub(1) == -512);
        expect(that % shared.signed_count.load() == 511);
        expect(that % shared.count.load() == 0xAB);
        shared.whole.store(0xFFFF'FFFF);
        expect(that % shared.whole.fetch_add(2) == 0xFFFF'FFFFU);
        expect(that % shared.whole.load() == 1U);

        // items of several bits, the whole set in one word, and a set across words
        shared.nibbles[2].store(0xF);
        expect(that % shared.nibbles[2].fetch_add(1) == 0xF);
        expect(that % shared.nibbles.load() == 0U);
        shared.nibbles.store(0x1234);
        expect(that % shared.nibbles[0].load() == 4);
        expect(that % shared.nibbles.exchange(0) == 0x1234U);
        expect(that % shared.slots[33].load() == true);
        shared.straddling[16].store(true);
        expect(that % shared.count.load() == 0xAB);
        shared.count.store(0);
        expect(that % shared.straddling[16].load() == false);

        // an item can be named, and copied like a reference
        auto slot = shared.slots[2];
        const auto copy = slot;
        copy.store(true);
        expect(that % slot.load() == true);
        const auto& reader = shared;
        expect(that % reader.slots[2].load() == true);

        global_state.slots[40].store(true);
        expect(that % global_state.slots[40].load() == true);
    };

    "whole sets"_test = []
    {
        shared_status shared{};
        shared.count.store(7);
        shared.events.store(0x81);
        expect(that % shared.events[7].load() == true);
        expect(that % shared.events.load() == 0x81U);
        expect(that % shared.events.exchange(0x100, std::memory_order_acquire) == 0x81U);
        expect(that % shared.events.load() == 0U);
        expect(that % raw(shared) == 0x0700U);
    };

    "views and group arrays"_test = []
    {
        shared_status shared{};
        shared.view.ready.store(true);
        shared.view.mode_bits[1].store(true);
        expect(that % shared.ready.load() == true);
        expect(shared.state.load() == mode::stop);
        expect(that % shared.view.mode_bits.exchange(1) == 2U);
        expect(shared.state.load() == mode::run);
        expect(that % shared.read_only_view.ready.load() == true);
        expect(that % shared.read_only_view.mode_bits[0].load() == true);
        expect(that % shared.read_only_view.mode_bits.load() == 1U);

        shared_state state{};
        const auto& reader = state;
        for (std::size_t i = 0; i < 8; ++i)
        {
            auto element = state.channels[i];
            element.enable.store(true);
            element.level.store(7);
            expect(that % element.level.fetch_add(2) == 7U);
            element.pairs[1].store(2);
            expect(that % element.pairs[1].fetch_sub(3) == 2);
            element.pairs[0].store(1);
            // enable, level 1, pairs {1, 3}
            for (std::size_t bit = 0; bit < 8; ++bit)
            {
                expect(that % state.slots[(8 * i) + bit].load() == (((0xD3U >> bit) & 1U) != 0));
            }
            expect(that % element.pairs.load() == 0xDU);
            expect(that % element.pairs.exchange(0x6) == 0xDU);
            expect(that % reader.channels[i].pairs[0].load() == 2);
            expect(that % reader.channels[i].pairs.load() == 0x6U);
            expect(that % reader.channels[i].level.load() == 1U);
            expect(that % state.monitors[i].pairs[1].load() == 1);
        }
        expect(that % state.count.load() == 0);
    };

    "snapshots"_test = []
    {
        shared_status shared{};
        shared.count.store(3);
        shared.offset.store(-1);
        const auto now = shared.load<status>();
        expect(that % value_of(now.count) == 3);
        expect(that % value_of(now.offset) == -1);

        constexpr auto b = builder<status>;
        shared.store(b.construct(b.ready(true), b.state(mode::run)), std::memory_order_release);
        expect(that % raw(shared) == 0x3U);
        const auto previous = shared.exchange(b.construct(b.count(9)));
        expect(that % value_of(previous.ready) == true);
        expect(value_of(previous.state) == mode::run);
        expect(that % raw(shared) == 0x900U);

        const auto before = shared.fetch_update<status>(
            [](status& s)
            {
                s.state = mode::stop;
                s.count = s.count + 1;
            });
        expect(that % value_of(before.count) == 9);
        expect(that % raw(shared) == 0xA04U);

        // owners of a signed integer, with the superclass constructors, and registers
        shared.store(signed_status{-1});
        expect(that % raw(shared) == 0xFFFF'FFFFU);
        const auto as_signed = shared.load<signed_status>();
        expect(that % static_cast<std::int32_t>(as_signed) == -1);
        expect(value_of(as_signed.state) == static_cast<mode>(7));
        shared.fetch_update<status_reg>([](status_reg& s) { s.ready = false; });
        expect(that % raw(shared) == 0xFFFF'FFFEU);

        // of a word narrower than int
        atomic_storage<std::uint8_t> byte{};
        byte.store(host_integer<std::int8_t>{-2});
        expect(that % raw(byte) == 0xFE);
        expect(that % static_cast<int>(byte.load<host_integer<std::int8_t>>()) == -2);
    };

    "replaced atomic word"_test = []
    {
        minimal_status shared{};
        shared.ready.store(true);
        shared.ready.store(false);
        shared.state.store(mode::run);
        expect(that % shared.count.fetch_sub(1) == 0);
        expect(that % shared.events.exchange(0xFF) == 0U);
        shared.store(shared.load<status>());
        shared.exchange(status{});
        shared.fetch_update<status>([](status& s) { s.offset = -8; });
        expect(that % raw(shared) == 0x80U);
        expect(that % shared.offset.load() == -8);
    };

    "hidden storage functions"_test = []
    {
        hiding_owner shared{};
        shared.load.store(true);
        using word = host_integer<std::uint32_t>;
        expect(that % static_cast<std::uint32_t>(shared.superclass::load<word>()) == 1U);
        shared.superclass::store(word{2});
        expect(that % shared.store.load() == true);
        expect(that % shared.load.load() == false);
    };

    "retried updates"_test = []
    {
        // another field changes between the snapshot and its store
        shared_status shared{};
        unsigned calls = 0;
        const auto before = shared.fetch_update<status>(
            [&](status& s)
            {
                if (calls++ == 0)
                {
                    shared.events[1].store(true);
                }
                s.count = s.count + 1;
            });
        expect(that % calls == 2U);
        expect(that % before.events[1] == true);
        expect(that % raw(shared) == 0x0002'0100U);
    };

    "threads"_test = []
    {
        constexpr unsigned thread_count = 4;
        constexpr unsigned rounds = 20'000;
        shared_state state{};
        shared_status shared{};
        std::atomic<unsigned> lost{0};

        const auto run = [&](unsigned id)
        {
            for (unsigned i = 0; i < rounds; ++i)
            {
                // the fields that only this thread writes keep their value
                const bool bit = (i % 2) != 0;
                const auto level = i % 8;
                const auto pair = static_cast<std::uint8_t>(i % 4);
                state.slots[28 + (8 * id)].store(bit); // the unused bits of channel 3 to 6
                state.channels[id].level.store(level);
                state.channels[id].pairs[1].store(pair);
                shared.events[id].store(bit);
                lost += (state.channels[id].level.load() != level) ? 1U : 0U;
                lost += (state.channels[id].pairs[1].load() != pair) ? 1U : 0U;
                lost += (shared.events[id].load() != bit) ? 1U : 0U;
                // the fields that all threads increment
                state.count.fetch_add(1);
                state.whole.fetch_add(1, std::memory_order_relaxed);
                shared.count.fetch_sub(1);
                shared.fetch_update<status>([](status& s) { s.offset = s.offset + 1; });
                std::uint8_t expected = 0;
                while (not state.nibbles[3].compare_exchange(
                    expected, static_cast<std::uint8_t>(expected ^ 1U)))
                {
                }
            }
        };
        std::vector<std::thread> threads;
        for (unsigned id = 0; id < thread_count; ++id)
        {
            threads.emplace_back(run, id);
        }
        for (auto& thread : threads)
        {
            thread.join();
        }

        constexpr auto total = thread_count * rounds;
        expect(that % lost.load() == 0U);
        expect(that % state.whole.load() == total);
        expect(that % state.count.load() == static_cast<std::uint8_t>(total));
        expect(that % shared.count.load() == static_cast<std::uint8_t>(0U - total));
        expect(that % shared.offset.load() == 0); // total is a multiple of 16
        static_assert(total % 16 == 0);
        expect(that % state.nibbles[3].load() == 0); // toggled an even number of times
    };
};
} // namespace
