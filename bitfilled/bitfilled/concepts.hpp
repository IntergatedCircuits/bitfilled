// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include "bitfilled/access.hpp"
#include "bitfilled/size.hpp"
#include <type_traits>

/// @file
/// @brief  The requirements between the layers of bitfilled: on the stored and the bit field value
///         types, on the storage types and their owners, on the bit field operations (the
///         interface between the bit field descriptors and their storage), on the bit ranges of
///         the field definitions, and on the bit field descriptors themselves.
/// @note   On MSVC the bit fields are `__declspec(property)` accessors, not descriptors, and the
///         operations take the owner instead of the location properties, so neither the
///         descriptor concepts (from @ref StatelessField on), nor the accessor concepts
///         (@ref ReadsField, @ref WritesField, @ref ReadsItems, @ref WritesItems,
///         @ref ReadsItemsAt, @ref WritesItemsAt) apply there.

namespace bitfilled
{

// The location properties of the fields, which the operations take (defined in base_ops.hpp).
template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
struct bitfield_props;
template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
struct regbitfieldset_props;

// ---------------------------------------------------------------------------------------------
// values

/// @brief  The integral types that host integers, packed integers and registers store.
template <typename T>
concept Integral = std::is_integral_v<T>;

/// @brief  Bit field values are restricted to the types that standard bit fields support.
template <typename T>
concept BitfieldValue =
    (std::integral<T> or std::is_enum_v<T>) and std::is_same_v<T, std::remove_cv_t<T>>;

// ---------------------------------------------------------------------------------------------
// storage

/// @brief  The storage defines write-action masks (named after SVD's modifiedWriteValues):
///         `one_to_mask` holds the bits where writing 1 triggers an action (and writing 0 has no
///         effect), `zero_to_mask` the bits where writing 0 triggers an action (and writing 1 has
///         no effect).
template <typename T>
concept DefinesWriteActions = requires {
    T::one_to_mask;
    T::zero_to_mask;
};

/// @brief  The storage defines a zero-fill mask: `zero_fill_mask` holds the bits that a field
///         write may write as 0, instead of preserving their current value (e.g. read-only bits,
///         or reserved bits with a reset value of 0).
template <typename T>
concept DefinesZeroFill = requires { T::zero_fill_mask; };

/// @brief  The write-action masks of a register (integers of the same type) are disjoint: a bit
///         can't trigger an action on both 1 and 0, and the zero-fill bits trigger no action
///         (see @ref mmreg).
// The masks are `auto` parameters: Clang (as of 22) ignores a concept with parameters of a
// dependent type (`template <typename T, T ONE_TO, ...>`) in the constraints of a class template.
template <auto ONE_TO, auto ZERO_TO, auto ZERO_FILL = decltype(ONE_TO){}>
concept ValidWriteMasks =
    Integral<decltype(ONE_TO)> and std::same_as<decltype(ONE_TO), decltype(ZERO_TO)> and
    std::same_as<decltype(ONE_TO), decltype(ZERO_FILL)> and ((ONE_TO & ZERO_TO) == 0) and
    (((ONE_TO | ZERO_TO) & ZERO_FILL) == 0);

// ---------------------------------------------------------------------------------------------
// bit field operations

namespace detail
{
/// @brief  The `int_type` of the bit field operations. Operations without it can exchange values of
///         any width.
template <typename TOps>
struct ops_int
{
    using type = std::uint64_t;
};
template <typename TOps>
    requires requires { typename TOps::int_type; }
struct ops_int<TOps>
{
    using type = TOps::int_type;
};
template <typename TOps>
using ops_int_t = ops_int<TOps>::type;

/// @return the `storage_bits()` of the bit field operations. Without it, the storage is as wide as
///         the operations' `int_type`, or unbounded if that is missing too.
template <typename TOps>
constexpr std::size_t ops_storage_bits()
{
    if constexpr (requires { TOps::storage_bits(); })
    {
        return TOps::storage_bits();
    }
    else if constexpr (requires { typename TOps::int_type; })
    {
        return value_bits<typename TOps::int_type>;
    }
    else
    {
        return std::numeric_limits<std::size_t>::max();
    }
}
} // namespace detail

/// @brief  The bit field operations, which the bit field descriptors (@ref regbitfield,
///         @ref regbitfieldset, @ref regbitfieldgroups) use to access the storage of their owner.
/// @details Checked here when present, operations without them are deprecated (the next minor
///          version requires them):
///          - `int_type`: the integral type that the operations exchange whole storage
///            (or whole bit field set) values in, which also bounds the width of a field,
///          - `static constexpr std::size_t storage_bits()`: the number of addressable bits,
///            which bound the bit ranges of the fields (see @ref BitRangeFitsStorage).
///          Optional, and checked here when present:
///          - `static constexpr enum access access()`: the access rights of the storage, which
///            limit the access rights of the fields (see @ref effective_access).
///          Optional, and checked by other concepts:
///          - `owner_type`: the class that may copy the descriptors (see @ref owned_ops),
///          - `one_to_mask()`, `zero_to_mask()`: the write-action bits (@ref WriteActionOps).
///          The accessors are templates of the field's bit range, so they can only be checked for
///          a given field (@ref ReadsField, @ref WritesField, @ref ReadsItems, @ref WritesItems).
///          An accessor is only available if the storage grants the access (e.g. no `set_field`
///          for read-only storage), so they must not be required for every field.
template <typename TOps>
concept FieldOps =
    std::is_class_v<TOps> and std::integral<detail::ops_int_t<TOps>> and
    // the storage width must be a constant expression, as it bounds the field definitions
    (not requires { TOps::storage_bits(); } or
     requires { typename std::integral_constant<std::size_t, TOps::storage_bits()>; }) and
    (detail::ops_storage_bits<TOps>() > 0) and
    (not DefinesAccess<TOps> or
     requires { typename std::integral_constant<enum access, TOps::access()>; });

/// @brief  The bit field operations provide the write-action bits of their storage, which the
///         fields with a write action (e.g. `clear()`) need: `one_to_mask()` and `zero_to_mask()`,
///         as constant `int_type` values.
template <typename TOps>
concept WriteActionOps = FieldOps<TOps> and requires {
    typename std::integral_constant<typename TOps::int_type, TOps::one_to_mask()>;
    typename std::integral_constant<typename TOps::int_type, TOps::zero_to_mask()>;
};

/// @brief  The bit field operations compose storage values from bit field values, without accessing
///         memory, so that an owner can be constructed from its field values in a constant
///         expression (see @ref builder_t): `initial_value()` is the storage value of no fields,
///         `compose_field(storage, props, value)` and `compose_item(storage, props, index, value)`
///         insert a field's or an item's `int_type` value into a (non-const) storage value.
///         The accessors are templates of the field's bit range, so only `initial_value()` is
///         checked here.
template <typename TOps>
concept ComposingOps = FieldOps<TOps> and requires {
    { TOps::initial_value() } -> std::copyable;
    typename std::integral_constant<bool, (TOps::initial_value(), true)>;
};

namespace detail
{
/// @brief  The location properties as the operations take them (volatile for volatile owners).
template <typename TProps, bool VOLATILE>
using ops_param_t = std::conditional_t<VOLATILE, volatile TProps, TProps>;
} // namespace detail

/// @brief  The bit field operations read the field [FIRST_BIT, LAST_BIT] as TVal
///         (of a volatile owner if VOLATILE): `get_field<TVal>(const bitfield_props&)`.
template <typename TOps, typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT,
          bool VOLATILE = false>
concept ReadsField =
    FieldOps<TOps> and
    requires(const detail::ops_param_t<bitfield_props<FIRST_BIT, LAST_BIT>, VOLATILE>& props) {
        { TOps::template get_field<TVal>(props) } -> std::same_as<TVal>;
    };

/// @brief  The bit field operations write the field [FIRST_BIT, LAST_BIT] from TVal
///         (of a volatile owner if VOLATILE): `set_field(bitfield_props&, TVal)`.
template <typename TOps, typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT,
          bool VOLATILE = false>
concept WritesField =
    FieldOps<TOps> and
    requires(detail::ops_param_t<bitfield_props<FIRST_BIT, LAST_BIT>, VOLATILE>& props,
             TVal value) { TOps::set_field(props, value); };

/// @brief  The bit field operations read the items of a bit field set as TVal
///         (of a volatile owner if VOLATILE): `get_item<TVal>(const regbitfieldset_props&, index)`.
template <typename TOps, typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET, std::size_t STRIDE = ITEM_SIZE, bool VOLATILE = false>
concept ReadsItems =
    FieldOps<TOps> and
    requires(const detail::ops_param_t<regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>,
                                       VOLATILE>& props,
             std::size_t index) {
        { TOps::template get_item<TVal>(props, index) } -> std::same_as<TVal>;
    };

/// @brief  The bit field operations write the items of a bit field set from TVal
///         (of a volatile owner if VOLATILE): `set_item(regbitfieldset_props&, index, TVal)`.
template <typename TOps, typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET, std::size_t STRIDE = ITEM_SIZE, bool VOLATILE = false>
concept WritesItems =
    FieldOps<TOps> and
    requires(detail::ops_param_t<regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>,
                                 VOLATILE>& props,
             std::size_t index, TVal value) { TOps::set_item(props, index, value); };

/// @brief  The bit field operations read the items located by TProps (e.g. the items of a
///         @ref regbitfieldspan_props) as TVal (of a volatile owner if VOLATILE):
///         `get_item<TVal>(const TProps&, index)`.
template <typename TOps, typename TVal, typename TProps, bool VOLATILE = false>
concept ReadsItemsAt =
    FieldOps<TOps> and
    requires(const detail::ops_param_t<TProps, VOLATILE>& props, std::size_t index) {
        { TOps::template get_item<TVal>(props, index) } -> std::same_as<TVal>;
    };

/// @brief  The bit field operations write the items located by TProps from TVal
///         (of a volatile owner if VOLATILE): `set_item(TProps&, index, TVal)`.
template <typename TOps, typename TVal, typename TProps, bool VOLATILE = false>
concept WritesItemsAt =
    FieldOps<TOps> and requires(detail::ops_param_t<TProps, VOLATILE>& props, std::size_t index,
                                TVal value) { TOps::set_item(props, index, value); };

/// @brief  The bit field operations of a register array (@ref span_ops): the fields span
///         `reg_count()` registers, each accessed by the register's own operations `reg_ops`,
///         which also bound the fields (`storage_bits()` is the width of one register).
template <typename TOps>
concept SpanOps = FieldOps<TOps> and requires {
    typename TOps::reg_ops;
    typename std::integral_constant<std::size_t, TOps::reg_count()>;
} and FieldOps<typename TOps::reg_ops> and (TOps::reg_count() > 0);

namespace detail
{
/// @brief  A storage to instantiate the bit field operations of a policy with (@ref OpsPolicy).
struct policy_probe
{
    using value_type = std::uint32_t;
    value_type raw;
};
} // namespace detail

/// @brief  A policy of bit field operations, which the storage types take as a parameter
///         (`bitfilled::base`, `bitfilled::bitband<BASE_ADDRESS>`, or a `bf_mmr_ops` selected for
///         a register map): its `bitfield_ops<T, ACCESS>` template provides the @ref FieldOps
///         of the storage T with the access rights ACCESS.
template <typename P>
concept OpsPolicy = requires {
    typename P::template bitfield_ops<detail::policy_probe, access::readwrite>;
} and FieldOps<typename P::template bitfield_ops<detail::policy_probe, access::readwrite>>;

// ---------------------------------------------------------------------------------------------
// storage types and owners

/// @brief  A storage type for bit fields (`host_integer`, `packed_integer`, `bytes`, `mmreg`), or a
///         class derived from one: it names its storage type as `superclass`, and provides the
///         @ref FieldOps of its fields as `bf_ops`.
template <typename T>
concept BitfieldStorage = requires {
    typename T::superclass;
    typename T::bf_ops;
} and std::derived_from<T, typename T::superclass> and FieldOps<typename T::bf_ops>;

/// @brief  An owner of bit fields: the descriptors add no storage to the superclass (which fails if
///         two fields have the same descriptor type), and constructing, copying or destroying the
///         owner executes no bit field code. Non-template owners are checked by @ref BF_OWNER;
///         check class templates with `static_assert(bitfilled::BitfieldOwner<my_type<...>>)`.
template <typename T>
concept BitfieldOwner =
    BitfieldStorage<T> and (sizeof(T) == sizeof(typename T::superclass)) and
    std::is_trivially_destructible_v<T> and
    // write-only registers can't be copied, as their value can't be read
    (std::is_trivially_copy_constructible_v<T> or not std::is_copy_constructible_v<T>);

// ---------------------------------------------------------------------------------------------
// bit field definitions

/// @brief  The bit range [FIRST_BIT, LAST_BIT] is within the storage of the bit field operations.
template <typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept BitRangeFitsStorage =
    FieldOps<TOps> and (FIRST_BIT <= LAST_BIT) and (LAST_BIT < detail::ops_storage_bits<TOps>());

/// @brief  A bit field set of ITEM_COUNT items, each ITEM_SIZE bits wide, starting at OFFSET,
///         with STRIDE bits from the start of one item to the next,
///         is non-empty, and fits within the storage of the bit field operations.
///         (The total size is not computed, as STRIDE * ITEM_COUNT could wrap around.)
template <typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
          std::size_t STRIDE = ITEM_SIZE>
concept ItemsFitStorage =
    FieldOps<TOps> and (ITEM_SIZE > 0) and (ITEM_COUNT > 0) and (STRIDE > 0) and
    (OFFSET < detail::ops_storage_bits<TOps>()) and
    (ITEM_SIZE <= detail::ops_storage_bits<TOps>() - OFFSET) and
    (ITEM_COUNT - 1 <= (detail::ops_storage_bits<TOps>() - OFFSET - ITEM_SIZE) / STRIDE);

/// @brief  COUNT bit field groups, STRIDE bits apart, start within the storage of the bit field
///         operations (the fields of each group are checked against the storage left to them).
template <typename TOps, std::size_t COUNT, std::size_t STRIDE>
concept GroupsFitStorage = FieldOps<TOps> and (COUNT > 0) and (STRIDE > 0) and
                           ((COUNT - 1) <= (detail::ops_storage_bits<TOps>() - 1) / STRIDE);

/// @brief  The value type can represent all bits of the bit range [FIRST_BIT, LAST_BIT].
template <typename T, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept BitRangeFitsValue =
    BitfieldValue<T> and (FIRST_BIT <= LAST_BIT) and (1 + LAST_BIT - FIRST_BIT <= value_bits<T>);

/// @brief  A bit field of value type T over the bit range [FIRST_BIT, LAST_BIT] can be defined
///         with the bit field operations: the range fits in the storage, and its width fits in
///         both the value type and the integer type of the operations.
template <typename T, typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept DefinableField = BitfieldValue<T> and BitRangeFitsStorage<TOps, FIRST_BIT, LAST_BIT> and
                         BitRangeFitsValue<T, FIRST_BIT, LAST_BIT> and
                         BitRangeFitsValue<detail::ops_int_t<TOps>, FIRST_BIT, LAST_BIT>;

/// @brief  A bit field set of value type T can be defined with the bit field operations
///         (see @ref ItemsFitStorage): the items fit in the storage, and the width of an item fits
///         in both the value type and the integer type of the operations.
template <typename T, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET, std::size_t STRIDE = ITEM_SIZE>
concept DefinableItems =
    BitfieldValue<T> and ItemsFitStorage<TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE> and
    BitRangeFitsValue<T, 0, ITEM_SIZE - 1> and
    BitRangeFitsValue<detail::ops_int_t<TOps>, 0, ITEM_SIZE - 1>;

/// @brief  COUNT items (or group array elements), REG_ITEMS of them in each register, fill every
///         register of the register array of the operations, and no more: the last register
///         holds 1 to REG_ITEMS of them, the others REG_ITEMS each.
template <typename TOps, std::size_t COUNT, std::size_t REG_ITEMS>
concept SpansRegisters = SpanOps<TOps> and (COUNT > 0) and (REG_ITEMS > 0) and
                         ((COUNT - 1) / REG_ITEMS == TOps::reg_count() - 1);

/// @brief  A bit field set spanning the registers of a register array can be defined with the
///         register array's operations (see @ref regbitfieldspan): the items fill every register
///         (@ref SpansRegisters), and the REG_ITEMS items of one register are a bit field set of
///         the register (@ref DefinableItems).
template <typename T, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET, std::size_t REG_ITEMS, std::size_t STRIDE = ITEM_SIZE>
concept DefinableSpan = SpansRegisters<TOps, ITEM_COUNT, REG_ITEMS> and
                        DefinableItems<T, TOps, ITEM_SIZE, REG_ITEMS, OFFSET, STRIDE>;

// ---------------------------------------------------------------------------------------------
// bit field descriptors

/// @brief  Every bit field descriptor (field, set, view, group array) is an empty, stateless
///         member of its owner: constructing or destroying it executes no code, and it can't be
///         copied or moved out of its owner, nor constructed from a value, as a detached
///         descriptor would access memory beyond itself.
template <typename F>
concept StatelessField =
    std::is_empty_v<F> and std::is_trivially_default_constructible_v<F> and
    std::is_trivially_destructible_v<F> and not std::is_copy_constructible_v<F> and
    not std::is_constructible_v<F, F&> and not std::is_move_constructible_v<F> and
    not std::is_convertible_v<const F&, F> and not std::is_convertible_v<F&, F> and
    not std::is_move_assignable_v<F> and not std::is_constructible_v<F, int> and
    not std::is_constructible_v<F, bool>;

namespace detail
{
template <typename F>
concept field_descriptor = requires {
    typename F::value_type;
    typename F::ops_type;
    typename F::props_type;
    typename std::integral_constant<enum access, F::access()>;
    typename std::bool_constant<F::dynamic_index>;
} and BitfieldValue<typename F::value_type> and FieldOps<typename F::ops_type>;

/// @brief  The value type of a (cv-qualified) bit field or bit field set descriptor.
template <typename F>
using field_value_t = std::remove_cv_t<F>::value_type;
} // namespace detail

/// @brief  A single bit field descriptor (@ref regbitfield), possibly cv-qualified.
template <typename F>
concept Field =
    detail::field_descriptor<std::remove_cv_t<F>> and (not std::remove_cv_t<F>::dynamic_index);

/// @brief  A bit field set descriptor (@ref regbitfieldset), possibly cv-qualified.
template <typename F>
concept FieldSet = detail::field_descriptor<std::remove_cv_t<F>> and
                   std::remove_cv_t<F>::dynamic_index and requires {
                       { std::remove_cv_t<F>::size() } -> std::same_as<std::size_t>;
                   };

/// @brief  The bit field can be read through an F (e.g. `const volatile reg_t::field_t`).
template <typename F>
concept ReadableField = Field<F> and requires(F& field) {
    { static_cast<detail::field_value_t<F>>(field) } -> std::same_as<detail::field_value_t<F>>;
};

/// @brief  The bit field can be written through an F (e.g. `volatile reg_t::field_t`).
template <typename F>
concept WritableField =
    Field<F> and requires(F& field, detail::field_value_t<F> value) { field = value; };

/// @brief  The items of the bit field set can be read through an F.
template <typename F>
concept ReadableItems = FieldSet<F> and requires(F& set, std::size_t index) {
    static_cast<detail::field_value_t<F>>(set[index]);
};

/// @brief  The items of the bit field set can be written through an F.
template <typename F>
concept WritableItems =
    FieldSet<F> and
    requires(F& set, std::size_t index, detail::field_value_t<F> value) { set[index] = value; };

/// @brief  The bit field (or all items of the bit field set) performs the write ACTION through
///         an F: it has the member function `clear()`, `set()` or `toggle()`.
template <typename F, enum write_action ACTION>
concept ActionField = (ACTION == write_action::clear and requires(F& field) { field.clear(); }) or
                      (ACTION == write_action::set and requires(F& field) { field.set(); }) or
                      (ACTION == write_action::toggle and requires(F& field) { field.toggle(); });

/// @brief  The items of the bit field set perform the write ACTION through an F: it has the member
///         function `clear(index)`, `set(index)` or `toggle(index)`.
template <typename F, enum write_action ACTION>
concept ActionItems =
    FieldSet<F> and
    ((ACTION == write_action::clear and requires(F& set) { set.clear(std::size_t{}); }) or
     (ACTION == write_action::set and requires(F& set) { set.set(std::size_t{}); }) or
     (ACTION == write_action::toggle and requires(F& set) { set.toggle(std::size_t{}); }));

} // namespace bitfilled
