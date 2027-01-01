// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <atomic>
#include <concepts>
#include <cstddef>
#include "bitfilled/access.hpp"
#include "bitfilled/atomic_field.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/macros.hpp"
#include <type_traits>

namespace bitfilled
{
struct empty_type
{};

namespace detail
{
/// @brief  Checks that a field with a write action lies within the write-action bits of its
///         storage, and provides the value of the BITS that triggers the action:
///         ones for ONE_TO bits, zeroes for ZERO_TO bits.
template <typename TOps, enum write_action ACTION>
struct write_action_bits
{
    template <TOps::int_type BITS>
    static constexpr bool valid()
    {
        return ((TOps::one_to_mask() & BITS) == BITS) or ((TOps::zero_to_mask() & BITS) == BITS);
    }
    /// @return the trigger value of the BITS, in their storage position
    template <TOps::int_type BITS>
    static constexpr auto trigger()
    {
        if constexpr ((TOps::one_to_mask() & BITS) == BITS)
        {
            return BITS;
        }
        else
        {
            return typename TOps::int_type{};
        }
    }
};
} // namespace detail

/// @brief  The value of a bit field, or of all items of a bit field set, for constructing the
///         field's owner from field values (see @ref builder_t), made by calling the field
///         on the owner's builder: `b.FIELD(value)`, `b.SET(items)`.
/// @tparam F: the field descriptor
/// @tparam TProps: the location of the value
template <typename F, typename TProps>
struct field_init
{
    using field_type = F;
    /// @brief  The value occupies a bit range known at compile time, which must not overlap with
    ///         the other initialized fields.
    static constexpr bool fixed_range = true;
    /// @brief  The bit range in the owner's storage (in a register array, the register's bits are
    ///         numbered after those of the registers before it, see @ref reg_at_ops).
    static constexpr std::size_t first_bit =
        detail::storage_bit_base<typename F::ops_type>() + TProps::offset();
    static constexpr std::size_t last_bit = first_bit + TProps::size_bits() - 1;

    F::ops_type::int_type value;

    /// @brief  Inserts the value in a storage value of the field's owner, composed by the field's
    ///         operations (which locate the field in the storage, e.g. in a register of an array).
    template <typename TStorage>
    constexpr void apply(TStorage& storage) const
    {
        F::ops_type::compose_field(storage, TProps{}, value);
    }
};

/// @brief  The value of an item of a bit field set, for constructing the set's owner from field
///         values (see @ref builder_t), made by calling the set on the owner's builder:
///         `b.SET(index, value)`.
/// @tparam F: the bit field set descriptor
template <typename F>
struct item_init
{
    using field_type = F;
    /// @brief  The item's bit range depends on its index, it isn't checked for overlaps.
    static constexpr bool fixed_range = false;
    static constexpr std::size_t first_bit = 0;
    static constexpr std::size_t last_bit = 0;

    std::size_t index;
    F::ops_type::int_type value;

    /// @brief  Inserts the value in a storage value of the set's owner, composed by the set's
    ///         operations (checking the index with @ref BITFILLED_ASSERT).
    template <typename TStorage>
    constexpr void apply(TStorage& storage) const
    {
        F::ops_type::compose_item(storage, typename F::props_type{}, index, value);
    }
};

/// @brief  Proxy to a single bit field (set item), returned by bit field set indexing
///         (and by bit field assignment when BITFILLED_ASSIGN_RETURNS_REF is enabled).
///         Unlike the bit field descriptors, it refers to its storage explicitly, so it can be
///         passed around like any other proxy reference (e.g. std::vector<bool>::reference).
template <typename T, bool IsVolatile = false>
struct regbitfield_reference : public T::props_type
{
  private:
    friend T;
    using value_type = T::value_type;
    using ref_type = std::conditional_t<IsVolatile, std::add_volatile_t<typename T::props_type>,
                                        typename T::props_type>;
    ref_type& ref_;
    [[no_unique_address]]
    const std::conditional_t<T::dynamic_index, std::size_t, empty_type> index_{};

    constexpr regbitfield_reference(ref_type& ref)
        requires(!T::dynamic_index)
        : ref_(ref)
    {}
    constexpr regbitfield_reference(ref_type& ref, std::size_t index)
        requires(T::dynamic_index)
        : ref_(ref), index_(index)
    {}

    // write-once storage is written whole, fields of the volatile storage can't be written
    static constexpr bool writeable =
        is_writeable<T::access()> and !(IsVolatile and is_once<T::access()>);

  public:
    static constexpr enum access access() { return T::access(); }

    ~regbitfield_reference() = default;
    regbitfield_reference(regbitfield_reference&&) = delete;
    regbitfield_reference& operator=(regbitfield_reference&&) = delete;

    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(value_type other)
        requires writeable
    {
        if constexpr (T::dynamic_index)
        {
            T::ops_type::set_item(ref_, index_, other);
        }
        else
        {
            T::ops_type::set_field(ref_, other);
        }
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
    }
    operator value_type() const
        requires(is_readable<T::access()>)
    {
        if constexpr (T::dynamic_index)
        {
            return T::ops_type::template get_item<value_type>(ref_, index_);
        }
        else
        {
            return T::ops_type::template get_field<value_type>(ref_);
        }
    }

    regbitfield_reference(const regbitfield_reference&)
        requires(!is_readwrite<T::access()>)
    = delete;
    regbitfield_reference& operator=(const regbitfield_reference&)
        requires(!is_readwrite<T::access()>)
    = delete;

    regbitfield_reference(const regbitfield_reference& other)
        requires(is_readwrite<T::access()>)
        : ref_(other.ref_), index_(other.index_)
    {}
    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(const regbitfield_reference & other)
        requires(is_readwrite<T::access()> and writeable)
    {
        return *this = static_cast<value_type>(other);
    }
};

/// @brief  The regbitfield class is an access-constrained bitfield type.
/// @details A bit field is a stateless descriptor: it is an empty member of its containing
///          type (via `[[no_unique_address]]`), and it accesses the containing type's storage
///          through its own address. Therefore it is only meaningful as a member subobject:
///          - its default and copy constructors are trivial, so constructing or copying the
///            containing type never executes bit field code (the storage is copied by the base),
///          - the copy constructor is only accessible to the owner class (see @ref BF_OWNER),
///            so `auto v = obj.field;` or passing a field by value fails to compile instead of
///            creating a detached descriptor (convert to the value type instead),
///          - it can't be constructed from a value either, which would also create a detached
///            descriptor (construct the owner from field values with @ref builder instead),
///          - assignment between bit fields copies the field value, not the descriptor.
///          A field with a write ACTION (SVD modifiedWriteValues, e.g. oneToClear) gets the
///          corresponding member function (e.g. `clear()`), which writes the trigger value.
///          The fields of an atomic storage (@ref atomic_storage), whose operations only locate the
///          field (@ref LocatesField), have the named operations of @ref atomic_field instead of
///          the operators.
template <BitfieldValue T, FieldOps TOps, enum access ACCESS, std::size_t FIRST_BIT,
          std::size_t LAST_BIT = FIRST_BIT, enum write_action ACTION = write_action::none>
    requires(DefinableField<T, TOps, FIRST_BIT, LAST_BIT> and
             ((ACTION == write_action::none) or WriteActionOps<TOps>))
struct regbitfield
{
  private:
    static constexpr enum access access_rights = effective_access<ACCESS, TOps>;
    /// whether the field can be read (of a volatile owner if VOLATILE)
    template <bool VOLATILE>
    static constexpr bool reads =
        is_readable<access_rights> and ReadsField<TOps, T, FIRST_BIT, LAST_BIT, VOLATILE>;
    /// whether the field can be written (of a volatile owner if VOLATILE):
    /// write-once storage is written whole, its fields only on a (non-volatile) copy
    template <bool VOLATILE>
    static constexpr bool writes =
        is_writeable<access_rights> and not(VOLATILE and is_once<access_rights>) and
        WritesField<TOps, T, FIRST_BIT, LAST_BIT, VOLATILE>;

    // only the owner class may copy the descriptor, as part of copying itself
    friend detail::owner_of<TOps>::type;
    explicit constexpr regbitfield(const regbitfield&) = default;
    // fields that can't be copied by value are skipped when the owner is copy assigned,
    // the owner's storage copy carries their bits
    regbitfield& operator=(const regbitfield&)
        requires(!is_readwrite<access_rights>)
    = default;

  public:
    using value_type = T;
    using ops_type = TOps;
    using props_type = bitfield_props<FIRST_BIT, LAST_BIT>;
    static constexpr bool dynamic_index = false;

    /// @return the effective access rights (the field's declared rights, limited by the storage's)
    static constexpr enum access access() { return access_rights; }
    constexpr static T mask()
        requires(std::integral<T> and !std::is_same_v<T, bool>)
    {
        return props_type::template mask<T>();
    }
    constexpr static auto offset() { return props_type::offset(); }
    constexpr static auto size_bits() { return props_type::size_bits(); }

    constexpr regbitfield() = default;

    ~regbitfield() = default;
    regbitfield(regbitfield&) = delete;
    regbitfield(regbitfield&&) = delete;
    regbitfield& operator=(regbitfield&&) = delete;

    /// @return the field's value, for constructing the owner from field values, called on the
    ///         owner's builder: `builder<reg>.construct(builder<reg>.FIELD(value), ...)`
    ///         (see @ref builder_t)
    /// @details Only available on const owners, which can't be written, so it can't be mistaken
    ///          for a write: it is deleted on non-const owners, and missing on volatile ones.
    [[nodiscard]] constexpr field_init<regbitfield, props_type> operator()(T value) const
        requires(is_writeable<access_rights>)
    {
        return {static_cast<TOps::int_type>(value)};
    }
    template <typename... TArgs>
    void operator()(TArgs&&...) = delete;

    BITFILLED_ASSIGN_RETURN_DECL(auto)
    operator=(T other)
        requires(writes<false>)
    {
        TOps::set_field(detail::descriptor_cast<props_type>(*this), other);
        return BITFILLED_ASSIGN_RETURN_EXPR(
            (regbitfield_reference<regbitfield>{detail::descriptor_cast<props_type>(*this)}));
    }
    // clang-format off
    BITFILLED_ASSIGN_RETURN_DECL(auto)
    operator=(T other) volatile
        requires(writes<true>)
    {
        TOps::set_field(detail::descriptor_cast<props_type>(*this), other);
        return BITFILLED_ASSIGN_RETURN_EXPR(
            (regbitfield_reference<regbitfield, true>{detail::descriptor_cast<props_type>(*this)}));
    }
    // clang-format on
    operator T() const
        requires(reads<false>)
    {
        return TOps::template get_field<T>(detail::descriptor_cast<props_type>(*this));
    }
    // clang-format off
    operator T() const volatile
        requires(reads<true>)
    {
        return TOps::template get_field<T>(detail::descriptor_cast<props_type>(*this));
    }
    // clang-format on

    BITFILLED_ASSIGN_RETURN_DECL(auto)
    operator=(const regbitfield & other)
        requires(is_readwrite<access_rights> and reads<false> and writes<false>)
    {
        auto value = static_cast<T>(other);
        TOps::set_field(detail::descriptor_cast<props_type>(*this), value);
        return BITFILLED_ASSIGN_RETURN_EXPR(
            (regbitfield_reference<regbitfield>{detail::descriptor_cast<props_type>(*this)}));
    }
    // clang-format off
    BITFILLED_ASSIGN_RETURN_DECL(auto)
    operator=(const regbitfield & other) volatile
        requires(is_readwrite<access_rights> and reads<false> and writes<true>)
    {
        auto value = static_cast<T>(other);
        TOps::set_field(detail::descriptor_cast<props_type>(*this), value);
        return BITFILLED_ASSIGN_RETURN_EXPR(
            (regbitfield_reference<regbitfield, true>{detail::descriptor_cast<props_type>(*this)}));
    }
    // clang-format on

#ifndef _MSC_VER
  private:
    /// whether the field is in an atomic word, and can be read, written, or both
    static constexpr bool atomic_reads =
        is_readable<access_rights> and LocatesField<TOps, const props_type>;
    static constexpr bool atomic_writes =
        is_writeable<access_rights> and LocatesField<TOps, props_type>;
    static constexpr bool atomic_updates = atomic_reads and atomic_writes;
    /// @return the reference to the field in its atomic word, which has its named operations
    template <typename TSelf>
    static auto located(TSelf& self)
    {
        return detail::make_atomic_field<T, props_type::size_bits(), access_rights>(
            TOps::locate(detail::descriptor_cast<props_type>(self)));
    }

  public:
    /// @brief  The named atomic operations of a field of atomic storage, see @ref atomic_field.
    [[nodiscard]] T load(std::memory_order order = std::memory_order_seq_cst) const
        requires atomic_reads
    {
        return located(*this).load(order);
    }
    void store(T value, std::memory_order order = std::memory_order_seq_cst)
        requires atomic_writes
    {
        located(*this).store(value, order);
    }
    T exchange(T value, std::memory_order order = std::memory_order_seq_cst)
        requires atomic_updates
    {
        return located(*this).exchange(value, order);
    }
    bool compare_exchange(T& expected, T value, std::memory_order order = std::memory_order_seq_cst)
        requires atomic_updates
    {
        return located(*this).compare_exchange(expected, value, order);
    }
    T fetch_add(T value, std::memory_order order = std::memory_order_seq_cst)
        requires(atomic_updates and detail::countable<T>)
    {
        return located(*this).fetch_add(value, order);
    }
    T fetch_sub(T value, std::memory_order order = std::memory_order_seq_cst)
        requires(atomic_updates and detail::countable<T>)
    {
        return located(*this).fetch_sub(value, order);
    }
#endif // _MSC_VER

  private:
    using action_bits = detail::write_action_bits<TOps, ACTION>;
    static constexpr auto field_bits() noexcept
    {
        using int_type = TOps::int_type;
        return props_type::position_field(static_cast<int_type>(~int_type{}));
    }
    static constexpr bool action_valid() noexcept
    {
        if constexpr (ACTION == write_action::none)
        {
            return true;
        }
        else
        {
            return action_bits::template valid<field_bits()>();
        }
    }
    static_assert(action_valid(),
                  "a field with a write action must lie within the ONE_TO or ZERO_TO bits");
    static constexpr T trigger_value() noexcept
    {
        return static_cast<T>(props_type::extract_field(action_bits::template trigger<field_bits()>()));
    }

  public:
    /// @brief  Writes the trigger value of the clear action (SVD oneToClear / zeroToClear).
    void clear()
        requires(ACTION == write_action::clear and writes<false>)
    {
        *this = trigger_value();
    }
    void clear() volatile
        requires(ACTION == write_action::clear and writes<true>)
    {
        *this = trigger_value();
    }
    /// @brief  Writes the trigger value of the set action (SVD oneToSet / zeroToSet).
    void set()
        requires(ACTION == write_action::set and writes<false>)
    {
        *this = trigger_value();
    }
    void set() volatile
        requires(ACTION == write_action::set and writes<true>)
    {
        *this = trigger_value();
    }
    /// @brief  Writes the trigger value of the toggle action (SVD oneToToggle / zeroToToggle).
    void toggle()
        requires(ACTION == write_action::toggle and writes<false>)
    {
        *this = trigger_value();
    }
    void toggle() volatile
        requires(ACTION == write_action::toggle and writes<true>)
    {
        *this = trigger_value();
    }
};

/// @brief  The bitfield is a shortcut to define bitfields in variables.
template <typename T, typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT = FIRST_BIT>
using bitfield = regbitfield<T, TOps, access::readwrite, FIRST_BIT, LAST_BIT>;

/// @brief  The regbitfieldset class is an access-constrained array of adjacent bit fields.
/// @details Like @ref regbitfield, it is a stateless descriptor with the same construction and
///          copy restrictions. Its items are accessed by operator[], which returns the item value
///          for read-only sets, and a @ref regbitfield_reference proxy for writeable sets.
///          A set with a write ACTION gets the corresponding member functions, for one item
///          (e.g. `clear(index)`) and for all items (e.g. `clear()`).
///          The items of a set in an atomic storage (@ref atomic_storage) are accessed by the named
///          operations of the @ref atomic_field that indexing returns. If all items are in one
///          word, they can be loaded, stored and exchanged at once.
template <BitfieldValue T, FieldOps TOps, enum access ACCESS, std::size_t ITEM_SIZE,
          std::size_t ITEM_COUNT, std::size_t OFFSET = 0,
          enum write_action ACTION = write_action::none>
    requires(DefinableItems<T, TOps, ITEM_SIZE, ITEM_COUNT, OFFSET> and
             ((ACTION == write_action::none) or WriteActionOps<TOps>))
struct regbitfieldset
{
  private:
    static constexpr enum access access_rights = effective_access<ACCESS, TOps>;

    // only the owner class may copy the descriptor, as part of copying itself
    friend detail::owner_of<TOps>::type;
    explicit constexpr regbitfieldset(const regbitfieldset&) = default;
    // sets that can't be copied by value are skipped when the owner is copy assigned,
    // the owner's storage copy carries their bits
    regbitfieldset& operator=(const regbitfieldset&)
        requires(!is_readwrite<access_rights>)
    = default;

  public:
    using value_type = T;
    using ops_type = TOps;
    using props_type = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET>;
    /// @brief  The location of all items, as a single bit field (item 0 in the lowest bits).
    using whole_props_type = bitfield_props<OFFSET, OFFSET + (ITEM_COUNT * ITEM_SIZE) - 1>;
    static constexpr bool dynamic_index = true;

    /// @return the effective access rights (the field's declared rights, limited by the storage's)
    static constexpr enum access access() { return access_rights; }

    static constexpr std::size_t size() { return ITEM_COUNT; }

    constexpr regbitfieldset() = default;

    ~regbitfieldset() = default;
    regbitfieldset(regbitfieldset&) = delete;
    regbitfieldset(regbitfieldset&&) = delete;
    regbitfieldset& operator=(regbitfieldset&&) = delete;

    /// @return an item's value, for constructing the owner from field values, called on the
    ///         owner's builder: `builder<reg>.SET(index, value)` (see @ref builder_t)
    /// @details Only available on const owners, like the call operator of @ref regbitfield.
    ///          The index is checked by @ref BITFILLED_ASSERT when the value is composed
    ///          (a compile error in a constant expression).
    [[nodiscard]] constexpr item_init<regbitfieldset> operator()(std::size_t index, T value) const
        requires(is_writeable<access_rights>)
    {
        return {.index = index, .value = static_cast<TOps::int_type>(value)};
    }
    /// @return the value of all items, from an integer holding the items (item 0 in the least
    ///         significant bits), for constructing the owner from field values:
    ///         `builder<reg>.SET(items)` (see @ref builder_t)
    [[nodiscard]] constexpr field_init<regbitfieldset, whole_props_type>
    operator()(TOps::int_type items) const
        requires(is_writeable<access_rights> and
                 (whole_props_type::size_bits() <= value_bits<typename TOps::int_type>))
    {
        return {items};
    }
    template <typename... TArgs>
    void operator()(TArgs&&...) = delete;

  private:
    static constexpr std::size_t total_bits = ITEM_COUNT * ITEM_SIZE;
    // whether all items fit in the storage integer type, so that they can be copied at once
    // (the item value type might be narrower, e.g. bool)
    static constexpr bool copy_whole = total_bits <= value_bits<typename TOps::int_type>;
    // all items as a single integer field, when they fit in the storage integer type
    static constexpr auto whole_value() noexcept
    {
        if constexpr (copy_whole)
        {
            return typename TOps::int_type{};
        }
        else
        {
            return empty_type{};
        }
    }
    using whole_value_type = decltype(whole_value());
    template <typename U = TOps>
    using whole_type =
        regbitfield<typename U::int_type, U, ACCESS, OFFSET, OFFSET + total_bits - 1>;

    /// whether the items can be read (of a volatile owner if VOLATILE)
    template <bool VOLATILE>
    static constexpr bool reads_items =
        is_readable<access_rights> and
        ReadsItems<TOps, T, ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_SIZE, VOLATILE>;
    /// whether the items can be written (of a volatile owner if VOLATILE):
    /// write-once storage is written whole, its fields only on a (non-volatile) copy
    template <bool VOLATILE>
    static constexpr bool writes_items =
        is_writeable<access_rights> and not(VOLATILE and is_once<access_rights>) and
        WritesItems<TOps, T, ITEM_SIZE, ITEM_COUNT, OFFSET, ITEM_SIZE, VOLATILE>;
    /// whether all items can be read at once, as an integer
    template <bool VOLATILE>
    static constexpr bool reads_whole =
        copy_whole and is_readable<access_rights> and
        ReadsField<TOps, typename TOps::int_type, OFFSET, OFFSET + total_bits - 1, VOLATILE>;
    /// whether all items can be written at once, from an integer
    template <bool VOLATILE>
    static constexpr bool writes_whole =
        copy_whole and is_writeable<access_rights> and not(VOLATILE and is_once<access_rights>) and
        WritesField<TOps, typename TOps::int_type, OFFSET, OFFSET + total_bits - 1, VOLATILE>;
    /// whether the set can be copied from a (non-volatile) set
    template <bool VOLATILE>
    static constexpr bool copies = is_readwrite<access_rights> and
                                   (copy_whole ? (reads_whole<false> and writes_whole<VOLATILE>)
                                               : (reads_items<false> and writes_items<VOLATILE>));

  public:
    /// @brief  Assigns all items at once, from an integer holding the items
    ///         (item 0 in the least significant bits), e.g. a multi-bit value split into bits.
    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(whole_value_type value)
        requires(writes_whole<false>)
    {
        detail::descriptor_cast<whole_type<>>(*this) = value;
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
    }
    // clang-format off
    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(whole_value_type value) volatile
        requires(writes_whole<true>)
    {
        detail::descriptor_cast<whole_type<>>(*this) = value;
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
    }
    // clang-format on
    /// @return all items at once, as an integer (item 0 in the least significant bits)
    operator whole_value_type() const
        requires(reads_whole<false>)
    {
        return detail::descriptor_cast<whole_type<>>(*this);
    }
    // clang-format off
    operator whole_value_type() const volatile
        requires(reads_whole<true>)
    {
        return detail::descriptor_cast<whole_type<>>(*this);
    }
    // clang-format on

    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(const regbitfieldset & other)
        requires(copies<false>)
    {
        if constexpr (copy_whole)
        {
            detail::descriptor_cast<whole_type<>>(*this) =
                detail::descriptor_cast<whole_type<>>(other);
            return BITFILLED_ASSIGN_RETURN_EXPR(detail::descriptor_cast<whole_type<>>(*this));
        }
        else
        {
            for (std::size_t i = 0; i < ITEM_COUNT; ++i)
            {
                TOps::set_item(
                    detail::descriptor_cast<props_type>(*this), i,
                    TOps::template get_item<T>(detail::descriptor_cast<props_type>(other), i));
            }
            return BITFILLED_ASSIGN_RETURN_EXPR(*this);
        }
    }
    // clang-format off
    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(const regbitfieldset& other) volatile
        requires(copies<true>)
    {
        if constexpr (copy_whole)
        {
            detail::descriptor_cast<whole_type<>>(*this) =
                detail::descriptor_cast<whole_type<>>(other);
            return BITFILLED_ASSIGN_RETURN_EXPR(detail::descriptor_cast<whole_type<>>(*this));
        }
        else
        {
            for (std::size_t i = 0; i < ITEM_COUNT; ++i)
            {
                TOps::set_item(
                    detail::descriptor_cast<props_type>(*this), i,
                    TOps::template get_item<T>(detail::descriptor_cast<props_type>(other), i));
            }
            return BITFILLED_ASSIGN_RETURN_EXPR(*this);
        }
    }
    // clang-format on
    auto operator[](std::size_t pos) const
        requires(reads_items<false>)
    {
        return TOps::template get_item<T>(detail::descriptor_cast<props_type>(*this), pos);
    }
    // clang-format off
    auto operator[](std::size_t pos) const volatile
        requires(reads_items<true>)
    {
        return TOps::template get_item<T>(detail::descriptor_cast<props_type>(*this), pos);
    }
    // clang-format on
    auto operator[](std::size_t pos)
        requires(writes_items<false>)
    {
        return regbitfield_reference<regbitfieldset>{detail::descriptor_cast<props_type>(*this),
                                                     pos};
    }
    // clang-format off
    auto operator[](std::size_t pos) volatile
        requires(writes_items<true>)
    {
        return regbitfield_reference<regbitfieldset, true>{
            detail::descriptor_cast<props_type>(*this), pos};
    }
    // clang-format on

#ifndef _MSC_VER
  private:
    /// @return the reference to the item in its atomic word, with the given access rights
    template <enum access RIGHTS, typename TSelf>
    static BITFILLED_ALWAYS_INLINE auto located_item(TSelf& self, std::size_t pos)
    {
        return detail::make_atomic_field<T, ITEM_SIZE, RIGHTS>(
            TOps::locate(detail::descriptor_cast<props_type>(self), pos));
    }
    /// whether all items are in one atomic word, and can be read, written, or both
    static constexpr bool atomic_reads_whole =
        is_readable<access_rights> and LocatesField<TOps, const whole_props_type>;
    static constexpr bool atomic_writes_whole =
        is_writeable<access_rights> and LocatesField<TOps, whole_props_type>;
    /// @return the reference to all items in their atomic word, as a single integer field
    template <typename TSelf>
    static auto located_whole(TSelf& self)
    {
        return detail::make_atomic_field<typename TOps::int_type, total_bits, access_rights>(
            TOps::locate(detail::descriptor_cast<whole_props_type>(self)));
    }

  public:
    /// @return the reference to an item of a set in atomic storage, which has its named operations
    ///         (only `load()` through a const set), see @ref atomic_field
    BITFILLED_ALWAYS_INLINE auto operator[](std::size_t pos)
        requires(LocatesItems<TOps, props_type>)
    {
        return located_item<access_rights>(*this, pos);
    }
    BITFILLED_ALWAYS_INLINE auto operator[](std::size_t pos) const
        requires(LocatesItems<TOps, const props_type>)
    {
        return located_item<access_rights & access::read>(*this, pos);
    }
    /// @return all items of a set in one atomic word at one point in time, as an integer
    ///         (item 0 in the least significant bits)
    [[nodiscard]] auto load(std::memory_order order = std::memory_order_seq_cst) const
        requires atomic_reads_whole
    {
        return located_whole(*this).load(order);
    }
    /// @brief  Writes all items of a set in one atomic word at once, from an integer.
    void store(TOps::int_type items, std::memory_order order = std::memory_order_seq_cst)
        requires atomic_writes_whole
    {
        located_whole(*this).store(items, order);
    }
    /// @brief  Writes all items of a set in one atomic word at once, e.g. `events.exchange(0)`
    ///         takes all pending events.
    /// @return their previous values, as an integer
    auto exchange(TOps::int_type items, std::memory_order order = std::memory_order_seq_cst)
        requires(atomic_reads_whole and atomic_writes_whole)
    {
        return located_whole(*this).exchange(items, order);
    }
#endif // _MSC_VER

  private:
    using action_bits = detail::write_action_bits<TOps, ACTION>;
    static constexpr auto set_bits() noexcept
    {
        using int_type = TOps::int_type;
        using whole_props = bitfield_props<OFFSET, OFFSET + total_bits - 1>;
        return whole_props::position_field(static_cast<int_type>(~int_type{}));
    }
    static constexpr bool action_valid() noexcept
    {
        if constexpr (ACTION == write_action::none)
        {
            return true;
        }
        else
        {
            return action_bits::template valid<set_bits()>();
        }
    }
    static_assert(action_valid(),
                  "a bit field set with a write action must lie within the ONE_TO or ZERO_TO bits");
    static constexpr T item_trigger() noexcept
    {
        // all items have the same trigger value, take the first
        using item_props = bitfield_props<OFFSET, OFFSET + ITEM_SIZE - 1>;
        return static_cast<T>(item_props::extract_field(action_bits::template trigger<set_bits()>()));
    }
    static constexpr auto whole_trigger() noexcept
    {
        using whole_props = bitfield_props<OFFSET, OFFSET + total_bits - 1>;
        return whole_props::extract_field(action_bits::template trigger<set_bits()>());
    }
    template <enum write_action A, bool VOLATILE>
    static constexpr bool acts_on_item = (ACTION == A) and writes_items<VOLATILE>;
    template <enum write_action A, bool VOLATILE>
    static constexpr bool acts_on_all = (ACTION == A) and writes_whole<VOLATILE>;

  public:
    /// @brief  Writes the trigger value of the clear action to one item, or to all items.
    void clear(std::size_t pos)
        requires(acts_on_item<write_action::clear, false>)
    {
        (*this)[pos] = item_trigger();
    }
    void clear(std::size_t pos) volatile
        requires(acts_on_item<write_action::clear, true>)
    {
        (*this)[pos] = item_trigger();
    }
    void clear()
        requires(acts_on_all<write_action::clear, false>)
    {
        *this = whole_trigger();
    }
    void clear() volatile
        requires(acts_on_all<write_action::clear, true>)
    {
        *this = whole_trigger();
    }
    /// @brief  Writes the trigger value of the set action to one item, or to all items.
    void set(std::size_t pos)
        requires(acts_on_item<write_action::set, false>)
    {
        (*this)[pos] = item_trigger();
    }
    void set(std::size_t pos) volatile
        requires(acts_on_item<write_action::set, true>)
    {
        (*this)[pos] = item_trigger();
    }
    void set()
        requires(acts_on_all<write_action::set, false>)
    {
        *this = whole_trigger();
    }
    void set() volatile
        requires(acts_on_all<write_action::set, true>)
    {
        *this = whole_trigger();
    }
    /// @brief  Writes the trigger value of the toggle action to one item, or to all items.
    void toggle(std::size_t pos)
        requires(acts_on_item<write_action::toggle, false>)
    {
        (*this)[pos] = item_trigger();
    }
    void toggle(std::size_t pos) volatile
        requires(acts_on_item<write_action::toggle, true>)
    {
        (*this)[pos] = item_trigger();
    }
    void toggle()
        requires(acts_on_all<write_action::toggle, false>)
    {
        *this = whole_trigger();
    }
    void toggle() volatile
        requires(acts_on_all<write_action::toggle, true>)
    {
        *this = whole_trigger();
    }

    // TODO: iterators, reverse iterators
    // TODO: initializer list constructor
};

/// @brief  The bitfield is a shortcut to define bitfields in variables.
template <typename T, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET = 0>
using bitfieldset = regbitfieldset<T, TOps, access::readwrite, ITEM_SIZE, ITEM_COUNT, OFFSET>;

/// @brief  Reads a bit field as its value type. Generic code (e.g. test frameworks) takes its
///         arguments by value or copies them, which the bit field descriptors don't allow.
template <typename F>
    requires ReadableField<const F>
detail::field_value_t<F> value_of(const F& field)
{
    return static_cast<detail::field_value_t<F>>(field);
}

} // namespace bitfilled
