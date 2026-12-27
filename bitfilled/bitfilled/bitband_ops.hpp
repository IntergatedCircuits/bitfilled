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
template <std::uintptr_t BASE_ADDRESS>
struct bitband
{
    /// @brief  These bitfield operations use bit-band memory access for single-bit manipulation,
    ///         as it is implemented on ARM Cortex M3/M4 CPU architectures.
    /// @note   These operations shall only be used on types that map directly to memory
    ///         ( @ref host_integer and @ref mmreg )
    /// @tparam T
    /// @tparam ACCESS
    template <typename T, enum access ACCESS = access::readwrite>
    struct bitfield_ops : private base::bitfield_ops<T, ACCESS>
    {
        using base_ops = base::bitfield_ops<T, ACCESS>;

      public:
        using base_ops::access;
        using base_ops::storage_bits;
        using typename base_ops::int_type;

      private:
        static_assert((BASE_ADDRESS & 0x9fffffff) == 0);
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

      public:
        template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
        static void set_field(bitfield_props<FIRST_BIT, LAST_BIT>& bf, TVal value)
            requires(is_writeable<base_ops::access()>)
        {
            if constexpr (FIRST_BIT == LAST_BIT)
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
        template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
        static void set_field(volatile bitfield_props<FIRST_BIT, LAST_BIT>& bf, TVal value)
            requires(is_writeable<base_ops::access()>)
        {
            if constexpr (FIRST_BIT == LAST_BIT)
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
        static TVal get_field(const bitfield_props<FIRST_BIT, LAST_BIT>& bf)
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
        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, typename TVal>
        static BITFILLED_ALWAYS_INLINE void
        set_item(regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>& bf,
                 std::size_t index, TVal value)
            requires(is_writeable<base_ops::access()>)
        {
            if constexpr (ITEM_SIZE == 1)
            {
                detail::check_items<TVal, base_ops, ITEM_SIZE, ITEM_COUNT, OFFSET>();
                regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>::check_index(index);
                const auto intval = static_cast<base_ops::int_type>(value);
                bitmemory(bf, bf.offset(index)) = intval;
            }
            else
            {
                base_ops::set_item(bf, index, value);
            }
        }
        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, typename TVal>
        static BITFILLED_ALWAYS_INLINE void
        set_item(volatile regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>& bf,
                 std::size_t index, TVal value)
            requires(is_writeable<base_ops::access()>)
        {
            if constexpr (ITEM_SIZE == 1)
            {
                detail::check_items<TVal, base_ops, ITEM_SIZE, ITEM_COUNT, OFFSET>();
                regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>::check_index(index);
                const auto intval = static_cast<base_ops::int_type>(value);
                bitmemory(bf, bf.offset(index)) = intval;
            }
            else
            {
                base_ops::set_item(bf, index, value);
            }
        }
        template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET>
        static BITFILLED_ALWAYS_INLINE TVal
        get_item(const regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>& bf,
                 std::size_t index)
            requires(is_readable<base_ops::access()>)
        {
            if constexpr (ITEM_SIZE == 1)
            {
                detail::check_items<TVal, base_ops, ITEM_SIZE, ITEM_COUNT, OFFSET>();
                regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>::check_index(index);
                auto typeval = static_cast<TVal>(bitmemory(bf, bf.offset(index)));
                return bf.sign_extend(typeval);
            }
            else
            {
                return base_ops::template get_item<TVal>(bf, index);
            }
        }
        template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET>
        static BITFILLED_ALWAYS_INLINE TVal
        get_item(const volatile regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>& bf,
                 std::size_t index)
            requires(is_readable<base_ops::access()>)
        {
            if constexpr (ITEM_SIZE == 1)
            {
                detail::check_items<TVal, base_ops, ITEM_SIZE, ITEM_COUNT, OFFSET>();
                regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>::check_index(index);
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
