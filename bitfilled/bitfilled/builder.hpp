// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include "bitfilled/base_ops.hpp"
#include "bitfilled/bits.hpp" // IWYU pragma: keep (the field values: field_init, item_init)
#include "bitfilled/concepts.hpp"
#include <type_traits>

/// @file
/// @brief  Constructing a bit field owner from its field values, also in constant expressions:
/// @code
///         constexpr auto b = bitfilled::builder<csr>;
///         constexpr csr cfg = b.construct(b.ENABLE(true), b.MODE(5));
///         SYSTICK.CSR = cfg; // a single store
/// @endcode
/// @details `builder<T>` is the builder of the owner T: a constant object of (a class derived from)
///          T, whose fields make field values when called: `b.FIELD(value)`,
///          `b.SET(index, value)` or `b.SET(items)`. The storage value is composed from the field
///          types alone, without accessing memory through the descriptors, so it is a constant
///          expression if the values are constant, and constructing the owner executes no bit field
///          code. The composed value is that of a field write that doesn't read the storage: the
///          bits of no initialized field are 0, except the ZERO_TO write-action bits of a register,
///          which are 1 (their no-effect value, see @ref mmreg).

// On MSVC bit fields are `__declspec(property)` accessors, which can't make field values.
#ifndef _MSC_VER

namespace bitfilled
{
namespace detail
{
/// @brief  The owner of the fields of the bit field operations TOps: the owner of a view's fields
///         is the view's parent (the class that holds the view).
template <typename TOps>
struct init_owner
{
    using type = owner_of<TOps>::type;
};
template <typename TOps>
    requires requires { typename TOps::parent_type; }
struct init_owner<TOps>
{
    using type = TOps::parent_type;
};

/// @brief  I is a bit field (set) value of TOwner (a @ref field_init or @ref item_init):
///         its field belongs to TOwner, or to a base class of it.
template <typename I, typename TOwner>
concept init_of = requires {
    typename I::field_type;
    typename std::bool_constant<I::fixed_range>;
    typename std::integral_constant<std::size_t, I::first_bit>;
    typename std::integral_constant<std::size_t, I::last_bit>;
} and std::derived_from<TOwner, typename init_owner<typename I::field_type::ops_type>::type>;

/// @return whether the bit ranges of the initialized fields are disjoint (an overlap is likely a
///         mistake, e.g. the same field twice, as only the later value would remain)
template <typename... TInits>
consteval bool disjoint_fields()
{
    constexpr std::size_t count = sizeof...(TInits);
    constexpr std::array<bool, count> fixed{TInits::fixed_range...};
    constexpr std::array<std::size_t, count> first{TInits::first_bit...};
    constexpr std::array<std::size_t, count> last{TInits::last_bit...};
    for (std::size_t i = 0; i < count; ++i)
    {
        for (std::size_t j = i + 1; j < count; ++j)
        {
            if (fixed.at(i) and fixed.at(j) and (first.at(i) <= last.at(j)) and
                (first.at(j) <= last.at(i)))
            {
                return false;
            }
        }
    }
    return true;
}
} // namespace detail

/// @brief  The owner can be composed from the bit field values: its operations compose storage
///         values, the values belong to its fields, and the fields' bit ranges don't overlap
///         (except the items of bit field sets, whose positions are only known when composing).
template <typename TOwner, typename... TInits>
concept ComposableFrom =
    BitfieldStorage<TOwner> and ComposingOps<typename TOwner::bf_ops> and
    (detail::init_of<TInits, TOwner> and ...) and detail::disjoint_fields<TInits...>();

/// @brief  The type of the builder of a bit field owner (see @ref builder): an owner, whose fields
///         make field values when called, and which constructs owners from them.
/// @tparam TOwner: the bit field owner
template <BitfieldStorage TOwner>
struct builder_t : public TOwner
{
    constexpr builder_t() = default;
    /// @brief  The builder holds no value, so a copy (`constexpr auto b = builder<T>;`)
    ///         is the same, even of owners that can't be copied (e.g. write-only registers).
    constexpr builder_t(const builder_t& /*other*/) : TOwner() {}
    constexpr builder_t(builder_t&& /*other*/) noexcept : TOwner() {}
    builder_t& operator=(const builder_t&) = delete;
    builder_t& operator=(builder_t&&) = delete;
    ~builder_t() = default;

    /// @brief  Composes the storage value of an owner from its field values,
    ///         e.g. to write a write-only register in a single store:
    ///         `PERIPH.CMD = b.compose(b.OPCODE(0x42));`
    /// @return the storage value: the integer of a host integer or register, the bytes of a packed
    ///         integer or byte array
    /// @details The values are applied in the given order, so a set item overrides an overlapping
    ///          field before it.
    template <typename... TInits>
        requires ComposableFrom<TOwner, TInits...>
    [[nodiscard]] constexpr auto compose(const TInits&... inits) const
    {
        using ops = TOwner::bf_ops;
        auto storage = ops::initial_value();
        (inits.template apply<ops>(storage), ...);
        return storage;
    }

    /// @brief  Constructs an owner from its field values, e.g.
    ///         `constexpr csr cfg = b.construct(b.ENABLE(true), b.MODE(5));`
    /// @details The owner is constructed from the @ref compose d storage value, by the superclass
    ///          constructor that the owner inherits (@ref BF_COPY_SUPERCLASS), or by aggregate
    ///          initialization (@ref BF_OWNER). Write-once registers can be constructed too, then
    ///          stored in the register in a single write: `PERIPH.CFG = b.construct(...);`
    template <typename... TInits>
        requires ComposableFrom<TOwner, TInits...>
    [[nodiscard]] constexpr TOwner construct(const TInits&... inits) const
    {
        const auto value = compose(inits...);
        if constexpr (std::is_constructible_v<TOwner, detail::storage_value_tag, decltype(value)>)
        {
            return TOwner(detail::storage_value_tag{}, value);
        }
        else
        {
            // an aggregate: the superclass is constructed from the value, the (empty) bit field
            // descriptors are value-initialized, which is what the omitted initializers are for
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
            return TOwner(typename TOwner::superclass(detail::storage_value_tag{}, value));
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
        }
    }
};

/// @brief  The builder of the bit field owner TOwner, which constructs owners from field values:
///         `constexpr auto b = builder<csr>; b.construct(b.ENABLE(true), ...)`.
/// @details It is a constant object, as the fields only make values on constant owners
///          (so that `REG.FIELD(value)` can't be mistaken for a write). A (const) copy works
///          the same.
template <BitfieldStorage TOwner>
inline constexpr builder_t<TOwner> builder{};

} // namespace bitfilled

#endif // _MSC_VER
