// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <atomic>
#include <concepts>
#include <cstddef>
#include "bitfilled/access.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/size.hpp"
#include <type_traits>

// On MSVC bit fields are `__declspec(property)` accessors, which have no member functions.
#ifndef _MSC_VER

namespace bitfilled
{
/// @brief  The location of a bit field in an atomic word, returned by the `locate` functions of the
///         bit field operations (see @ref LocatesField).
/// @tparam WORD: the unsigned integer that the atomic word holds
/// @tparam TAtomic: the atomic word, const for the fields of const owners
template <typename WORD, typename TAtomic>
struct atomic_location
{
    TAtomic& word;
    /// @brief  The position of the field's lowest bit in the word.
    std::size_t shift;
};

namespace detail
{
/// @return the memory order of an atomic operation that only loads (e.g. a failed
///         compare-exchange), as part of an operation with the given order
constexpr std::memory_order load_order(std::memory_order order)
{
    switch (order)
    {
    case std::memory_order_acq_rel:
        return std::memory_order_acquire;
    case std::memory_order_release:
        return std::memory_order_relaxed;
    default:
        return order;
    }
}

/// @brief  The bit field values that can be added to: integers other than bool.
template <typename T>
concept countable = std::integral<T> and not std::same_as<T, bool>;
} // namespace detail

/// @brief  Reference to a bit field in an atomic word, with the named atomic operations of the
///         field: `load()`, `store()`, `exchange()`, `compare_exchange()`, `fetch_add()` and
///         `fetch_sub()`. The other bits of the word are never changed.
/// @details It is returned by indexing a bit field set of an atomic storage, and implements the
///          operations of single fields (@ref regbitfield). It refers to the word explicitly, so
///          it can be copied, but it must not outlive the word. Like the fields of atomic storage,
///          it has no operators: neither a conversion to its value, nor an assignment.
///
///          A write is a single atomic operation on the word: `fetch_or` or `fetch_and` for a
///          single bit, `exchange` for a field as wide as the word, otherwise a compare-exchange
///          loop, which retries if any bit of the word has changed since it was loaded.
///
///          Every operation takes a memory order, `std::memory_order_seq_cst` by default, with the
///          meaning (and the valid values of `load()`) that it has for `std::atomic`.
/// @tparam T: the value type of the field
/// @tparam SIZE: the number of bits of the field
/// @tparam ACCESS: the access rights of the field
/// @tparam WORD: the unsigned integer that the atomic word holds
/// @tparam TAtomic: the atomic word (see @ref atomic_storage for its interface)
template <BitfieldValue T, std::size_t SIZE, enum access ACCESS, std::unsigned_integral WORD,
          typename TAtomic>
    requires(BitRangeFitsValue<T, 0, SIZE - 1> and BitRangeFitsValue<WORD, 0, SIZE - 1>)
struct atomic_field
{
  private:
    using props = bitfield_props<0, SIZE - 1>;
    /// @brief  The type of the bit operations: WORD, unless it would be promoted to a signed int.
    using wide_type = std::common_type_t<WORD, unsigned>;
    static constexpr auto field_mask = static_cast<wide_type>(props::template mask<WORD>());
    static constexpr bool single_bit = (SIZE == 1);
    static constexpr bool whole_word = (SIZE == value_bits<WORD>);

    static constexpr bool reads = is_readable<ACCESS>;
    static constexpr bool writes = is_writeable<ACCESS> and not std::is_const_v<TAtomic>;

    TAtomic& word_;
    std::size_t shift_;

    /// @return the field's bits in the word
    [[nodiscard]] constexpr WORD bits() const { return static_cast<WORD>(field_mask << shift_); }
    /// @return the field's value in the value of the word
    [[nodiscard]] constexpr T extract(WORD word) const
    {
        const auto value = static_cast<wide_type>(word) >> shift_;
        return props::sign_extend(static_cast<T>(value & field_mask));
    }
    /// @return the value of the word with the field's bits replaced by the lowest bits of value
    [[nodiscard]] constexpr WORD insert(WORD word, WORD value) const
    {
        const auto others = static_cast<wide_type>(word) & ~(field_mask << shift_);
        const auto field = (static_cast<wide_type>(value) & field_mask) << shift_;
        return static_cast<WORD>(others | field);
    }

    /// @brief  Replaces the field's bits by the lowest bits of `change(word)`, a function of the
    ///         word's current value, which is called again if the word changes meanwhile.
    /// @return the previous value of the word
    template <typename TChange>
    WORD update(TChange change, std::memory_order order) const
    {
        // the loaded value is only used if the compare-exchange confirms it, with its own order
        WORD current = word_.load(std::memory_order_relaxed);
        while (not word_.compare_exchange_weak(current, insert(current, change(current)), order,
                                               std::memory_order_relaxed))
        {
        }
        return current;
    }
    /// @brief  Writes the field's bits with a single atomic operation.
    /// @return the previous value of the word
    WORD replace(T value, std::memory_order order) const
    {
        const auto new_bits = static_cast<WORD>(value);
        if constexpr (whole_word)
        {
            return word_.exchange(new_bits, order);
        }
        else if constexpr (single_bit)
        {
            // only the lowest bit counts, as T may be wider than the field
            if ((new_bits & 1U) != 0)
            {
                return word_.fetch_or(bits(), order);
            }
            return word_.fetch_and(static_cast<WORD>(~static_cast<wide_type>(bits())), order);
        }
        else
        {
            return update([new_bits](WORD /*current*/) { return new_bits; }, order);
        }
    }

  public:
    using value_type = T;
    static constexpr enum access access() { return ACCESS; }

    constexpr explicit atomic_field(atomic_location<WORD, TAtomic> location)
        : word_(location.word), shift_(location.shift)
    {}
    constexpr atomic_field(const atomic_field&) = default;
    constexpr atomic_field(atomic_field&&) noexcept = default;
    // copying a value between fields is a separate load and store, which must be written out
    atomic_field& operator=(const atomic_field&) = delete;
    atomic_field& operator=(atomic_field&&) = delete;
    ~atomic_field() = default;

    /// @return the value of the field
    [[nodiscard]] T load(std::memory_order order = std::memory_order_seq_cst) const
        requires reads
    {
        return extract(word_.load(order));
    }
    /// @brief  Writes the field.
    void store(T value, std::memory_order order = std::memory_order_seq_cst) const
        requires writes
    {
        replace(value, order);
    }
    /// @brief  Writes the field.
    /// @return its previous value
    T exchange(T value, std::memory_order order = std::memory_order_seq_cst) const
        requires(reads and writes)
    {
        return extract(replace(value, order));
    }
    /// @brief  Writes the field if its value is `expected`, whatever the value of the other bits.
    /// @param  expected: receives the value of the field if it differs
    /// @param  order: the memory order of the write, a failed comparison uses the load part of it
    /// @return whether the field was written (it never fails spuriously)
    bool compare_exchange(T& expected, T value,
                          std::memory_order order = std::memory_order_seq_cst) const
        requires(reads and writes)
    {
        const auto failure_order = detail::load_order(order);
        WORD current = word_.load(failure_order);
        T field = extract(current);
        while (field == expected)
        {
            // it also fails if only other bits have changed, then compare the field again
            if (word_.compare_exchange_weak(current, insert(current, static_cast<WORD>(value)),
                                            order, failure_order))
            {
                return true;
            }
            field = extract(current);
        }
        expected = field;
        return false;
    }
    /// @brief  Adds to the field. The result wraps within the bits of the field.
    /// @return its previous value
    T fetch_add(T value, std::memory_order order = std::memory_order_seq_cst) const
        requires(reads and writes and detail::countable<T>)
    {
        // the sum of the lowest bits doesn't depend on those above, so also not on the sign
        const auto change = [this, value](WORD current)
        {
            return static_cast<WORD>((static_cast<wide_type>(current) >> shift_) +
                                     static_cast<wide_type>(value));
        };
        return extract(update(change, order));
    }
    /// @brief  Subtracts from the field. The result wraps within the bits of the field.
    /// @return its previous value
    T fetch_sub(T value, std::memory_order order = std::memory_order_seq_cst) const
        requires(reads and writes and detail::countable<T>)
    {
        const auto change = [this, value](WORD current)
        {
            return static_cast<WORD>((static_cast<wide_type>(current) >> shift_) -
                                     static_cast<wide_type>(value));
        };
        return extract(update(change, order));
    }
};

namespace detail
{
/// @return the field of SIZE bits and value type T at the location
template <BitfieldValue T, std::size_t SIZE, enum access ACCESS, typename WORD, typename TAtomic>
constexpr auto make_atomic_field(atomic_location<WORD, TAtomic> location)
{
    return atomic_field<T, SIZE, ACCESS, WORD, TAtomic>(location);
}
} // namespace detail

} // namespace bitfilled

#endif // _MSC_VER
