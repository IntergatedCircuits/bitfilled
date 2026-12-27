// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <array>
#include <cstddef>
#include <utility>
#include "bitfilled/access.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/bits.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/macros.hpp"
#include "bitfilled/mmreg.hpp" // IWYU pragma: keep (the register type of the macros)
#include "bitfilled/span_props.hpp"
#include <type_traits>

/// @file
/// @brief  Register arrays (@ref mmreg_array), and bit field sets whose items span the registers
///         of a register array (@ref regbitfieldspan), e.g. the STM32 GPIO alternate functions:
/// @code
///         struct afr : BF_MMREGARRAY(std::uint32_t, rw, 2) {
///             BF_OWNER(afr);
///             BF_MMREGBITSPAN(af_e, rw, 4, 16, 0, 8) AFSEL; // 16 items of 4 bits, 8 per register
///         } AFR;
///         GPIOA.AFR.AFSEL[pin] = af_e::AF7; // one read-modify-write of AFR[pin / 8]
/// @endcode

// On MSVC bit fields are `__declspec(property)` accessors of their owner, which can't span
// registers (and registers aren't supported there).
#ifndef _MSC_VER

namespace bitfilled
{
template <typename REG, std::size_t N>
    requires(BitfieldStorage<REG> and (N > 0))
struct mmreg_array;

/// @brief  The bit field operations of a register array (see @ref mmreg_array), the storage of
///         bit field spans (@ref regbitfieldspan) and group arrays spanning registers
///         (@ref regbitfieldgroups).
/// @details An item access finds the register that holds the item, and the item's index in it.
///          Then the register's own operations access the item, as an item of a bit field set of
///          the register. So write-action bits, zero-fill bits, write-once rules and bit-band
///          apply as for a set in one register, and an item access is an access to one register.
///          The bounds (`storage_bits()`, `int_type`), access rights and write-action masks are
///          those of one register, which is how the items of a register are checked.
/// @tparam REG: the register type of the array
/// @tparam N: the number of registers
template <typename REG, std::size_t N>
struct span_ops
{
    /// @brief  The register array, which holds the registers.
    using array_type = mmreg_array<REG, N>;
    /// @brief  The bit field operations of a register.
    using reg_ops = REG::bf_ops;
    using int_type = reg_ops::int_type;

    /// @return the number of registers
    static constexpr std::size_t reg_count() { return N; }
    /// @return the number of bits of a register, which bound the items of a register
    static constexpr std::size_t storage_bits() { return reg_ops::storage_bits(); }
    /// @return the access rights of the registers
    static constexpr enum access access()
        requires DefinesAccess<reg_ops>
    {
        return reg_ops::access();
    }
    /// @return the bits of a register where writing 1 triggers an action
    static constexpr int_type one_to_mask()
        requires requires { reg_ops::one_to_mask(); }
    {
        return reg_ops::one_to_mask();
    }
    /// @return the bits of a register where writing 0 triggers an action
    static constexpr int_type zero_to_mask()
        requires requires { reg_ops::zero_to_mask(); }
    {
        return reg_ops::zero_to_mask();
    }

    /// @return the register values that a composed value starts from (see @ref builder_t)
    static constexpr std::array<int_type, N> initial_value()
        requires ComposingOps<reg_ops>
    {
        std::array<int_type, N> values{};
        values.fill(reg_ops::initial_value());
        return values;
    }
    /// @brief  Inserts an item's value in composed register values, without accessing memory.
    template <typename TProps>
        requires(detail::span_props<TProps> and ComposingOps<reg_ops>)
    static constexpr void compose_item(std::array<int_type, N>& values, TProps /*props*/,
                                       std::size_t index, int_type value)
    {
        TProps::check_index(index);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
        reg_ops::compose_item(values[TProps::reg_of(index)], typename TProps::local_props{},
                              TProps::local_of(index), value);
    }

  private:
    /// @return the register at reg_index of the array, viewed as the descriptor TLocal of the
    ///         register (with the cv-qualifiers of the span's descriptor)
    template <typename TLocal, typename TProps>
    static copy_cv_t<TProps&, TLocal> reg_view(TProps& props, std::size_t reg_index)
    {
        auto& array = detail::descriptor_owner<array_type>(props);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
        return detail::descriptor_cast<TLocal>(array.regs[reg_index]);
    }

  public:
    /// @brief  Writes an item: item `local_of(index)` of register `reg_of(index)`.
    template <typename TProps, typename TVal>
        requires(detail::span_props<TProps> and
                 WritesItemsAt<reg_ops, TVal, typename std::remove_cv_t<TProps>::local_props,
                               std::is_volatile_v<TProps>>)
    static BITFILLED_ALWAYS_INLINE void set_item(TProps& props, std::size_t index, TVal value)
    {
        using span = std::remove_cv_t<TProps>;
        span::check_index(index);
        reg_ops::set_item(reg_view<typename span::local_props>(props, span::reg_of(index)),
                          span::local_of(index), value);
    }
    /// @brief  Reads an item: item `local_of(index)` of register `reg_of(index)`.
    template <typename TVal, typename TProps>
        requires(detail::span_props<TProps> and
                 ReadsItemsAt<reg_ops, TVal, typename std::remove_cv_t<TProps>::local_props,
                              std::is_volatile_v<TProps>>)
    static BITFILLED_ALWAYS_INLINE TVal get_item(TProps& props, std::size_t index)
    {
        using span = std::remove_cv_t<TProps>;
        span::check_index(index);
        return reg_ops::template get_item<TVal>(
            reg_view<typename span::local_props>(props, span::reg_of(index)),
            span::local_of(index));
    }

    /// @brief  Writes all items of a block, as one field of its register.
    template <std::size_t BLOCK, typename TProps, typename TVal>
        requires detail::span_props<TProps>
    static void set_block(TProps& props, TVal value)
    {
        using span = std::remove_cv_t<TProps>;
        reg_ops::set_field(
            reg_view<typename span::template block_props<BLOCK>>(props, span::reg_of_block(BLOCK)),
            value);
    }
    /// @brief  Reads all items of a block, as one field of its register.
    template <typename TVal, std::size_t BLOCK, typename TProps>
        requires detail::span_props<TProps>
    static TVal get_block(TProps& props)
    {
        using span = std::remove_cv_t<TProps>;
        return reg_ops::template get_field<TVal>(
            reg_view<typename span::template block_props<BLOCK>>(props, span::reg_of_block(BLOCK)));
    }
};

/// @brief  The bit field operations of the fields of one register of a register array, which
///         only that register has (e.g. `L` of the STM32F4 `ADC.SQR1`, beside the SQ span), see
///         @ref BF_MMREGBITS_AT.
/// @details The fields are fields of the register REG_INDEX, declared with its own bit numbers,
///          and accessed by the register's operations, so the register's checks (range, value
///          type, access rights, write-action bits), write algorithm and bit-band apply to them
///          unchanged. Their descriptors are members of the array owner, which copies them.
/// @tparam TOps: the bit field operations of the array owner (@ref span_ops)
/// @tparam REG_INDEX: the index of the register in the array
template <SpanOps TOps, std::size_t REG_INDEX>
    requires(REG_INDEX < TOps::reg_count())
struct reg_at_ops
{
    /// @brief  The array owner, which copies the fields.
    using owner_type = detail::owner_of<TOps>::type;
    using array_type = TOps::array_type;
    /// @brief  The bit field operations of the register.
    using reg_ops = TOps::reg_ops;
    using int_type = reg_ops::int_type;

    /// @return the index of the register in the array
    static constexpr std::size_t reg_index() { return REG_INDEX; }
    /// @return the number of bits of the register, which bound its fields
    static constexpr std::size_t storage_bits() { return reg_ops::storage_bits(); }
    /// @return the number of bits of the registers before this one, so that the fields of
    ///         different registers don't overlap when composing values (see @ref builder_t)
    static constexpr std::size_t bit_base() { return REG_INDEX * storage_bits(); }
    /// @return the access rights of the register
    static constexpr enum access access()
        requires DefinesAccess<reg_ops>
    {
        return reg_ops::access();
    }
    /// @return the bits of the register where writing 1 triggers an action
    static constexpr int_type one_to_mask()
        requires requires { reg_ops::one_to_mask(); }
    {
        return reg_ops::one_to_mask();
    }
    /// @return the bits of the register where writing 0 triggers an action
    static constexpr int_type zero_to_mask()
        requires requires { reg_ops::zero_to_mask(); }
    {
        return reg_ops::zero_to_mask();
    }

    /// @return the register values that a composed value starts from (see @ref builder_t)
    static constexpr auto initial_value()
        requires ComposingOps<TOps>
    {
        return TOps::initial_value();
    }
    /// @brief  Inserts a field's value in the register's composed value, without accessing memory.
    template <typename TValues, typename TProps>
        requires requires(int_type& value, TProps props) {
            reg_ops::compose_field(value, props, int_type{});
        }
    static constexpr void compose_field(TValues& values, TProps props, int_type value)
    {
        reg_ops::compose_field(std::get<REG_INDEX>(values), props, value);
    }
    /// @brief  Inserts an item's value in the register's composed value, without accessing memory.
    template <typename TValues, typename TProps>
        requires requires(int_type& value, TProps props) {
            reg_ops::compose_item(value, props, std::size_t{}, int_type{});
        }
    static constexpr void compose_item(TValues& values, TProps props, std::size_t index,
                                       int_type value)
    {
        reg_ops::compose_item(std::get<REG_INDEX>(values), props, index, value);
    }

  private:
    /// @return the register, viewed as the descriptor TProps of the register (with the
    ///         cv-qualifiers of the field's descriptor)
    template <typename TProps>
    static BITFILLED_ALWAYS_INLINE copy_cv_t<TProps&, std::remove_cv_t<TProps>>
    reg_view(TProps& props)
    {
        auto& array = detail::descriptor_owner<array_type>(props);
        return detail::descriptor_cast<std::remove_cv_t<TProps>>(array[REG_INDEX]);
    }

  public:
    // each accessor is available where the register's operations provide it

    /// @brief  Writes a field of the register.
    template <typename TProps, typename TVal>
        requires requires(TProps& props, TVal value) { reg_ops::set_field(props, value); }
    static BITFILLED_ALWAYS_INLINE void set_field(TProps& props, TVal value)
    {
        reg_ops::set_field(reg_view(props), value);
    }
    /// @brief  Reads a field of the register.
    template <typename TVal, typename TProps>
        requires requires(TProps& props) { reg_ops::template get_field<TVal>(props); }
    static BITFILLED_ALWAYS_INLINE TVal get_field(TProps& props)
    {
        return reg_ops::template get_field<TVal>(reg_view(props));
    }
    /// @brief  Writes an item of a bit field set of the register.
    template <typename TProps, typename TVal>
        requires requires(TProps& props, std::size_t index, TVal value) {
            reg_ops::set_item(props, index, value);
        }
    static BITFILLED_ALWAYS_INLINE void set_item(TProps& props, std::size_t index, TVal value)
    {
        reg_ops::set_item(reg_view(props), index, value);
    }
    /// @brief  Reads an item of a bit field set of the register.
    template <typename TVal, typename TProps>
        requires requires(TProps& props, std::size_t index) {
            reg_ops::template get_item<TVal>(props, index);
        }
    static BITFILLED_ALWAYS_INLINE TVal get_item(TProps& props, std::size_t index)
    {
        return reg_ops::template get_item<TVal>(reg_view(props), index);
    }
};

/// @brief  mmreg_array is an array of N registers of type REG, which is the storage of bit field
///         sets spanning the registers (@ref regbitfieldspan, declared with
///         @ref BF_MMREGBITSPAN), and of group arrays spanning them (@ref BF_MMREGGROUPS).
/// @details It has the size of `REG[N]`, so it can replace such an array in a register map.
///          Its registers are accessed by `operator[]`, with the array's cv-qualifiers, e.g. to
///          write a whole register (`GPIOA.AFR[1] = 0;`), or to use the fields of REG.
///          Like a register, it is copied (into a RAM copy of a volatile array, or back) register
///          by register, if REG can be copied.
///          Declare the owner with @ref BF_MMREGARRAY (registers of an integer type),
///          @ref BF_MMREGARRAY_MODWRITE (with write-action bits) or @ref BF_REGARRAY (of a
///          register type), followed by @ref BF_OWNER or @ref BF_COPY_SUPERCLASS.
/// @tparam REG: the register type, e.g. an @ref mmreg, or a class derived from one
/// @tparam N: the number of registers
template <typename REG, std::size_t N>
    requires(BitfieldStorage<REG> and (N > 0))
struct mmreg_array
{
    using superclass = mmreg_array;
    using reg_type = REG;
    using value_type = REG::value_type;
    using bf_ops = span_ops<REG, N>;

  private:
    friend span_ops<REG, N>;
    // a C array, as std::array has no volatile element access
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,hicpp-avoid-c-arrays,modernize-avoid-c-arrays)
    REG regs[N];

    /// @return a register constructed from its composed value
    static constexpr REG make_reg(value_type value)
    {
        if constexpr (std::is_constructible_v<REG, detail::storage_value_tag, value_type>)
        {
            return REG(detail::storage_value_tag{}, value);
        }
        else
        {
            // an aggregate (BF_OWNER), as in builder_t::construct()
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
            return REG(typename REG::superclass(detail::storage_value_tag{}, value));
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
        }
    }
    template <std::size_t... I>
    constexpr mmreg_array(const std::array<value_type, N>& values,
                          std::index_sequence<I...> /*unused*/)
        : regs{make_reg(std::get<I>(values))...}
    {}

  public:
    /// @return the number of registers
    static constexpr std::size_t size() { return N; }
    /// @return the access rights of the registers
    static constexpr enum access access()
        requires DefinesAccess<REG>
    {
        return REG::access();
    }

    constexpr mmreg_array() = default;
    /// @brief  Takes the register values composed from bit field values (see @ref builder_t).
    constexpr mmreg_array(detail::storage_value_tag /*unused*/,
                          const std::array<value_type, N>& values)
        : mmreg_array(values, std::make_index_sequence<N>{})
    {}

    // copied register by register, if REG can be copied; registers can't be moved (mmreg), so
    // the moves are defined as deleted, which overload resolution ignores in favour of the copies
    ~mmreg_array() = default;
    constexpr mmreg_array(const mmreg_array&) = default;
    constexpr mmreg_array& operator=(const mmreg_array&) = default;
    constexpr mmreg_array(mmreg_array&&) = default;
    constexpr mmreg_array& operator=(mmreg_array&&) = default;

    /// @brief  Stores a (non-volatile) copy in the registers, register by register
    ///         (e.g. write-once registers, after their fields have been set on the copy).
    // copying register by register is safe for self-assignment
    // clang-format off
    // NOLINTNEXTLINE(bugprone-unhandled-self-assignment)
    constexpr void operator=(const mmreg_array& other) volatile
        requires std::is_assignable_v<volatile REG&, const REG&>
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
            regs[i] = other.regs[i];
        }
    }
    // clang-format on
    /// @brief  Takes a snapshot of the registers, with one read of each register.
    // NOLINTNEXTLINE(bugprone-unhandled-self-assignment)
    constexpr mmreg_array& operator=(const volatile mmreg_array& other)
        requires std::is_assignable_v<REG&, const volatile REG&>
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
            regs[i] = other.regs[i];
        }
        return *this;
    }

    /// @return the register at index, which is checked with @ref BITFILLED_ASSERT
    constexpr BITFILLED_ALWAYS_INLINE REG& operator[](std::size_t index)
    {
        BITFILLED_ASSERT(index < N);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
        return regs[index];
    }
    constexpr BITFILLED_ALWAYS_INLINE const REG& operator[](std::size_t index) const
    {
        BITFILLED_ASSERT(index < N);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
        return regs[index];
    }
    constexpr BITFILLED_ALWAYS_INLINE volatile REG& operator[](std::size_t index) volatile
    {
        BITFILLED_ASSERT(index < N);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
        return regs[index];
    }
    constexpr BITFILLED_ALWAYS_INLINE const volatile REG& operator[](std::size_t index) const
        volatile
    {
        BITFILLED_ASSERT(index < N);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
        return regs[index];
    }
};

/// @brief  The regbitfieldspan class is an access-constrained bit field set whose items span the
///         registers of its register array owner (@ref mmreg_array), REG_ITEMS items per register.
/// @details Like @ref regbitfieldset, it is a stateless descriptor with the same construction and
///          copy restrictions. Its items are accessed by operator[], which returns the item value
///          for read-only spans, and a @ref regbitfield_reference proxy for writeable spans.
///          An item access is an access to the register that holds the item, by the register's
///          own operations (see @ref span_ops).
///          There is no conversion to or from an integer holding all items, as there generally
///          isn't one. Copy assignment from another span, and the action functions for all items
///          (e.g. `clear()`), write register by register, so they aren't atomic. They write the
///          items of a register at once, when the items are adjacent (STRIDE == ITEM_SIZE), and
///          the action functions for all items are only available then.
/// @tparam T: the value type of an item
/// @tparam TOps: the bit field operations of the owner (@ref span_ops)
/// @tparam ACCESS: the access rights of the items
/// @tparam ORDER: the order of the registers that hold the items (first, so that the macros
///         @ref BF_MMREGBITSPAN and @ref BF_MMREGBITSPAN_REVERSE select it, and keep the
///         STRIDE optional)
/// @tparam ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS, STRIDE: the location of the items,
///         see @ref regbitfieldspan_props
/// @tparam ACTION: the write action of the items (as of @ref regbitfieldset)
template <BitfieldValue T, FieldOps TOps, enum access ACCESS, enum span_order ORDER,
          std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t REG_ITEMS,
          std::size_t STRIDE = ITEM_SIZE, enum write_action ACTION = write_action::none>
    requires(DefinableSpan<T, TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS, STRIDE> and
             ((ACTION == write_action::none) or WriteActionOps<TOps>))
struct regbitfieldspan
{
  private:
    static constexpr enum access access_rights = effective_access<ACCESS, TOps>;

    // only the owner class may copy the descriptor, as part of copying itself
    friend detail::owner_of<TOps>::type;
    explicit constexpr regbitfieldspan(const regbitfieldspan&) = default;
    // spans that can't be copied by value are skipped when the owner is copy assigned,
    // the owner's storage copy carries their bits
    regbitfieldspan& operator=(const regbitfieldspan&)
        requires(!is_readwrite<access_rights>)
    = default;

  public:
    using value_type = T;
    using ops_type = TOps;
    using props_type =
        regbitfieldspan_props<ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS, STRIDE, ORDER>;
    static constexpr bool dynamic_index = true;

    /// @return the effective access rights (the field's declared rights, limited by the storage's)
    static constexpr enum access access() { return access_rights; }
    /// @return the number of items
    static constexpr std::size_t size() { return ITEM_COUNT; }
    /// @return the number of items per register
    static constexpr std::size_t reg_items() { return REG_ITEMS; }

    constexpr regbitfieldspan() = default;

    ~regbitfieldspan() = default;
    regbitfieldspan(regbitfieldspan&) = delete;
    regbitfieldspan(regbitfieldspan&&) = delete;
    regbitfieldspan& operator=(regbitfieldspan&&) = delete;

    /// @return an item's value, for constructing the owner from field values, called on the
    ///         owner's builder: `builder<reg>.SPAN(index, value)` (see @ref builder_t)
    /// @details Only available on const owners, like the call operator of @ref regbitfield.
    ///          The index is checked by @ref BITFILLED_ASSERT when the value is composed
    ///          (a compile error in a constant expression).
    [[nodiscard]] constexpr item_init<regbitfieldspan> operator()(std::size_t index, T value) const
        requires(is_writeable<access_rights>)
    {
        return {.index = index, .value = static_cast<TOps::int_type>(value)};
    }
    template <typename... TArgs>
    void operator()(TArgs&&...) = delete;

  private:
    using int_type = TOps::int_type;
    using local_props = props_type::local_props;
    // the items of a register are adjacent, so they can be written at once
    static constexpr bool adjacent = (STRIDE == ITEM_SIZE);
    // all items of block 0, the largest block, as one field
    using block0_props = props_type::template block_props<0>;

    /// whether the items can be read (of a volatile owner if VOLATILE)
    template <bool VOLATILE>
    static constexpr bool reads_items =
        is_readable<access_rights> and ReadsItemsAt<TOps, T, props_type, VOLATILE>;
    /// whether the items can be written (of a volatile owner if VOLATILE):
    /// write-once storage is written whole, its fields only on a (non-volatile) copy
    template <bool VOLATILE>
    static constexpr bool writes_items =
        is_writeable<access_rights> and not(VOLATILE and is_once<access_rights>) and
        WritesItemsAt<TOps, T, props_type, VOLATILE>;
    /// whether the items of each register can be read at once (every block is within block 0)
    template <bool VOLATILE>
    static constexpr bool reads_blocks =
        adjacent and is_readable<access_rights> and
        ReadsField<typename TOps::reg_ops, int_type, block0_props::offset(),
                   block0_props::offset() + block0_props::size_bits() - 1, VOLATILE>;
    /// whether the items of each register can be written at once
    template <bool VOLATILE>
    static constexpr bool writes_blocks =
        adjacent and is_writeable<access_rights> and not(VOLATILE and is_once<access_rights>) and
        WritesField<typename TOps::reg_ops, int_type, block0_props::offset(),
                    block0_props::offset() + block0_props::size_bits() - 1, VOLATILE>;
    /// whether the span can be copied from a (non-volatile) span
    template <bool VOLATILE>
    static constexpr bool copies = is_readwrite<access_rights> and
                                   (adjacent ? (reads_blocks<false> and writes_blocks<VOLATILE>)
                                             : (reads_items<false> and writes_items<VOLATILE>));

    /// @brief  Copies the items of OTHER, register by register when the items are adjacent,
    ///         otherwise item by item.
    template <typename TSelf>
    static void copy_items(TSelf& self, const regbitfieldspan& other)
    {
        auto& to = detail::descriptor_cast<props_type>(self);
        const auto& from = detail::descriptor_cast<props_type>(other);
        if constexpr (adjacent)
        {
            [&]<std::size_t... BLOCK>(std::index_sequence<BLOCK...> /*unused*/)
            {
                (TOps::template set_block<BLOCK>(to,
                                                 TOps::template get_block<int_type, BLOCK>(from)),
                 ...);
            }(std::make_index_sequence<props_type::reg_count>{});
        }
        else
        {
            for (std::size_t i = 0; i < ITEM_COUNT; ++i)
            {
                TOps::set_item(to, i, TOps::template get_item<T>(from, i));
            }
        }
    }

  public:
    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(const regbitfieldspan & other)
        requires(copies<false>)
    {
        copy_items(*this, other);
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
    }
    // clang-format off
    BITFILLED_ASSIGN_RETURN_DECL(auto&)
    operator=(const regbitfieldspan& other) volatile
        requires(copies<true>)
    {
        copy_items(*this, other);
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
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
        return regbitfield_reference<regbitfieldspan>{detail::descriptor_cast<props_type>(*this),
                                                      pos};
    }
    // clang-format off
    auto operator[](std::size_t pos) volatile
        requires(writes_items<true>)
    {
        return regbitfield_reference<regbitfieldspan, true>{
            detail::descriptor_cast<props_type>(*this), pos};
    }
  // clang-format on

  private : using action_bits = detail::write_action_bits<TOps, ACTION>;
    /// @return the bits of the items of a register (those of block 0, the largest block),
    ///         all registers have the same write-action masks
    static constexpr int_type item_bits() noexcept
    {
        int_type bits{};
        for (std::size_t i = 0; i < props_type::block_items; ++i)
        {
            bits |= local_props::position_field(static_cast<int_type>(~int_type{}), i);
        }
        return bits;
    }
    static constexpr bool action_valid() noexcept
    {
        if constexpr (ACTION == write_action::none)
        {
            return true;
        }
        else
        {
            return action_bits::template valid<item_bits()>();
        }
    }
    static_assert(action_valid(), "a bit field span with a write action must lie within the "
                                  "ONE_TO or ZERO_TO bits of its registers");
    static constexpr T item_trigger() noexcept
    {
        // all items have the same trigger value, take the first
        return static_cast<T>(
            local_props::extract_field(action_bits::template trigger<item_bits()>(), 0));
    }
    /// @brief  Writes the trigger value of the action to all items, register by register.
    template <typename TSelf>
    static void trigger_all(TSelf& self)
    {
        auto& props = detail::descriptor_cast<props_type>(self);
        [&]<std::size_t... BLOCK>(std::index_sequence<BLOCK...> /*unused*/)
        {
            (TOps::template set_block<BLOCK>(props,
                                             props_type::template block_props<BLOCK>::extract_field(
                                                 action_bits::template trigger<item_bits()>())),
             ...);
        }(std::make_index_sequence<props_type::reg_count>{});
    }
    template <enum write_action A, bool VOLATILE>
    static constexpr bool acts_on_item = (ACTION == A) and writes_items<VOLATILE>;
    template <enum write_action A, bool VOLATILE>
    static constexpr bool acts_on_all = (ACTION == A) and writes_blocks<VOLATILE>;

  public:
    /// @brief  Writes the trigger value of the clear action to one item, or to all items.
    void clear(std::size_t pos)
        requires(acts_on_item<write_action::clear, false>)
    {
        (*this)[pos] = item_trigger();
    }
    void clear(std::size_t pos) volatile requires(acts_on_item<write_action::clear, true>) {
        (*this)[pos] = item_trigger();
    } void clear()
        requires(acts_on_all<write_action::clear, false>)
    {
        trigger_all(*this);
    }
    void clear() volatile requires(acts_on_all<write_action::clear, true>) { trigger_all(*this); }
    /// @brief  Writes the trigger value of the set action to one item, or to all items.
    void set(std::size_t pos)
        requires(acts_on_item<write_action::set, false>)
    {
        (*this)[pos] = item_trigger();
    }
    void set(std::size_t pos) volatile requires(acts_on_item<write_action::set, true>) {
        (*this)[pos] = item_trigger();
    } void set()
        requires(acts_on_all<write_action::set, false>)
    {
        trigger_all(*this);
    }
    void set() volatile requires(acts_on_all<write_action::set, true>) { trigger_all(*this); }
    /// @brief  Writes the trigger value of the toggle action to one item, or to all items.
    void toggle(std::size_t pos)
        requires(acts_on_item<write_action::toggle, false>)
    {
        (*this)[pos] = item_trigger();
    }
    void toggle(std::size_t pos) volatile requires(acts_on_item<write_action::toggle, true>) {
        (*this)[pos] = item_trigger();
    } void toggle()
        requires(acts_on_all<write_action::toggle, false>)
    {
        trigger_all(*this);
    }
    void toggle() volatile requires(acts_on_all<write_action::toggle, true>) { trigger_all(*this); }
};

} // namespace bitfilled

#endif // _MSC_VER
