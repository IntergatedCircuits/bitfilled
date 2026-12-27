#pragma once

#include <cstddef>
#include <utility>
#include "bitfilled/bits.hpp"
#include "bitfilled/concepts.hpp"
#include <type_traits>

namespace bitfilled_test
{

/// @brief  The owner's construction never executes bit field code, and adds no storage
///         (@ref bitfilled::BitfieldOwner), and it can be copied.
template <typename T>
concept passive_owner = bitfilled::BitfieldOwner<T> and std::is_trivially_copy_constructible_v<T>;

/// @brief  Read a bit field as its value type (see @ref bitfilled::value_of), or pass anything
///         else (bit field set item proxies, values, MSVC property fields) through.
template <typename F>
constexpr auto value_of(const F& field)
{
    if constexpr (bitfilled::ReadableField<const F>)
    {
        return bitfilled::value_of(field);
    }
    else
    {
        return field;
    }
}

/// @return whether the bit field definition is valid (@ref bitfilled::DefinableField),
///         checking that the descriptor accepts exactly the valid definitions
template <typename T, typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
consteval bool definable_field()
{
    constexpr bool definable = bitfilled::DefinableField<T, TOps, FIRST_BIT, LAST_BIT>;
    static_assert(
        definable == requires { typename bitfilled::bitfield<T, TOps, FIRST_BIT, LAST_BIT>; },
        "the bit field descriptor and DefinableField disagree");
    return definable;
}

/// @return whether the bit field set definition is valid (@ref bitfilled::DefinableItems),
///         checking that the descriptor accepts exactly the valid definitions
template <typename T, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET>
consteval bool definable_items()
{
    constexpr bool definable = bitfilled::DefinableItems<T, TOps, ITEM_SIZE, ITEM_COUNT, OFFSET>;
    static_assert(
        definable == requires {
            typename bitfilled::bitfieldset<T, TOps, ITEM_SIZE, ITEM_COUNT, OFFSET>;
        }, "the bit field set descriptor and DefinableItems disagree");
    return definable;
}

} // namespace bitfilled_test

/// @brief  Evaluates to true if EXPR (using `self` of type TYPE&) is a valid expression.
///         Used to verify that unintended uses of the API fail to compile.
#define BF_TEST_VALID(TYPE, EXPR)                                                                  \
    std::is_invocable_v<decltype([](auto& self) -> decltype((void)(EXPR)) {}), TYPE&>

/// @brief  The type of the MEMBER (e.g. `FIELD`, `VIEW.FIELD` or `GROUPS[0].FIELD`) of a TYPE
///         object (e.g. `volatile reg`), with the cv-qualifiers it is accessed with, for the
///         descriptor concepts:
///         `bitfilled::WritableField<BF_TEST_MEMBER_T(volatile reg, EN)>`
#define BF_TEST_MEMBER_T(TYPE, MEMBER)                                                             \
    std::remove_reference_t<decltype((std::declval<TYPE&>().MEMBER))>
