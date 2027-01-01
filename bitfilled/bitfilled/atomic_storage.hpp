// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
#include "bitfilled/atomic_field.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/group.hpp" // IWYU pragma: keep (the field types of the macros)
#include "bitfilled/macros.hpp"
#include "bitfilled/size.hpp"
#include <type_traits>

// On MSVC bit fields are `__declspec(property)` accessors, which have no member functions.
#ifndef _MSC_VER

namespace bitfilled
{
/// @brief  The bit field operations of @ref atomic_storage. They only locate the fields in the
///         atomic words, the named atomic operations are those of @ref atomic_field.
/// @details They are deliberately not derived from @ref base, and have none of its accessors
///          (`get_field`, `set_item`, ...): these load and store the storage in two separate
///          accesses, and would provide the fields' operators, which hide that in an expression.
/// @tparam TStorage: the atomic storage type
template <typename TStorage>
struct atomic_ops
{
    using int_type = TStorage::word_type;
    static constexpr std::size_t storage_bits() { return TStorage::size() * word_bits; }
    /// @return whether one word holds the bits first_bit to last_bit: a field can't be larger,
    ///         as the words are accessed one at a time
    static constexpr bool in_one_word(std::size_t first_bit, std::size_t last_bit)
    {
        return (first_bit / word_bits) == (last_bit / word_bits);
    }

  private:
    static constexpr std::size_t word_bits = value_bits<int_type>;

    /// @return the location of the storage bit in its word (const if the descriptor is)
    template <typename TProps>
    static BITFILLED_ALWAYS_INLINE auto location(TProps& props, std::size_t bit)
    {
        auto& words = detail::descriptor_owner<TStorage>(props).words_;
        using atomic_type = std::remove_reference_t<decltype(words[0])>;
        return atomic_location<int_type, atomic_type>{
            .word = words[bit / word_bits],
            .shift = bit % word_bits,
        };
    }

  public:
    /// @return the location of a field, or of a bit field set that lies in one word
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static auto locate(bitfield_props<FIRST_BIT, LAST_BIT>& bf)
        requires BitRangeInOneWord<atomic_ops, FIRST_BIT, LAST_BIT>
    {
        return location(bf, FIRST_BIT);
    }
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static auto locate(const bitfield_props<FIRST_BIT, LAST_BIT>& bf)
        requires BitRangeInOneWord<atomic_ops, FIRST_BIT, LAST_BIT>
    {
        return location(bf, FIRST_BIT);
    }

    /// @return the location of an item of a bit field set
    /// @details No item of a set crosses the words, which is checked where the set is declared
    ///          (@ref ItemsInOneWord). It can't be checked here: @ref group_ops locates the items
    ///          of its sets among all bit positions that they may occupy in any element.
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
    static BITFILLED_ALWAYS_INLINE auto
    locate(regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>& bf, std::size_t index)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        props::check_index(index);
        return location(bf, props::offset(index));
    }
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
    static BITFILLED_ALWAYS_INLINE auto
    locate(const regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>& bf, std::size_t index)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        props::check_index(index);
        return location(bf, props::offset(index));
    }
};

/// @brief  atomic_storage holds bit fields that several threads, or a thread and an interrupt
///         handler, access without further guards: an array of COUNT atomic words, where bit `b` is
///         bit `b % W` of word `b / W`, with words of W bits.
/// @details The fields of its owners have named atomic operations (`load()`, `store()`,
///          `exchange()`, ..., see @ref atomic_field) instead of operators, so that each atomic
///          access is visible in the code:
/// @code
///         struct shared_state : bitfilled::atomic_storage<std::uint32_t, 3>
///         {
///             BF_OWNER(shared_state)
///             BF_BITS(bool, 0) ready;
///             BF_BITS(std::uint8_t, 8, 15) count;
///             BF_BITSET(bool, 1, 64, 32) slots; // items in two words
///         };
///         shared.ready.store(true);
///         shared.count.fetch_add(1);
///         bool taken = shared.slots[40].exchange(true);
/// @endcode
///          The words are accessed one at a time: a field, or an item of a bit field set, can't
///          cross them, and fields in different words can't be read or written together. A storage
///          of one word is also read and written as a whole, through a plain owner with the same
///          fields (@ref SnapshotOwner), usually another instance of the same owner template.
///          Like `std::atomic`, it can't be copied.
/// @tparam WORD: the unsigned integer that each atomic word holds
/// @tparam COUNT: the number of words
/// @tparam ATOMIC: the class template of the atomic words, for targets where `std::atomic` isn't
///         available. `ATOMIC<WORD>` is default constructible to 0, and has these member functions
///         of `std::atomic<WORD>`, called with explicit memory orders (compare_exchange_weak with
///         both): `load`, `store`, `exchange`, `fetch_or`, `fetch_and`, `compare_exchange_weak`.
template <std::unsigned_integral WORD, std::size_t COUNT = 1,
          template <typename> class ATOMIC = std::atomic>
    requires((not std::same_as<WORD, bool>) and (COUNT > 0))
struct atomic_storage
{
    using superclass = atomic_storage;
    using word_type = WORD;
    using bf_ops = atomic_ops<atomic_storage>;

    constexpr atomic_storage() = default;
    atomic_storage(const atomic_storage&) = delete;
    atomic_storage(atomic_storage&&) = delete;
    atomic_storage& operator=(const atomic_storage&) = delete;
    atomic_storage& operator=(atomic_storage&&) = delete;
    ~atomic_storage() = default;

    /// @return the number of words
    static constexpr std::size_t size() { return COUNT; }

    /// @brief  Reads all fields at one point in time.
    /// @tparam TPlain: the plain owner to return, with the same fields
    template <SnapshotOwner<WORD> TPlain>
    [[nodiscard]] TPlain load(std::memory_order order = std::memory_order_seq_cst) const
        requires(COUNT == 1)
    {
        return to_plain<TPlain>(words_.front().load(order));
    }
    /// @brief  Writes all fields at once, e.g. from a value made by the @ref builder of the plain
    ///         owner.
    /// @param  order: an order that is valid for `std::atomic::store`
    template <SnapshotOwner<WORD> TPlain>
    void store(const TPlain& plain, std::memory_order order = std::memory_order_seq_cst)
        requires(COUNT == 1)
    {
        words_.front().store(static_cast<WORD>(plain), order);
    }
    /// @brief  Writes all fields at once.
    /// @return their previous values
    template <SnapshotOwner<WORD> TPlain>
    TPlain exchange(const TPlain& plain, std::memory_order order = std::memory_order_seq_cst)
        requires(COUNT == 1)
    {
        return to_plain<TPlain>(words_.front().exchange(static_cast<WORD>(plain), order));
    }
    /// @brief  Changes several fields at once: `change(plain)` modifies a snapshot, which is stored
    ///         if no field has changed since it was taken, otherwise it is retried with a new one.
    /// @param  change: a function taking a `TPlain&` and returning nothing, which must not have
    ///         side effects, as it may be called several times. One that takes the snapshot by
    ///         value or as const is rejected, as it couldn't change it.
    /// @param  order: the memory order of the write, the snapshots are loaded with its load part
    /// @return the previous values of the fields
    template <SnapshotOwner<WORD> TPlain, typename TChange>
        requires(std::is_void_v<std::invoke_result_t<TChange&, TPlain&>> and
                 // only a non-const lvalue reference doesn't bind to a temporary
                 not std::is_invocable_v<TChange&, TPlain>)
    TPlain fetch_update(TChange change, std::memory_order order = std::memory_order_seq_cst)
        requires(COUNT == 1)
    {
        const auto changed = [&change](WORD current)
        {
            auto plain = to_plain<TPlain>(current);
            change(plain);
            return static_cast<WORD>(plain);
        };
        auto& word = words_.front();
        const auto failure_order = detail::load_order(order);
        WORD current = word.load(failure_order);
        while (not word.compare_exchange_weak(current, changed(current), order, failure_order))
        {
        }
        return to_plain<TPlain>(current);
    }

  private:
    friend bf_ops;

    template <typename TPlain>
    static constexpr TPlain to_plain(WORD word)
    {
        return detail::construct_owner<TPlain>(static_cast<TPlain::bf_ops::int_type>(word));
    }

    std::array<ATOMIC<WORD>, COUNT> words_{};
};

} // namespace bitfilled

#endif // _MSC_VER
