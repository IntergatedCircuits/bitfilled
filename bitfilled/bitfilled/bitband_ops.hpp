// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <cstddef>
#include <cstdint>
#include "bitfilled/access.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/macros.hpp"
#include <type_traits>

namespace bitfilled
{
/// @brief  The bit field operations policy of bit-band access (see @ref bitband::bitfield_ops).
/// @tparam BASE_ADDRESS: the start of the 1 MB bit-band region that holds the bit fields' storage:
///         0x20000000 (SRAM) or 0x40000000 (peripherals)
template <std::uintptr_t BASE_ADDRESS>
struct bitband
{
    /// @brief  These bitfield operations use bit-band memory access for single-bit manipulation,
    ///         as it is implemented on ARM Cortex M3/M4 CPU architectures.
    ///         Only single bits of volatile owners are accessed through the bit-band alias,
    ///         everything else uses the @ref base operations. Single-bit writes also use the
    ///         base operations when the owner has write-action bits (see @ref mmreg) outside of
    ///         the written bit.
    /// @note   These operations shall only be used on types that map directly to memory
    ///         ( @ref host_integer and @ref mmreg ), whose volatile objects are located in the
    ///         bit-band region of BASE_ADDRESS.
    /// @tparam T
    /// @tparam ACCESS
    template <typename T, enum access ACCESS = access::readwrite>
    struct bitfield_ops : private base::bitfield_ops<T, ACCESS>
    {
        using base_ops = base::bitfield_ops<T, ACCESS>;

      public:
        using base_ops::access;
        using base_ops::compose_field;
        using base_ops::compose_item;
        using base_ops::initial_value;
        using base_ops::one_to_mask;
        using base_ops::storage_bits;
        using base_ops::zero_fill_mask;
        using base_ops::zero_to_mask;
        using typename base_ops::int_type;

      private:
        static_assert((BASE_ADDRESS == 0x2000'0000) or (BASE_ADDRESS == 0x4000'0000),
                      "BASE_ADDRESS must be the start of a bit-band region: "
                      "0x20000000 (SRAM) or 0x40000000 (peripherals)");
        static constexpr std::uintptr_t BITBAND_BASE_ADDRESS = BASE_ADDRESS | 0x02000000;

        template <typename Tptr>
        static auto& bitmemory(Tptr& ptr, std::size_t bit_index)
        {
            // the alias word of each bit only exists as an address
            // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
            const auto address =
                BITBAND_BASE_ADDRESS                                        // remapped base
                | ((reinterpret_cast<std::uintptr_t>(&ptr) & 0xfffff) << 5) // word offset
                | (bit_index << 2);                                         // bit offset
            return *reinterpret_cast<
                std::add_pointer_t<std::remove_reference_t<copy_cv_t<Tptr&, std::uint32_t>>>>(
                address);
            // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
        }

        /// @brief  Whether writing the bits of WRITTEN through the bit-band alias is the same as
        ///         writing them through the owner: the bus performs a read-modify-write of the
        ///         whole word, which writes the action bits outside of WRITTEN (ONE_TO and
        ///         ZERO_TO) back with their current value, triggering their action.
        template <int_type WRITTEN>
        static constexpr bool alias_writeable()
        {
            return ((base_ops::one_to_mask() | base_ops::zero_to_mask()) & ~WRITTEN) == 0;
        }

      public:
        // Only volatile owners are accessed through the bit-band alias. For the compiler the alias
        // is an unrelated object (of a possibly different type), so with a non-volatile owner it
        // may keep using a cached value of the owner after an alias write, or read the alias
        // before the preceding owner write. Non-volatile owners might also be copies outside of
        // the bit-band region (e.g. on the stack), whose alias address would be wrong.
        // So non-volatile owners use the base operations, while the volatile overloads below hide
        // the base ones. They only do so while their signatures and constraints are equivalent to
        // the base ones, otherwise the base overloads silently take over (checked by the tests).
        using base_ops::get_field;
        using base_ops::get_item;
        using base_ops::set_field;
        using base_ops::set_item;

        template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
        static void set_field(volatile bitfield_props<FIRST_BIT, LAST_BIT>& bf, TVal value)
            requires(is_writeable<base_ops::access()> and !is_once<base_ops::access()>)
        {
            using props = bitfield_props<FIRST_BIT, LAST_BIT>;
            if constexpr ((FIRST_BIT == LAST_BIT) and
                          alias_writeable<props::position_field(int_type{1})>())
            {
                detail::check_field<TVal, base_ops, FIRST_BIT, LAST_BIT>();
                const auto intval = static_cast<base_ops::int_type>(value);
                bitmemory(bf, FIRST_BIT) = intval;
            }
            else
            {
                base_ops::set_field(bf, value);
            }
        }
        template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
        static TVal get_field(const volatile bitfield_props<FIRST_BIT, LAST_BIT>& bf)
            requires(is_readable<base_ops::access()>)
        {
            if constexpr (FIRST_BIT == LAST_BIT)
            {
                detail::check_field<TVal, base_ops, FIRST_BIT, LAST_BIT>();
                auto typeval = static_cast<TVal>(bitmemory(bf, FIRST_BIT));
                return bf.sign_extend(typeval);
            }
            else
            {
                return base_ops::template get_field<TVal>(bf);
            }
        }
        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE = ITEM_SIZE, typename TVal>
        static BITFILLED_ALWAYS_INLINE void
        set_item(volatile regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>& bf,
                 std::size_t index, TVal value)
            requires(is_writeable<base_ops::access()> and !is_once<base_ops::access()>)
        {
            using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
            // the written bit depends on the run-time index, unless there is a single item
            if constexpr ((ITEM_SIZE == 1) and
                          alias_writeable<(ITEM_COUNT == 1) ? props::position_field(int_type{1}, 0)
                                                            : int_type{}>())
            {
                detail::check_items<TVal, base_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
                props::check_index(index);
                const auto intval = static_cast<base_ops::int_type>(value);
                bitmemory(bf, bf.offset(index)) = intval;
            }
            else
            {
                base_ops::set_item(bf, index, value);
            }
        }
        template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE = ITEM_SIZE>
        static BITFILLED_ALWAYS_INLINE TVal
        get_item(const volatile regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>& bf,
                 std::size_t index)
            requires(is_readable<base_ops::access()>)
        {
            if constexpr (ITEM_SIZE == 1)
            {
                detail::check_items<TVal, base_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
                regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>::check_index(index);
                auto typeval = static_cast<TVal>(bitmemory(bf, bf.offset(index)));
                return bf.sign_extend(typeval);
            }
            else
            {
                return base_ops::template get_item<TVal>(bf, index);
            }
        }
    };
};

} // namespace bitfilled
