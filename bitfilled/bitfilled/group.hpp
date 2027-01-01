// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <cstddef>
#include "bitfilled/access.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/bits.hpp" // IWYU pragma: keep (the field types of the groups' macros)
#include "bitfilled/concepts.hpp"
#include "bitfilled/macros.hpp"
#include "bitfilled/size.hpp"
#include "bitfilled/span_props.hpp"
#include <type_traits>

// On MSVC bit fields are `__declspec(property)` accessors of their owner, which can't be grouped.
#ifndef _MSC_VER

namespace bitfilled
{
namespace detail
{
template <typename TOps>
struct parent_of
{
    using type = no_owner;
};
template <typename TOps>
    requires requires { typename TOps::parent_type; }
struct parent_of<TOps>
{
    using type = TOps::parent_type;
};
} // namespace detail

/// @brief  The bit field operations of the fields of a view (a bit field group placed in its owner,
///         see @ref BF_VIEW). The fields access the owner's storage with the owner's operations.
/// @tparam TOps: the owner's bit field operations
/// @tparam TGroup: the bit field group template
/// @tparam ACCESS: the view's access rights, which limit the access rights of its fields
template <FieldOps TOps, template <typename> class TGroup, enum access ACCESS>
struct view_ops : public TOps
{
    /// @brief  The group, which copies its fields.
    using owner_type = TGroup<view_ops>;
    /// @brief  The owner of the group, which copies the group.
    using parent_type = detail::owner_of<TOps>::type;

    static constexpr enum access access() { return effective_access<ACCESS, TOps>; }
};

/// @brief  The elements of a group array refer to their storage and their index.
template <typename TStorage>
struct group_index_data
{
    TStorage* storage;
    std::size_t index;
};

template <template <typename> class TGroup, typename TOps, enum access ACCESS, std::size_t COUNT,
          std::size_t STRIDE, typename TStorage, std::size_t REG_ELEMS = COUNT>
struct group_reference;

/// @brief  The bit field operations of the fields of a group array element.
/// @details The fields are declared at the bit positions of element 0. Their descriptors are
///          located at the address of the element's @ref group_reference proxy, which provides
///          the storage and the element index. The fields of the indexed element are accessed
///          as strided items of the storage, by the storage's own bit field operations.
///          In a register array (@ref span_ops), the elements span the registers, REG_ELEMS
///          elements per register: the fields of the indexed element are accessed as the items
///          of a bit field span (@ref regbitfieldspan_props), so as strided items of a register.
///          In an atomic storage (@ref atomic_storage), the storage's operations locate these items
///          instead of accessing them.
/// @tparam TOps: the bit field operations of the group array's owner
/// @tparam TStorage: the group array descriptor, with the cv-qualifiers of the indexed object
/// @tparam REG_ELEMS: the number of elements per register (all of them, unless the elements
///         span the registers of a register array)
template <FieldOps TOps, template <typename> class TGroup, enum access ACCESS, std::size_t COUNT,
          std::size_t STRIDE, typename TStorage, std::size_t REG_ELEMS = COUNT>
struct group_ops
{
    /// @brief  The group, which copies its fields.
    using owner_type = TGroup<group_ops>;
    /// @brief  The proxy, which holds the group.
    using parent_type = group_reference<TGroup, TOps, ACCESS, COUNT, STRIDE, TStorage, REG_ELEMS>;
    using int_type = TOps::int_type;

    /// @return the group's access rights, limited by the storage's: const storage can't be
    ///         written, nor can volatile write-once storage (it is written whole, from a copy)
    static constexpr enum access access()
    {
        constexpr auto rights = effective_access<ACCESS, TOps>;
        if constexpr (std::is_const_v<TStorage> or
                      (std::is_volatile_v<TStorage> and is_once<rights>))
        {
            return rights & (access::read | access::once);
        }
        else
        {
            return rights;
        }
    }
    /// @return the bits available to the fields of element 0, which leave room for the others
    ///         (of its register)
    static constexpr std::size_t storage_bits()
    {
        return TOps::storage_bits() - ((REG_ELEMS - 1) * STRIDE);
    }

  private:
    /// whether the elements span the registers of a register array
    static constexpr bool spans = SpanOps<TOps>;
    /// whether the elements are those of a volatile owner
    static constexpr bool volatile_storage = std::is_volatile_v<TStorage>;

    /// @return the bits of MASK that are set in every element (of a register), at the position
    ///         of element 0
    static constexpr int_type in_every_element(int_type mask)
    {
        auto common = static_cast<int_type>(~int_type{});
        for (std::size_t i = 0; i < REG_ELEMS; ++i)
        {
            common &= static_cast<int_type>(mask >> (i * STRIDE));
        }
        return common;
    }

  public:
    /// @return the bits that are ONE_TO action bits in every element
    static constexpr int_type one_to_mask()
        requires requires { TOps::one_to_mask(); }
    {
        return in_every_element(TOps::one_to_mask());
    }
    /// @return the bits that are ZERO_TO action bits in every element
    static constexpr int_type zero_to_mask()
        requires requires { TOps::zero_to_mask(); }
    {
        return in_every_element(TOps::zero_to_mask());
    }
    /// @return whether the bits are within one word of the storage in every element
    static constexpr bool in_one_word(std::size_t first_bit, std::size_t last_bit)
        requires(WordOps<TOps>)
    {
        // the elements' positions within their word repeat after as many elements as it has bits
        constexpr std::size_t count = std::min(COUNT, value_bits<int_type>);
        for (std::size_t i = 0; i < count; ++i)
        {
            if (not TOps::in_one_word(first_bit + (i * STRIDE), last_bit + (i * STRIDE)))
            {
                return false;
            }
        }
        return true;
    }

  private:
    using data_type = group_index_data<TStorage>;

    /// @brief  The field descriptors are located at the address of their proxy.
    template <typename TProps>
    static const data_type& data(const TProps& props)
    {
        return static_cast<const data_type&>(detail::descriptor_owner<parent_type>(props));
    }
    /// @return the storage, viewed as the descriptor of ITEMS (with the storage's cv-qualifiers)
    template <typename ITEMS>
    static copy_cv_t<TStorage&, ITEMS> storage(const data_type& data)
    {
        return detail::descriptor_cast<ITEMS>(*data.storage);
    }
    /// @brief  A field of element 0, as the strided items of all elements (in a register array,
    ///         REG_ELEMS of them per register).
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    using field_items = std::conditional_t<
        spans, regbitfieldspan_props<1 + LAST_BIT - FIRST_BIT, COUNT, FIRST_BIT, REG_ELEMS, STRIDE>,
        regbitfieldset_props<1 + LAST_BIT - FIRST_BIT, COUNT, FIRST_BIT, STRIDE>>;
    /// @brief  The number of bit positions that the items of a bit field set of element 0 may
    ///         occupy in any element (of a register).
    template <std::size_t ITEM_COUNT, std::size_t ITEM_STRIDE>
    static constexpr std::size_t set_positions =
        ((REG_ELEMS - 1) * STRIDE) + ((ITEM_COUNT - 1) * ITEM_STRIDE) + 1;
    /// @brief  The items of a bit field set of element 0 in any element, as the strided items
    ///         of every bit position they may occupy (in a register array, in every register).
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t ITEM_STRIDE>
    using set_items = std::conditional_t<
        spans,
        regbitfieldspan_props<
            ITEM_SIZE, (((COUNT - 1) / REG_ELEMS) + 1) * set_positions<ITEM_COUNT, ITEM_STRIDE>,
            OFFSET, set_positions<ITEM_COUNT, ITEM_STRIDE>, 1>,
        regbitfieldset_props<ITEM_SIZE, set_positions<ITEM_COUNT, ITEM_STRIDE>, OFFSET, 1>>;
    /// @return the position of item INDEX of a bit field set of element ELEMENT, among the
    ///         positions of @ref set_items
    template <std::size_t ITEM_COUNT, std::size_t ITEM_STRIDE>
    static constexpr std::size_t set_position(std::size_t element, std::size_t index)
    {
        constexpr std::size_t positions = set_positions<ITEM_COUNT, ITEM_STRIDE>;
        return ((element / REG_ELEMS) * positions) + ((element % REG_ELEMS) * STRIDE) +
               (index * ITEM_STRIDE);
    }

  public:
    // the accessors are only available if the storage's operations have them (those of an atomic
    // storage don't), so that the fields' operators are constrained as outside of a group
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
    static void set_field(bitfield_props<FIRST_BIT, LAST_BIT>& bf, TVal value)
        requires(is_writeable<access()> and
                 WritesItemsAt<TOps, TVal, field_items<FIRST_BIT, LAST_BIT>, volatile_storage>)
    {
        const auto& ref = data(bf);
        TOps::set_item(storage<field_items<FIRST_BIT, LAST_BIT>>(ref), ref.index, value);
    }
    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static TVal get_field(const bitfield_props<FIRST_BIT, LAST_BIT>& bf)
        requires(is_readable<access()> and
                 ReadsItemsAt<TOps, TVal, field_items<FIRST_BIT, LAST_BIT>, volatile_storage>)
    {
        const auto& ref = data(bf);
        return TOps::template get_item<TVal>(storage<field_items<FIRST_BIT, LAST_BIT>>(ref),
                                             ref.index);
    }

    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t ITEM_STRIDE = ITEM_SIZE, typename TVal>
    static BITFILLED_ALWAYS_INLINE void
    set_item(regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>& bf,
             std::size_t index, TVal value)
        requires(is_writeable<access()> and
                 WritesItemsAt<TOps, TVal, set_items<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>,
                               volatile_storage>)
    {
        regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>::check_index(index);
        const auto& ref = data(bf);
        TOps::set_item(storage<set_items<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>>(ref),
                       set_position<ITEM_COUNT, ITEM_STRIDE>(ref.index, index), value);
    }
    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t ITEM_STRIDE = ITEM_SIZE>
    static BITFILLED_ALWAYS_INLINE TVal
    get_item(const regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>& bf,
             std::size_t index)
        requires(is_readable<access()> and
                 ReadsItemsAt<TOps, TVal, set_items<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>,
                              volatile_storage>)
    {
        regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>::check_index(index);
        const auto& ref = data(bf);
        return TOps::template get_item<TVal>(
            storage<set_items<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>>(ref),
            set_position<ITEM_COUNT, ITEM_STRIDE>(ref.index, index));
    }

    /// @return the location of a field of the element in atomic storage (see @ref LocatesField),
    ///         or of a bit field set that lies in one word in every element
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static auto locate(const bitfield_props<FIRST_BIT, LAST_BIT>& bf)
        requires(LocatesItems<TOps, copy_cv_t<TStorage, field_items<FIRST_BIT, LAST_BIT>>> and
                 in_one_word(FIRST_BIT, LAST_BIT))
    {
        const auto& ref = data(bf);
        return TOps::locate(storage<field_items<FIRST_BIT, LAST_BIT>>(ref), ref.index);
    }
    /// @return the location of an item of a bit field set of the element in atomic storage
    ///         (see @ref LocatesItems)
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t ITEM_STRIDE>
    static BITFILLED_ALWAYS_INLINE auto
    locate(const regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>& bf,
           std::size_t index)
        requires(LocatesItems<
                 TOps, copy_cv_t<TStorage, set_items<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>>>)
    {
        regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>::check_index(index);
        const auto& ref = data(bf);
        return TOps::locate(storage<set_items<ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_STRIDE>>(ref),
                            set_position<ITEM_COUNT, ITEM_STRIDE>(ref.index, index));
    }
};

/// @brief  Proxy to an element of a group array, returned by @ref regbitfieldgroups indexing.
/// @details It is the element's group, whose (empty) bit field descriptors are located at the
///          proxy's address, where they find the storage and the index.
///          The proxy can't be copied or moved, but it can be named (`auto elem = reg.GROUPS[i];`)
///          thanks to guaranteed copy elision. It refers to its storage, so it must not outlive it.
template <template <typename> class TGroup, typename TOps, enum access ACCESS, std::size_t COUNT,
          std::size_t STRIDE, typename TStorage, std::size_t REG_ELEMS>
struct group_reference
    : public TGroup<group_ops<TOps, TGroup, ACCESS, COUNT, STRIDE, TStorage, REG_ELEMS>>,
      private group_index_data<TStorage>
{
  private:
    using group_type = TGroup<group_ops<TOps, TGroup, ACCESS, COUNT, STRIDE, TStorage, REG_ELEMS>>;
    using data_type = group_index_data<TStorage>;
    friend group_ops<TOps, TGroup, ACCESS, COUNT, STRIDE, TStorage, REG_ELEMS>;
    friend std::remove_cv_t<TStorage>;

    constexpr group_reference(TStorage& groups, std::size_t element)
        : group_type(), data_type{.storage = &groups, .index = element}
    {}

  public:
    ~group_reference() = default;
    group_reference(const group_reference&) = delete;
    group_reference(group_reference&&) = delete;
    group_reference& operator=(const group_reference&) = delete;
    group_reference& operator=(group_reference&&) = delete;
};

/// @brief  The regbitfieldgroups class is an array of bit field groups within one storage:
///         COUNT copies of the group's fields, STRIDE bits apart.
///         In a register array (@ref mmreg_array), the elements span the registers instead:
///         REG_ELEMS elements per register, STRIDE bits apart, element `i` in register
///         `i / REG_ELEMS` (e.g. the STM32F1 GPIO CRL and CRH registers, 8 pins each).
/// @details Like @ref regbitfieldset, it is a stateless descriptor with the same construction and
///          copy restrictions. Its elements are accessed by operator[], which returns a
///          @ref group_reference proxy, whose members are the group's fields, at the indexed
///          element's position. A field access through the proxy is an access to the register
///          that holds the element.
/// @tparam TGroup: the group, a class template of its bit field operations (see @ref BF_GROUP),
///         whose fields are declared at the bit positions of element 0
/// @tparam REG_ELEMS: the number of elements per register of a register array, which must fill
///         every register (see @ref SpansRegisters); all elements in one storage otherwise
template <template <typename> class TGroup, FieldOps TOps, enum access ACCESS, std::size_t COUNT,
          std::size_t STRIDE, std::size_t REG_ELEMS = COUNT>
    requires(GroupsFitStorage<TOps, REG_ELEMS, STRIDE> and
             (SpanOps<TOps> ? SpansRegisters<TOps, COUNT, REG_ELEMS> : (REG_ELEMS == COUNT)))
struct regbitfieldgroups
{
  private:
    // only the owner class may copy the descriptor, as part of copying itself
    friend detail::owner_of<TOps>::type;
    explicit constexpr regbitfieldgroups(const regbitfieldgroups&) = default;
    // the owner's storage copy carries the bits of all elements
    regbitfieldgroups& operator=(const regbitfieldgroups&) = default;

    template <typename TStorage>
    using reference = group_reference<TGroup, TOps, ACCESS, COUNT, STRIDE, TStorage, REG_ELEMS>;

  public:
    /// @return the number of elements
    static constexpr std::size_t size() { return COUNT; }

    constexpr regbitfieldgroups() = default;

    ~regbitfieldgroups() = default;
    regbitfieldgroups(regbitfieldgroups&) = delete;
    regbitfieldgroups(regbitfieldgroups&&) = delete;
    regbitfieldgroups& operator=(regbitfieldgroups&&) = delete;

    BITFILLED_ALWAYS_INLINE auto operator[](std::size_t index)
    {
        regbitfieldset_props<1, COUNT, 0>::check_index(index);
        return reference<regbitfieldgroups>(*this, index);
    }
    BITFILLED_ALWAYS_INLINE auto operator[](std::size_t index) const
    {
        regbitfieldset_props<1, COUNT, 0>::check_index(index);
        return reference<const regbitfieldgroups>(*this, index);
    }
    BITFILLED_ALWAYS_INLINE auto operator[](std::size_t index) volatile
    {
        regbitfieldset_props<1, COUNT, 0>::check_index(index);
        return reference<volatile regbitfieldgroups>(*this, index);
    }
    BITFILLED_ALWAYS_INLINE auto operator[](std::size_t index) const volatile
    {
        regbitfieldset_props<1, COUNT, 0>::check_index(index);
        return reference<const volatile regbitfieldgroups>(*this, index);
    }
};

} // namespace bitfilled

#endif // _MSC_VER
