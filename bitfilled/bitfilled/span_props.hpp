// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include "bitfilled/base_ops.hpp"
#include "bitfilled/macros.hpp"
#include <type_traits>

/// @file
/// @brief  The location of the items of a bit field span (see @ref regbitfieldspan in
///         bitfilled/span.hpp), which group arrays spanning registers use as well.

namespace bitfilled
{
/// @brief  The order of the registers that hold the items of a bit field span: which register
///         holds the first items.
enum class span_order : std::uint_fast8_t
{
    /// the first items are in the first register (at the lowest address)
    forward,
    /// the first items are in the last register (e.g. STM32F4 ADC SQR3 holds SQ1..6)
    reverse,
};

/// @brief  The location of the items of a set that spans the registers of a register array.
/// @details The items are in blocks of REG_ITEMS, one block per register: item `index` is item
///          `index % REG_ITEMS` of block `index / REG_ITEMS`. Block 0 is in register 0, or in
///          @ref span_order::reverse, in the last register (e.g. STM32 ADC SQR3 holds SQ1..6, at
///          the highest address). Within its register, a block is laid out as a bit field set
///          (`local_props`). The last block may hold fewer items than REG_ITEMS.
/// @tparam ITEM_SIZE: the width of an item
/// @tparam ITEM_COUNT: the number of items in all registers
/// @tparam OFFSET: the position of the first item of a block in its register
/// @tparam REG_ITEMS: the number of items per register
/// @tparam STRIDE: the number of bits from the start of an item to the next in a register
/// @tparam ORDER: the order of the registers that hold the blocks
template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t REG_ITEMS,
          std::size_t STRIDE = ITEM_SIZE, enum span_order ORDER = span_order::forward>
struct regbitfieldspan_props
{
    static_assert(ITEM_COUNT > 0, "bit field span must have at least 1 item");
    static_assert(REG_ITEMS > 0, "bit field span must have at least 1 item per register");

    /// @brief  The location of the items of a block in its register.
    using local_props = regbitfieldset_props<ITEM_SIZE, REG_ITEMS, OFFSET, STRIDE>;
    /// @brief  The number of registers (blocks) that hold the items.
    static constexpr std::size_t reg_count = ((ITEM_COUNT - 1) / REG_ITEMS) + 1;
    /// @brief  The number of items of the largest block (block 0).
    static constexpr std::size_t block_items = std::min(REG_ITEMS, ITEM_COUNT);

    /// @brief  Checks the item index with @ref BITFILLED_ASSERT.
    constexpr static BITFILLED_ALWAYS_INLINE void check_index([[maybe_unused]] std::size_t index)
    {
        BITFILLED_ASSERT(index < ITEM_COUNT);
    }
    /// @return the register that holds a block
    constexpr static std::size_t reg_of_block(std::size_t block)
    {
        return (ORDER == span_order::reverse) ? (reg_count - 1 - block) : block;
    }
    /// @return the register that holds an item, whose index must be checked with
    ///         @ref check_index
    constexpr static std::size_t reg_of(std::size_t index)
    {
        return reg_of_block(index / REG_ITEMS);
    }
    /// @return the index of an item in its register
    constexpr static std::size_t local_of(std::size_t index) { return index % REG_ITEMS; }
    /// @return the number of items in a block
    constexpr static std::size_t items_of_block(std::size_t block)
    {
        return std::min(REG_ITEMS, ITEM_COUNT - (block * REG_ITEMS));
    }
    /// @brief  The bits of all items of a block, as one field (with the gaps between the items).
    template <std::size_t BLOCK>
    using block_props =
        bitfield_props<OFFSET, OFFSET + ((items_of_block(BLOCK) - 1) * STRIDE) + ITEM_SIZE - 1>;
};

namespace detail
{
template <typename T>
struct is_span_props : std::false_type
{};
template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t REG_ITEMS,
          std::size_t STRIDE, enum span_order ORDER>
struct is_span_props<regbitfieldspan_props<ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS, STRIDE, ORDER>>
    : std::true_type
{};
/// @brief  The (cv-qualified) location of the items of a span.
template <typename TProps>
concept span_props = is_span_props<std::remove_cv_t<TProps>>::value;
} // namespace detail

} // namespace bitfilled
