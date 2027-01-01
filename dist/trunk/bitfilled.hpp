// bitfilled 0.2.0, single header: https://github.com/IntergatedCircuits/bitfilled
// Generated from v0.1.0-10-g85475b5 by tools/single_header.py, don't edit.
// SPDX-License-Identifier: MPL-2.0
#pragma once
// SPDX-License-Identifier: MPL-2.0

#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
// SPDX-License-Identifier: MPL-2.0

#include <atomic>
#include <concepts>
#include <cstddef>
// SPDX-License-Identifier: MPL-2.0

#include <cstdint>

namespace bitfilled
{

/// @brief access describes the access rights to a memory location
/// @details The values match the SVD access types. The `once` bit marks locations where only the
///          first write after reset takes effect (SVD writeOnce and read-writeOnce). These must be
///          written whole, in a single store: their fields can only be written on a (non-volatile)
///          copy, which is then assigned to the (volatile) register.
enum class access : std::uint_fast8_t
{
    none = 0,
    read = 1,
    r = read,
    write = 2,
    w = write,
    readwrite = 3,
    rw = readwrite,
    once = 4,
    writeonce = 6, // write | once
    w1 = writeonce,
    read_writeonce = 7, // read | write | once
    rw1 = read_writeonce,
};

constexpr enum access operator&(enum access lhs, enum access rhs)
{
    return static_cast<enum access>(static_cast<std::uint_fast8_t>(lhs) &
                                    static_cast<std::uint_fast8_t>(rhs));
}
constexpr enum access operator|(enum access lhs, enum access rhs)
{
    return static_cast<enum access>(static_cast<std::uint_fast8_t>(lhs) |
                                    static_cast<std::uint_fast8_t>(rhs));
}

/// @brief  The action that writing a field's trigger value performs (SVD modifiedWriteValues
///         oneToClear/zeroToClear, oneToSet/zeroToSet, oneToToggle/zeroToToggle).
///         The trigger value (1 or 0) follows from the register's write-action masks, see
///         @ref mmreg. Fields with an action get the corresponding member function, e.g. `clear()`.
enum class write_action : std::uint_fast8_t
{
    none,
    clear,
    set,
    toggle,
};

/// @brief  The type defines its access rights: `access()`.
///         Registers define it, and so do the bit field operations whose access is limited.
template <typename T>
concept DefinesAccess = requires { T::access(); };

template <enum access ACCESS>
inline constexpr bool is_readable = (ACCESS & access::read) != access::none;
template <enum access ACCESS>
inline constexpr bool is_writeable = (ACCESS & access::write) != access::none;
template <enum access ACCESS>
inline constexpr bool is_readonly = (ACCESS & access::readwrite) == access::read;
template <enum access ACCESS>
inline constexpr bool is_writeonly = (ACCESS & access::readwrite) == access::write;
template <enum access ACCESS>
inline constexpr bool is_readwrite = (ACCESS & access::readwrite) == access::readwrite;
/// @brief  Only the first write after reset takes effect (see @ref access).
template <enum access ACCESS>
inline constexpr bool is_once = (ACCESS & access::once) != access::none;

} // namespace bitfilled

// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <concepts>
#include <cstddef>

// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>

// SPDX-License-Identifier: MPL-2.0

#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace bitfilled
{
/// @brief  The number of bits in a byte (the library requires 8-bit bytes, as std::uint8_t does).
inline constexpr std::size_t byte_bits = std::numeric_limits<std::uint8_t>::digits;

/// @brief  Lookup unsigned integer of matching size
template <std::size_t SIZE, class T = void>
struct sized_integer
{};

template <std::size_t SIZE>
struct sized_integer<SIZE, std::enable_if_t<SIZE == 1>>
{
    using unsigned_type = std::uint8_t;
    using signed_type = std::int8_t;
};
template <std::size_t SIZE>
struct sized_integer<SIZE, std::enable_if_t<SIZE == 2>>
{
    using unsigned_type = std::uint16_t;
    using signed_type = std::int16_t;
};
template <std::size_t SIZE>
struct sized_integer<SIZE, std::enable_if_t<SIZE == 4>>
{
    using unsigned_type = std::uint32_t;
    using signed_type = std::int32_t;
};
template <std::size_t SIZE>
struct sized_integer<SIZE, std::enable_if_t<SIZE == 8>>
{
    using unsigned_type = std::uint64_t;
    using signed_type = std::int64_t;
};

template <std::size_t SIZE>
using sized_unsigned_t = sized_integer<SIZE>::unsigned_type;

template <std::size_t SIZE>
using sized_signed_t = sized_integer<SIZE>::signed_type;

/// @brief  Calculate the minimal number of bytes necessary to fit an integral value.
/// @tparam T the value's integral type
/// @param  integral the input value
/// @return the necessary byte size to store the value
template <typename T>
constexpr std::size_t byte_width(T integral)
{
    if constexpr (std::is_signed_v<T>)
    {
        auto sint = static_cast<std::int64_t>(integral);
        if ((sint < std::numeric_limits<std::int32_t>::min()) or
            (sint > std::numeric_limits<std::int32_t>::max()))
        {
            return 8;
        }
        if ((sint < std::numeric_limits<std::int16_t>::min()) or
            (sint > std::numeric_limits<std::int16_t>::max()))
        {
            return 4;
        }
        if ((sint < std::numeric_limits<std::int8_t>::min()) or
            (sint > std::numeric_limits<std::int8_t>::max()))
        {
            return 2;
        }
        return 1;
    }
    else
    {
        auto uint = static_cast<std::uint64_t>(integral);
        if (uint > std::numeric_limits<std::uint32_t>::max())
        {
            return 8;
        }
        if (uint > std::numeric_limits<std::uint16_t>::max())
        {
            return 4;
        }
        if (uint > std::numeric_limits<std::uint8_t>::max())
        {
            return 2;
        }
        return 1;
    }
}

template <typename T>
constexpr inline std::size_t aligned_size = sizeof(T) / alignof(T);

/// @brief  The number of bits a bit field value of type T can hold (1 for bool).
template <typename T>
constexpr inline std::size_t value_bits =
    std::is_same_v<std::remove_cv_t<T>, bool> ? 1 : sizeof(T) * byte_bits;

} // namespace bitfilled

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
///         @ref ReadsItemsAt, @ref WritesItemsAt, @ref LocatesField, @ref LocatesItems) apply
///         there.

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

/// @brief  The bit field operations, which the bit field descriptors (@ref regbitfield,
///         @ref regbitfieldset, @ref regbitfieldgroups) use to access the storage of their owner.
/// @details Required, and checked here:
///          - `int_type`: the integral type that the operations exchange whole storage
///            (or whole bit field set) values in, which also bounds the width of a field,
///          - `static constexpr std::size_t storage_bits()`: the number of addressable bits,
///            which bound the bit ranges of the fields (see @ref BitRangeFitsStorage).
///          Optional, and checked here when present:
///          - `static constexpr enum access access()`: the access rights of the storage, which
///            limit the access rights of the fields (see @ref effective_access).
///          Optional, and checked by other concepts:
///          - `owner_type`: the class that may copy the descriptors (see @ref owned_ops),
///          - `one_to_mask()`, `zero_to_mask()`: the write-action bits (@ref WriteActionOps),
///          - `in_one_word(first_bit, last_bit)`: whether the storage holds the bit range in one of
///            its words, which a field can't cross (@ref WordOps).
///          The accessors are templates of the field's bit range, so they can only be checked for
///          a given field (@ref ReadsField, @ref WritesField, @ref ReadsItems, @ref WritesItems).
///          An accessor is only available if the storage grants the access (e.g. no `set_field`
///          for read-only storage), so they must not be required for every field.
///          The operations of atomic storage (@ref atomic_ops) have none of these accessors, which
///          gives the fields no operators. They locate the fields instead, for the named atomic
///          operations: `locate(props)` finds a field (@ref LocatesField), `locate(props, index)`
///          an item of a bit field set (@ref LocatesItems).
template <typename TOps>
concept FieldOps =
    requires {
        typename TOps::int_type;
        // the storage width must be a constant expression, as it bounds the field definitions
        typename std::integral_constant<std::size_t, TOps::storage_bits()>;
    } and std::integral<typename TOps::int_type> and (TOps::storage_bits() > 0) and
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

/// @brief  The storage of the bit field operations is an array of words of `int_type`, which are
///         only accessed one at a time (see @ref atomic_storage), so no field can cross them:
///         `in_one_word(first_bit, last_bit)` is whether the bit range is within one word.
template <typename TOps>
concept WordOps = FieldOps<TOps> and requires {
    typename std::bool_constant<TOps::in_one_word(std::size_t{}, std::size_t{})>;
};

namespace detail
{
/// @brief  The location of a field in an atomic word (see @ref atomic_location).
template <typename T>
concept field_location = requires(const T& location) {
    location.word;
    { location.shift } -> std::convertible_to<std::size_t>;
};
} // namespace detail

/// @brief  The bit field operations locate the field of TProps (a @ref bitfield_props, const for
///         the fields of const owners) in an atomic word: `locate(TProps&)`. It is only available
///         if one word holds the field.
template <typename TOps, typename TProps>
concept LocatesField = FieldOps<TOps> and requires(TProps& props) {
    { TOps::locate(props) } -> detail::field_location;
};

/// @brief  The bit field operations locate the items of TProps (a @ref regbitfieldset_props, const
///         for the sets of const owners) in an atomic word: `locate(TProps&, index)`.
template <typename TOps, typename TProps>
concept LocatesItems = FieldOps<TOps> and requires(TProps& props, std::size_t index) {
    { TOps::locate(props, index) } -> detail::field_location;
};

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

namespace detail
{
/// @return whether a field write keeps all other bits of the storage: it has neither write-action
///         bits, which are written with their no-effect value, nor zero-fill bits
template <typename TOps>
consteval bool keeps_other_bits()
{
    bool keeps = true;
    if constexpr (requires { TOps::one_to_mask(); })
    {
        keeps = keeps and (TOps::one_to_mask() == 0);
    }
    if constexpr (requires { TOps::zero_to_mask(); })
    {
        keeps = keeps and (TOps::zero_to_mask() == 0);
    }
    if constexpr (requires { TOps::zero_fill_mask(); })
    {
        keeps = keeps and (TOps::zero_fill_mask() == 0);
    }
    return keeps;
}
} // namespace detail

/// @brief  A plain (not atomic) bit field owner that holds a snapshot of an atomic word of
///         type WORD (see @ref atomic_storage): its storage is one integer
///         (@ref host_integer, or a readable @ref mmreg) with the bits of WORD, which it is
///         constructed from and converted to.
///         Packed integers and byte arrays aren't, as their bit numbers depend on their byte order.
///         Nor are registers with write-action or zero-fill bits (@ref BF_MMREG_MODWRITE): writing
///         a field of the snapshot would change these bits too, and so lose the values of others.
template <typename T, typename WORD>
concept SnapshotOwner =
    BitfieldOwner<T> and std::is_trivially_copy_constructible_v<T> and
    ComposingOps<typename T::bf_ops> and
    std::same_as<decltype(T::bf_ops::initial_value()), typename T::bf_ops::int_type> and
    (sizeof(T) == sizeof(WORD)) and
    (value_bits<typename T::bf_ops::int_type> == value_bits<WORD>) and
    detail::keeps_other_bits<typename T::bf_ops>() and
    requires(const T& owner) { static_cast<WORD>(owner); };

// ---------------------------------------------------------------------------------------------
// bit field definitions

/// @brief  The bit range [FIRST_BIT, LAST_BIT] is within the storage of the bit field operations.
template <typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept BitRangeFitsStorage =
    FieldOps<TOps> and (FIRST_BIT <= LAST_BIT) and (LAST_BIT < TOps::storage_bits());

/// @brief  A bit field set of ITEM_COUNT items, each ITEM_SIZE bits wide, starting at OFFSET,
///         with STRIDE bits from the start of one item to the next,
///         is non-empty, and fits within the storage of the bit field operations.
///         (The total size is not computed, as STRIDE * ITEM_COUNT could wrap around.)
template <typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
          std::size_t STRIDE = ITEM_SIZE>
concept ItemsFitStorage =
    FieldOps<TOps> and (ITEM_SIZE > 0) and (ITEM_COUNT > 0) and (STRIDE > 0) and
    (OFFSET < TOps::storage_bits()) and (ITEM_SIZE <= TOps::storage_bits() - OFFSET) and
    (ITEM_COUNT - 1 <= (TOps::storage_bits() - OFFSET - ITEM_SIZE) / STRIDE);

/// @brief  COUNT bit field groups, STRIDE bits apart, start within the storage of the bit field
///         operations (the fields of each group are checked against the storage left to them).
template <typename TOps, std::size_t COUNT, std::size_t STRIDE>
concept GroupsFitStorage = FieldOps<TOps> and (COUNT > 0) and (STRIDE > 0) and
                           ((COUNT - 1) <= (TOps::storage_bits() - 1) / STRIDE);

/// @brief  The value type can represent all bits of the bit range [FIRST_BIT, LAST_BIT].
template <typename T, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept BitRangeFitsValue =
    BitfieldValue<T> and (FIRST_BIT <= LAST_BIT) and (1 + LAST_BIT - FIRST_BIT <= value_bits<T>);

/// @brief  The bit range [FIRST_BIT, LAST_BIT] doesn't cross the words of the storage, if the
///         storage consists of words that are accessed one at a time (@ref WordOps).
template <typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept BitRangeInOneWord = (not WordOps<TOps>) or TOps::in_one_word(FIRST_BIT, LAST_BIT);

namespace detail
{
/// @return whether each item of a bit field set is within one word of the storage
template <typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
          std::size_t STRIDE>
consteval bool items_in_one_word()
{
    // the items' positions within their word repeat after as many items as the word has bits
    constexpr std::size_t count = std::min(ITEM_COUNT, value_bits<typename TOps::int_type>);
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::size_t first_bit = OFFSET + (i * STRIDE);
        if (not TOps::in_one_word(first_bit, first_bit + ITEM_SIZE - 1))
        {
            return false;
        }
    }
    return true;
}
} // namespace detail

/// @brief  No item of a bit field set crosses the words of the storage (see
///         @ref BitRangeInOneWord). The set as a whole may.
template <typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
          std::size_t STRIDE = ITEM_SIZE>
concept ItemsInOneWord =
    (not WordOps<TOps>) or detail::items_in_one_word<TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();

/// @brief  A bit field of value type T over the bit range [FIRST_BIT, LAST_BIT] can be defined
///         with the bit field operations: the range fits in the storage, and its width fits in
///         both the value type and the integer type of the operations. In a storage of several
///         words (e.g. @ref atomic_storage), the range must be within one of them.
template <typename T, typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
concept DefinableField = BitfieldValue<T> and BitRangeFitsStorage<TOps, FIRST_BIT, LAST_BIT> and
                         BitRangeFitsValue<T, FIRST_BIT, LAST_BIT> and
                         BitRangeFitsValue<typename TOps::int_type, FIRST_BIT, LAST_BIT> and
                         BitRangeInOneWord<TOps, FIRST_BIT, LAST_BIT>;

/// @brief  A bit field set of value type T can be defined with the bit field operations
///         (see @ref ItemsFitStorage): the items fit in the storage, and the width of an item fits
///         in both the value type and the integer type of the operations. In a storage of several
///         words, each item must be within one of them.
template <typename T, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET, std::size_t STRIDE = ITEM_SIZE>
concept DefinableItems =
    BitfieldValue<T> and ItemsFitStorage<TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE> and
    BitRangeFitsValue<T, 0, ITEM_SIZE - 1> and
    BitRangeFitsValue<typename TOps::int_type, 0, ITEM_SIZE - 1> and
    ItemsInOneWord<TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;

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

// SPDX-License-Identifier: MPL-2.0

#define BF_CONCAT_IMPL(X, Y) X##Y
#define BF_CONCAT(X, Y) BF_CONCAT_IMPL(X, Y)
#define BF_UNIQUE_NAME(NAME) BF_CONCAT(NAME, __LINE__)

/// @brief  Forces inlining of the thin bit field set entry points, which check the item index:
///         a constant index then folds away together with the check (@ref BITFILLED_ASSERT),
///         even when the compiler (e.g. at -Os) wouldn't inline a function with an assertion.
#if defined(__GNUC__) || defined(__clang__)
#define BITFILLED_ALWAYS_INLINE __attribute__((always_inline))
#elif defined(_MSC_VER)
#define BITFILLED_ALWAYS_INLINE __forceinline
#else
#define BITFILLED_ALWAYS_INLINE
#endif

#if _MSC_VER
#define BITFILLED_OPS_FORWARDING                                                                   \
    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT = FIRST_BIT>              \
    void _set_field(TVal value)                                                                    \
    {                                                                                              \
        bf_ops::template set_field<FIRST_BIT, LAST_BIT>(*this, value);                             \
    }                                                                                              \
    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT = FIRST_BIT>              \
    void _set_field(TVal value) volatile                                                           \
    {                                                                                              \
        bf_ops::template set_field<FIRST_BIT, LAST_BIT>(*this, value);                             \
    }                                                                                              \
    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT = FIRST_BIT>              \
    auto _get_field() const                                                                        \
    {                                                                                              \
        return bf_ops::template get_field<TVal, FIRST_BIT, LAST_BIT>(*this);                       \
    }                                                                                              \
    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT = FIRST_BIT>              \
    auto _get_field() const volatile                                                               \
    {                                                                                              \
        return bf_ops::template get_field<TVal, FIRST_BIT, LAST_BIT>(*this);                       \
    }                                                                                              \
    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,                        \
              std::size_t OFFSET = 0>                                                              \
    void _set_item(std::size_t index, TVal value)                                                  \
    {                                                                                              \
        bf_ops::template set_item<ITEM_SIZE, ITEM_COUNT, OFFSET>(*this, index, value);             \
    }                                                                                              \
    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,                        \
              std::size_t OFFSET = 0>                                                              \
    void _set_item(std::size_t index, TVal value) volatile                                         \
    {                                                                                              \
        bf_ops::template set_item<ITEM_SIZE, ITEM_COUNT, OFFSET>(*this, index, value);             \
    }                                                                                              \
    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,                        \
              std::size_t OFFSET = 0>                                                              \
    auto _get_item(std::size_t index) const                                                        \
    {                                                                                              \
        return bf_ops::template get_item<TVal, ITEM_SIZE, ITEM_COUNT, OFFSET>(*this, index);       \
    }                                                                                              \
    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,                        \
              std::size_t OFFSET = 0>                                                              \
    auto _get_item(std::size_t index) const volatile                                               \
    {                                                                                              \
        return bf_ops::template get_item<TVal, ITEM_SIZE, ITEM_COUNT, OFFSET>(*this, index);       \
    }

#define BF_BITS(TYPE, ...)                                                                         \
    TYPE BF_UNIQUE_NAME(_getter)() const                                                           \
    {                                                                                              \
        return this->template _get_field<TYPE, __VA_ARGS__>();                                     \
    }                                                                                              \
    void BF_UNIQUE_NAME(_setter)(TYPE v)                                                           \
    {                                                                                              \
        this->template _set_field<TYPE, __VA_ARGS__>(v);                                           \
    }                                                                                              \
    __declspec(property(get = BF_UNIQUE_NAME(_getter), put = BF_UNIQUE_NAME(_setter))) TYPE

#define BF_BITSET(TYPE, ...)                                                                       \
    TYPE BF_UNIQUE_NAME(_getter)(std::size_t i) const                                              \
    {                                                                                              \
        return this->template _get_item<TYPE, __VA_ARGS__>(i);                                     \
    }                                                                                              \
    void BF_UNIQUE_NAME(_setter)(std::size_t i, TYPE v)                                            \
    {                                                                                              \
        this->template _set_item<TYPE, __VA_ARGS__>(i, v);                                         \
    }                                                                                              \
    __declspec(property(get = BF_UNIQUE_NAME(_getter), put = BF_UNIQUE_NAME(_setter))) TYPE

#define BF_BITSET_POSTFIX []

#else

#define BITFILLED_OPS_FORWARDING
#define BF_BITS(TYPE, ...) [[no_unique_address]] ::bitfilled::bitfield<TYPE, bf_ops, __VA_ARGS__>

#define BF_BITSET(TYPE, ...)                                                                       \
    [[no_unique_address]] ::bitfilled::bitfieldset<TYPE, bf_ops, __VA_ARGS__>

#define BF_BITSET_POSTFIX

#define BF_MMREGBITS_TYPE(TYPE, ACCESS, NAME, ...)                                                 \
    using NAME = ::bitfilled::regbitfield<TYPE, bf_ops, ::bitfilled::access::ACCESS, __VA_ARGS__>; \
    [[no_unique_address]] NAME

#define BF_MMREGBITS(TYPE, ACCESS, ...)                                                            \
    [[no_unique_address]] ::bitfilled::regbitfield<TYPE, bf_ops, ::bitfilled::access::ACCESS,      \
                                                   __VA_ARGS__>

#define BF_MMREGBITSET(TYPE, ACCESS, ...)                                                          \
    [[no_unique_address]] ::bitfilled::regbitfieldset<TYPE, bf_ops, ::bitfilled::access::ACCESS,   \
                                                      __VA_ARGS__>

/// @brief Register bit field with a write action (SVD modifiedWriteValues oneTo* / zeroTo*),
/// which provides the ACTION member function (`clear()`, `set()` or `toggle()`).
/// The field bits must be within the register's ONE_TO or ZERO_TO bits (@ref BF_MMREG_MODWRITE).
/// @param ACTION clear, set or toggle
#define BF_MMREGBITS_ACT(TYPE, ACCESS, ACTION, FIRST_BIT, LAST_BIT)                                \
    [[no_unique_address]] ::bitfilled::regbitfield<TYPE, bf_ops, ::bitfilled::access::ACCESS,      \
                                                   FIRST_BIT, LAST_BIT,                            \
                                                   ::bitfilled::write_action::ACTION>

/// @brief Register bit field set with a write action, see @ref BF_MMREGBITS_ACT.
/// It provides the ACTION member function for one item (e.g. `clear(index)`) and for all items
/// (e.g. `clear()`).
#define BF_MMREGBITSET_ACT(TYPE, ACCESS, ACTION, ITEM_SIZE, ITEM_COUNT, OFFSET)                    \
    [[no_unique_address]] ::bitfilled::regbitfieldset<TYPE, bf_ops, ::bitfilled::access::ACCESS,   \
                                                      ITEM_SIZE, ITEM_COUNT, OFFSET,               \
                                                      ::bitfilled::write_action::ACTION>

/// @brief  Declares the current class template as a bit field group: a set of bit fields, which is
///         placed in an owner as a view (@ref BF_VIEW), or repeated as a group array
///         (@ref BF_GROUPS). Must precede the bit fields.
/// @details The group is a class template of its bit field operations, named `bf_ops`, so that the
///          bit field macros can be used in it, e.g.:
///          template <typename bf_ops>
///          struct channel {
///              BF_GROUP(channel);
///              BF_MMREGBITS(bool, rw, 0) ENABLE;
///          };
///          The field positions are absolute bit positions in the owner's storage (in a group
///          array, the positions of element 0). Like a bit field, the group can only be copied by
///          its parent (the owner of a view), so it can't be detached from it. Its copy assignment
///          copies the values of its fields.
/// @param NAME the current class template name
// the macro arguments are type and template names, which can't be parenthesized
// NOLINTBEGIN(bugprone-macro-parentheses)
#define BF_GROUP(NAME)                                                                             \
  private:                                                                                         \
    friend ::bitfilled::detail::parent_of<bf_ops>::type;                                           \
    explicit constexpr NAME(const NAME&) = default;                                                \
                                                                                                   \
  public:                                                                                          \
    constexpr NAME() = default;                                                                    \
    ~NAME() = default;                                                                             \
    NAME(NAME&) = delete;                                                                          \
    NAME(NAME&&) = delete;                                                                         \
    NAME& operator=(const NAME&) = default;                                                        \
    NAME& operator=(NAME&&) = delete

/// @brief  Places a bit field group (see @ref BF_GROUP) in its owner, as a view of the owner's
///         storage. The views of an owner may overlap.
/// @param GROUP the bit field group template
#define BF_VIEW(GROUP)                                                                             \
    [[no_unique_address]] GROUP<                                                                   \
        ::bitfilled::view_ops<bf_ops, GROUP, ::bitfilled::access::readwrite>>

/// @brief  Places a bit field group (see @ref BF_GROUP) in its register, as a view of the
///         register, with the given access rights, which limit the access rights of its fields.
/// @param GROUP the bit field group template
/// @param ACCESS the access type (e.g., rw, r, w)
#define BF_MMREGVIEW(GROUP, ACCESS)                                                                \
    [[no_unique_address]] GROUP<::bitfilled::view_ops<bf_ops, GROUP, ::bitfilled::access::ACCESS>>

/// @brief  Declares an array of COUNT bit field groups (see @ref BF_GROUP) within the owner's
///         storage, STRIDE bits apart, see @ref bitfilled::regbitfieldgroups.
/// @param GROUP the bit field group template, with fields at the positions of element 0
#define BF_GROUPS(GROUP, COUNT, STRIDE)                                                            \
    [[no_unique_address]] ::bitfilled::regbitfieldgroups<                                          \
        GROUP, bf_ops, ::bitfilled::access::readwrite, COUNT, STRIDE>

/// @brief  Declares an array of COUNT bit field groups within the register, STRIDE bits apart,
///         with the given access rights, see @ref BF_GROUPS.
///         In a register array (@ref BF_MMREGARRAY), the elements span the registers, with
///         REG_ELEMS elements per register, STRIDE bits apart, e.g. the pins of the STM32F1 GPIO
///         CRL and CRH registers: `BF_MMREGGROUPS(pin_config, rw, 16, 4, 8) PIN;`
/// @param ... STRIDE[, REG_ELEMS]
#define BF_MMREGGROUPS(GROUP, ACCESS, COUNT, ...)                                                  \
    [[no_unique_address]] ::bitfilled::regbitfieldgroups<                                          \
        GROUP, bf_ops, ::bitfilled::access::ACCESS, COUNT, __VA_ARGS__>
// NOLINTEND(bugprone-macro-parentheses)

/// @brief  Macro to define a register array type (see @ref bitfilled::mmreg_array): COUNT
///         registers of the integer TYPE, which hold bit field spans (@ref BF_MMREGBITSPAN) and
///         group arrays spanning the registers (@ref BF_MMREGGROUPS).
/// @details The bit field operations of the registers are selected as for @ref BF_MMREG.
/// @param TYPE The underlying type of the registers (e.g., uint32_t).
/// @param ACCESS The access type of the registers (e.g., rw, r, w).
/// @param COUNT The number of registers.
#define BF_MMREGARRAY(TYPE, ACCESS, COUNT)                                                         \
  public                                                                                           \
    ::bitfilled::mmreg_array<::bitfilled::mmreg<TYPE, ::bitfilled::access::ACCESS, bf_mmr_ops>,    \
                             COUNT>

/// @brief  Macro to define a register array type of registers with write-action bits, see
///         @ref BF_MMREGARRAY and @ref BF_MMREG_MODWRITE.
/// @param ... ONE_TO, ZERO_TO[, ZERO_FILL]: the masks of each register
#define BF_MMREGARRAY_MODWRITE(TYPE, ACCESS, COUNT, ...)                                           \
  public                                                                                           \
    ::bitfilled::mmreg_array<                                                                      \
        ::bitfilled::mmreg<TYPE, ::bitfilled::access::ACCESS, bf_mmr_ops, __VA_ARGS__>, COUNT>

/// @brief  Macro to define a register array type of COUNT registers of the register type REG
///         (e.g. a register type with fields that every register has), see @ref BF_MMREGARRAY.
#define BF_REGARRAY(REG, COUNT)                                                                    \
  public                                                                                           \
    ::bitfilled::mmreg_array<REG, COUNT>

/// @brief  Declares a bit field set whose items span the registers of its register array
///         (@ref BF_MMREGARRAY), see @ref bitfilled::regbitfieldspan, e.g. the STM32 GPIO
///         alternate functions, 8 items of 4 bits in each of AFRL and AFRH:
///         `BF_MMREGBITSPAN(af_e, rw, 4, 16, 0, 8) AFSEL;`
/// @param ... ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS[, STRIDE]:
///        ITEM_COUNT items of ITEM_SIZE bits, REG_ITEMS of them in each register from bit OFFSET,
///        STRIDE bits apart (ITEM_SIZE by default), the first items in the first register
#define BF_MMREGBITSPAN(TYPE, ACCESS, ...)                                                         \
    [[no_unique_address]] ::bitfilled::regbitfieldspan<                                            \
        TYPE, bf_ops, ::bitfilled::access::ACCESS, ::bitfilled::span_order::forward, __VA_ARGS__>

/// @brief  Declares a bit field span whose first items are in the last register, see
///         @ref BF_MMREGBITSPAN, e.g. the STM32F4 ADC sequence, SQ1..6 in SQR3, SQ13..16 in SQR1:
///         `BF_MMREGBITSPAN_REVERSE(std::uint8_t, rw, 5, 16, 0, 6) SQ;`
/// @param ... ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS[, STRIDE], as of @ref BF_MMREGBITSPAN
#define BF_MMREGBITSPAN_REVERSE(TYPE, ACCESS, ...)                                                 \
    [[no_unique_address]] ::bitfilled::regbitfieldspan<                                            \
        TYPE, bf_ops, ::bitfilled::access::ACCESS, ::bitfilled::span_order::reverse, __VA_ARGS__>

/// @brief  Declares a bit field span with a write action, see @ref BF_MMREGBITSPAN and
///         @ref BF_MMREGBITSET_ACT. Its items are adjacent, and the first ones in register 0.
/// @param ACTION clear, set or toggle
#define BF_MMREGBITSPAN_ACT(TYPE, ACCESS, ACTION, ITEM_SIZE, ITEM_COUNT, OFFSET, REG_ITEMS)        \
    [[no_unique_address]] ::bitfilled::regbitfieldspan<                                            \
        TYPE, bf_ops, ::bitfilled::access::ACCESS, ::bitfilled::span_order::forward, ITEM_SIZE,    \
        ITEM_COUNT, OFFSET, REG_ITEMS, ITEM_SIZE, ::bitfilled::write_action::ACTION>

/// @brief  Declares a bit field of one register of its register array (@ref BF_MMREGARRAY),
///         which the other registers don't have, with the register's own bit numbers,
///         see @ref bitfilled::reg_at_ops, e.g. `L` in bits 20..23 of the STM32F4 `ADC.SQR1`,
///         register 0 of the SQR array: `BF_MMREGBITS_AT(std::uint8_t, rw, 0, 20, 23) L;`
/// @param REG_INDEX the index of the register in the array
/// @param ... FIRST_BIT[, LAST_BIT], as of @ref BF_MMREGBITS
#define BF_MMREGBITS_AT(TYPE, ACCESS, REG_INDEX, ...)                                              \
    [[no_unique_address]] ::bitfilled::regbitfield<TYPE,                                           \
                                                   ::bitfilled::reg_at_ops<bf_ops, REG_INDEX>,     \
                                                   ::bitfilled::access::ACCESS, __VA_ARGS__>

/// @brief  Declares a bit field of one register of its register array with a write action,
///         see @ref BF_MMREGBITS_AT and @ref BF_MMREGBITS_ACT.
/// @param ACTION clear, set or toggle
#define BF_MMREGBITS_AT_ACT(TYPE, ACCESS, ACTION, REG_INDEX, FIRST_BIT, LAST_BIT)                  \
    [[no_unique_address]] ::bitfilled::regbitfield<                                                \
        TYPE, ::bitfilled::reg_at_ops<bf_ops, REG_INDEX>, ::bitfilled::access::ACCESS, FIRST_BIT,  \
        LAST_BIT, ::bitfilled::write_action::ACTION>

/// @brief  Declares a bit field set of one register of its register array, see
///         @ref BF_MMREGBITS_AT and @ref BF_MMREGBITSET.
/// @param ... ITEM_SIZE, ITEM_COUNT, OFFSET, as of @ref BF_MMREGBITSET
#define BF_MMREGBITSET_AT(TYPE, ACCESS, REG_INDEX, ...)                                            \
    [[no_unique_address]] ::bitfilled::regbitfieldset<TYPE,                                        \
                                                      ::bitfilled::reg_at_ops<bf_ops, REG_INDEX>,  \
                                                      ::bitfilled::access::ACCESS, __VA_ARGS__>

/// @brief  Declares a bit field set of one register of its register array with a write action,
///         see @ref BF_MMREGBITSET_AT and @ref BF_MMREGBITSET_ACT.
#define BF_MMREGBITSET_AT_ACT(TYPE, ACCESS, ACTION, REG_INDEX, ITEM_SIZE, ITEM_COUNT, OFFSET)      \
    [[no_unique_address]] ::bitfilled::regbitfieldset<                                             \
        TYPE, ::bitfilled::reg_at_ops<bf_ops, REG_INDEX>, ::bitfilled::access::ACCESS, ITEM_SIZE,  \
        ITEM_COUNT, OFFSET, ::bitfilled::write_action::ACTION>

#endif

/// @brief Check that the bit field owner class derives from a bit field storage type
/// (@ref bitfilled::BitfieldStorage), and doesn't add storage to it.
/// @details The class is incomplete at class scope, so the size check is placed in a member
/// function body, where it is evaluated once the class is complete (for non-template classes
/// only, check class templates with @ref bitfilled::BitfieldOwner).
/// @param CLASS the current class name
#define BF_OWNER_SIZE_CHECK(CLASS)                                                                 \
    static_assert(::bitfilled::BitfieldStorage<superclass>,                                        \
                  "the owner must derive from a bit field storage type, "                          \
                  "e.g. host_integer, packed_integer, bytes or mmreg");                            \
    static constexpr void bf_owner_size_check_() noexcept                                          \
    {                                                                                              \
        static_assert(sizeof(CLASS) == sizeof(superclass),                                         \
                      "owner grew: has data members or identical bit field types");                \
    }

/// @brief Declare the current class as the owner of its bit fields.
/// @details Must precede the bit field declarations, in a class derived from a type that defines
/// a `superclass` alias (such as `host_integer`, `packed_integer` or `mmreg`). The bit fields
/// only allow their owner to copy them, so that the owner remains (trivially) copy constructible,
/// while copying a bit field descriptor out of its owner (e.g. `auto v = obj.field;`) fails to
/// compile. Without an owner, the class containing bit fields is not copy constructible.
/// The class remains an aggregate, with a narrower interface than @ref BF_COPY_SUPERCLASS gives:
/// it is constructed from a storage value only explicitly (`owner{value}`, or from field values
/// with @ref bitfilled::builder), and it is assigned from objects of its own type only.
/// The class must not add storage to its superclass, which is checked at compile time
/// (see @ref BF_OWNER_SIZE_CHECK).
/// @param CLASS the current class name
#if _MSC_VER
#define BF_OWNER(CLASS) BF_OWNER_SIZE_CHECK(CLASS)
#else
#define BF_OWNER(CLASS)                                                                            \
    BF_OWNER_SIZE_CHECK(CLASS)                                                                     \
    using bf_ops = ::bitfilled::owned_ops<typename superclass::bf_ops, CLASS>;
#endif

/// @brief Declare the current class template as the owner of its bit fields (see @ref BF_OWNER).
/// @details A class template can't use @ref BF_OWNER, as its `superclass` alias is inherited from
/// a dependent base, so the base must be named explicitly.
/// @param CLASS the current class (template) name
/// @param ... the base class, e.g. `bitfilled::bytes<SIZE, ENDIAN>`
#if _MSC_VER
#define BF_TEMPLATE_OWNER(CLASS, ...)
#else
#define BF_TEMPLATE_OWNER(CLASS, ...)                                                              \
    using bf_ops = ::bitfilled::owned_ops<typename __VA_ARGS__::bf_ops, CLASS>;
#endif

/// @brief Declare the current class as the owner of its bit fields (see @ref BF_OWNER),
/// and inherit the superclass constructors and assignment operators.
/// @details Intended for subclasses of a type that defines a `superclass` alias, such as
/// `host_integer`. The class is then used like its superclass: it is constructed and assigned
/// from a storage value (`reg = 5;`, also implicitly converted from one), and a register copy
/// can take a snapshot of a volatile register (`copy = PERIPH.REG;`), which it doesn't make
/// assignable from a non-volatile source. The same conversions also allow assigning an owner of
/// another type with the same storage type. None of the constructors run bit field code, as the
/// bit field descriptors are trivially constructed. The class isn't an aggregate.
/// @param CLASS the current class name
#define BF_COPY_SUPERCLASS(CLASS)                                                                  \
    BF_OWNER(CLASS)                                                                                \
    using superclass::superclass;                                                                  \
    using superclass::operator=;

/// @brief Macro to define a memory-mapped register type with bitfields.
/// @details The bit field operations are named `bf_mmr_ops`, which is looked up unqualified from
/// where the register is defined: the enclosing classes first (e.g. the peripheral), then the
/// enclosing namespaces, finally the global default (`::bitfilled::base`).
/// @param TYPE The underlying type of the register (e.g., uint32_t).
/// @param ACCESS The access type (e.g., rw, r, w).
#define BF_MMREG(TYPE, ACCESS)                                                                     \
  public                                                                                           \
    ::bitfilled::mmreg<TYPE, ::bitfilled::access::ACCESS, bf_mmr_ops>

/// @brief Macro to define a memory-mapped register type with bitfields, which has bits where
/// writing triggers an action (SVD modifiedWriteValues), see @ref bitfilled::mmreg.
/// A field write writes these bits with their no-effect value (ONE_TO bits as 0, ZERO_TO bits
/// as 1), e.g. ZERO_TO bits of a write-only register are written as 1.
/// The bit field operations are selected as for @ref BF_MMREG.
/// @param TYPE The underlying type of the register (e.g., uint32_t).
/// @param ACCESS The access type (e.g., rw, w, rw1).
/// @param ... ONE_TO, ZERO_TO[, ZERO_FILL]:
///        ONE_TO: bits where writing 1 triggers an action (oneToClear/oneToSet/oneToToggle).
///        ZERO_TO: bits where writing 0 triggers an action (zeroToClear/zeroToSet/zeroToToggle).
///        ZERO_FILL (optional): bits that field writes write as 0 instead of preserving them
///        (read-only bits, reserved bits with reset value 0), e.g. to make a write-1-to-clear
///        field write a single store, without reading the register.
#define BF_MMREG_MODWRITE(TYPE, ACCESS, ...)                                                       \
  public                                                                                           \
    ::bitfilled::mmreg<TYPE, ::bitfilled::access::ACCESS, bf_mmr_ops, __VA_ARGS__>

/// @brief Reserve SIZE elements of WIDTH bytes in a register map (a gap between registers),
/// see @ref bitfilled::mmreg_reserved.
#define BF_MMREG_RESERVED(WIDTH, SIZE)                                                             \
    ::bitfilled::mmreg_reserved<WIDTH, SIZE> BF_UNIQUE_NAME(_reserved_);

#include <type_traits>

/// @brief  Runtime precondition check used by the library (e.g. bit field set index bounds).
///         Define it before including bitfilled to route failures to a custom handler,
///         or to an empty expression to disable the checks.
#ifndef BITFILLED_ASSERT
#include <cassert>
#define BITFILLED_ASSERT(EXPR) assert(EXPR)
#endif

namespace bitfilled
{

// #define BITFILLED_ASSIGN_RETURNS_REF 1
#if BITFILLED_ASSIGN_RETURNS_REF
#define BITFILLED_ASSIGN_RETURN_DECL(EXPR) EXPR
#define BITFILLED_ASSIGN_RETURN_EXPR(EXPR) (EXPR)
#else
#define BITFILLED_ASSIGN_RETURN_DECL(EXPR) void
#define BITFILLED_ASSIGN_RETURN_EXPR(EXPR)
#endif

#if _MSC_VER
#define BITFILLED_FIELD_PROPS_PARAM_T T
#define BITFILLED_FIELDSET_PROPS_PARAM_T T
#else
#define BITFILLED_FIELD_PROPS_PARAM_T bitfield_props<FIRST_BIT, LAST_BIT>
#define BITFILLED_FIELDSET_PROPS_PARAM_T regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>
#endif

/// @brief  copy const-volatile qualifiers from one reference type to another
// https://stackoverflow.com/a/31173086
template <typename T, typename U>
struct copy_cv_reference
{
  private:
    using R = std::remove_reference_t<T>;
    using U1 = std::conditional_t<std::is_const_v<R>, std::add_const_t<U>, U>;
    using U2 = std::conditional_t<std::is_volatile_v<R>, std::add_volatile_t<U1>, U1>;
    using U3 =
        std::conditional_t<std::is_lvalue_reference_v<T>, std::add_lvalue_reference_t<U2>, U2>;
    using U4 =
        std::conditional_t<std::is_rvalue_reference_v<T>, std::add_rvalue_reference_t<U3>, U3>;

  public:
    using type = U4;
};
template <typename From, typename To>
using copy_cv_t = copy_cv_reference<From, To>::type;

namespace detail
{
/// @brief  Views a bit field descriptor as another (empty) descriptor type at the same address,
///         keeping its cv-qualifiers. Descriptors hold no data, they only use their address
///         to access their owner, so the view is as valid as the original.
template <typename TTo, typename TFrom>
copy_cv_t<TFrom&, TTo> descriptor_cast(TFrom& from)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    return reinterpret_cast<copy_cv_t<TFrom&, TTo>>(from);
}

/// @brief  The object that a bit field descriptor is located at, keeping the descriptor's
///         cv-qualifiers: the descriptor's owner (the storage), or the proxy of a group array
///         element (see @ref group_ops).
/// @details This is the one place where a descriptor reaches memory beyond itself. It relies on
///          the descriptor being an empty `[[no_unique_address]]` member at the owner's address,
///          which @ref BitfieldOwner checks (a second descriptor of the same type would be placed
///          elsewhere, growing the owner). The cast is not a constant expression, so bit field
///          accesses can't be either.
template <typename TOwner, typename TDescriptor>
copy_cv_t<TDescriptor&, TOwner> descriptor_owner(TDescriptor& descriptor)
{
    // cast through void* as the empty descriptor type has a smaller alignment requirement
    // NOLINTNEXTLINE(bugprone-casting-through-void)
    return *static_cast<std::add_pointer_t<copy_cv_t<TDescriptor, TOwner>>>(
        static_cast<std::add_pointer_t<copy_cv_t<TDescriptor, void>>>(&descriptor));
}

/// @brief  Selects the constructor of the storage types that takes a whole storage value,
///         composed from bit field values (see @ref builder_t).
struct storage_value_tag
{
    explicit storage_value_tag() = default;
};

/// @brief  Constructs an owner from its whole storage value: by the superclass constructor that the
///         owner inherits (@ref BF_COPY_SUPERCLASS), or by aggregate initialization
///         (@ref BF_OWNER). It executes no bit field code.
template <typename TOwner, typename TValue>
constexpr TOwner construct_owner(const TValue& value)
{
    if constexpr (std::is_constructible_v<TOwner, storage_value_tag, const TValue&>)
    {
        return TOwner(storage_value_tag{}, value);
    }
    else
    {
        // an aggregate: the superclass is constructed from the value, the (empty) bit field
        // descriptors are value-initialized, which is what the omitted initializers are for
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
        return TOwner(typename TOwner::superclass(storage_value_tag{}, value));
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
    }
}
} // namespace detail

/// @brief  The access rights of a bit field are limited by the access rights of its storage.
///         The once property is kept from either side: a field of a write-once register,
///         and a write-once field of any register can only be written on a copy.
template <enum access ACCESS, typename TOps>
inline constexpr enum access effective_access = []() constexpr
{
    if constexpr (DefinesAccess<TOps>)
    {
        return ((ACCESS & TOps::access()) & access::readwrite) |
               ((ACCESS | TOps::access()) & access::once);
    }
    else
    {
        return ACCESS;
    }
}();

/// @brief  Bit field operations that also identify the class owning the bit fields.
///         The bit fields grant their owner exclusive access to their (trivial) copy constructor,
///         which keeps the owner copyable, while preventing copies of the bit fields elsewhere.
///         Use it through the @ref BF_OWNER (or @ref BF_COPY_SUPERCLASS) macro.
template <FieldOps TOps, typename TOwner>
struct owned_ops : public TOps
{
    using owner_type = TOwner;
};

namespace detail
{
struct no_owner
{};
template <typename TOps>
struct owner_of
{
    using type = no_owner;
};
template <typename TOps>
    requires requires { typename TOps::owner_type; }
struct owner_of<TOps>
{
    using type = TOps::owner_type;
};

/// @return the number of the owner's storage bits before those that the bit field operations
///         TOps access: 0, except for the fields of one register of a register array
///         (see @ref reg_at_ops), which bounds the field ranges that can overlap
template <typename TOps>
consteval std::size_t storage_bit_base()
{
    if constexpr (requires { typename std::integral_constant<std::size_t, TOps::bit_base()>; })
    {
        return TOps::bit_base();
    }
    else
    {
        return 0;
    }
}

/// @brief  Reports why a bit field isn't a @ref DefinableField, one cause at a time. The bit field
///         operations call it, as the descriptors' constraints aren't checked on MSVC.
template <typename TVal, typename TOps, std::size_t FIRST_BIT, std::size_t LAST_BIT>
constexpr void check_field()
{
    static_assert(BitfieldValue<TVal>,
                  "bit field value type must be a cv-unqualified integral or enum type");
    static_assert(FIRST_BIT <= LAST_BIT, "bit field range is reversed (FIRST_BIT > LAST_BIT)");
    // the checks below assume a valid range, don't repeat the error with a wrong cause
    static_assert((FIRST_BIT > LAST_BIT) or BitRangeFitsStorage<TOps, FIRST_BIT, LAST_BIT>,
                  "bit field exceeds the width of its storage");
    static_assert((FIRST_BIT > LAST_BIT) or BitRangeFitsValue<TVal, FIRST_BIT, LAST_BIT>,
                  "bit field is wider than its value type");
    static_assert((FIRST_BIT > LAST_BIT) or
                      BitRangeFitsValue<typename TOps::int_type, FIRST_BIT, LAST_BIT>,
                  "bit field is wider than the integer type of its operations");
    static_assert((FIRST_BIT > LAST_BIT) or BitRangeInOneWord<TOps, FIRST_BIT, LAST_BIT>,
                  "bit field crosses the words of its storage");
}

/// @brief  Reports why a bit field set isn't @ref DefinableItems, one cause at a time.
template <typename TVal, typename TOps, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT,
          std::size_t OFFSET, std::size_t STRIDE = ITEM_SIZE>
constexpr void check_items()
{
    static_assert(BitfieldValue<TVal>,
                  "bit field value type must be a cv-unqualified integral or enum type");
    static_assert(ITEM_SIZE > 0, "bit field set items must be at least 1 bit wide");
    static_assert(ITEM_COUNT > 0, "bit field set must have at least 1 item");
    static_assert(STRIDE > 0, "bit field set items must be at least 1 bit apart");
    // the checks below assume a non-empty set, don't repeat the error with a wrong cause
    static_assert((ITEM_SIZE == 0) or (ITEM_COUNT == 0) or (STRIDE == 0) or
                      ItemsFitStorage<TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>,
                  "bit field set exceeds the width of its storage");
    static_assert((ITEM_SIZE == 0) or BitRangeFitsValue<TVal, 0, ITEM_SIZE - 1>,
                  "bit field set item is wider than its value type");
    static_assert((ITEM_SIZE == 0) or BitRangeFitsValue<typename TOps::int_type, 0, ITEM_SIZE - 1>,
                  "bit field set item is wider than the integer type of its operations");
    static_assert((ITEM_SIZE == 0) or ItemsInOneWord<TOps, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>,
                  "bit field set item crosses the words of its storage");
}
} // namespace detail

/// @brief  The bitfield_props class stores the bitfield location information.
/// @tparam FIRST_BIT: the lowest occupied bit position
/// @tparam LAST_BIT: the highest occupied bit position
template <std::size_t FIRST_BIT, std::size_t LAST_BIT = FIRST_BIT>
struct bitfield_props
{
    static_assert(LAST_BIT >= FIRST_BIT, "bit field range is reversed (FIRST_BIT > LAST_BIT)");

    constexpr static std::size_t size_bits() { return 1 + LAST_BIT - FIRST_BIT; }
    constexpr static std::size_t offset() { return FIRST_BIT; }
    template <std::integral T = unsigned>
        requires(!std::is_same_v<T, bool>)
    constexpr static T mask()
    {
        using unsigned_type = std::make_unsigned_t<T>;
        static_assert(size_bits() <= value_bits<T>, "bit field is wider than the mask type");
        if constexpr (size_bits() == value_bits<T>)
        {
            return static_cast<T>(static_cast<unsigned_type>(~unsigned_type{}));
        }
        else
        {
            return static_cast<T>((unsigned_type{1} << size_bits()) - 1U);
        }
    }
    template <typename T>
    constexpr static T extract_field(T memory)
    {
        return (memory >> offset()) & mask<T>();
    }
    template <typename T>
    constexpr static T position_field(T value)
    {
        return (value & mask<T>()) << offset();
    }
    template <typename T>
    constexpr static T insert_field(T memory, T value)
    {
        return static_cast<T>(memory & ~(mask<T>() << offset())) | position_field(value);
    }
    template <typename T>
    constexpr static T sign_extend(T v)
    {
        // a field as wide as its value type needs no extension
        if constexpr (std::is_signed_v<T> and (size_bits() < value_bits<T>))
        {
            struct
            {
                T field : size_bits();
            } const storage{.field = v};
            return storage.field;
        }
        else
        {
            return v;
        }
    }
};

/// @brief  The regbitfieldset_props class stores the bitfield location information for a set/array
/// of bit fields.
/// @tparam ITEM_SIZE: the size of each item in bits
/// @tparam ITEM_COUNT: the number of items in the set
/// @tparam OFFSET: the bit offset where the first (lowest position) item is located
/// @tparam STRIDE: the number of bits from the start of one item to the next
///         (the item size for adjacent items, see @ref regbitfieldgroups for others)
template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET = 0,
          std::size_t STRIDE = ITEM_SIZE>
struct regbitfieldset_props
    // a zero ITEM_SIZE is reported below, it mustn't be reported as a reversed range here
    : public bitfield_props<OFFSET, OFFSET + ITEM_SIZE - (ITEM_SIZE > 0 ? 1 : 0)>
{
  private:
    using base = bitfield_props<OFFSET, OFFSET + ITEM_SIZE - (ITEM_SIZE > 0 ? 1 : 0)>;

  public:
    static_assert(ITEM_SIZE > 0, "bit field set items must be at least 1 bit wide");
    static_assert(ITEM_COUNT > 0, "bit field set must have at least 1 item");
    static_assert(STRIDE > 0, "bit field set items must be at least 1 bit apart");

    /// @brief  Checks the item index with @ref BITFILLED_ASSERT.
    /// @details The ops call it on entry (set_item / get_item), which is inlined at the call site,
    ///         so a constant index is checked at compile time, even if the rest of the item access
    ///         is not inlined.
    constexpr static BITFILLED_ALWAYS_INLINE void check_index([[maybe_unused]] std::size_t index)
    {
        BITFILLED_ASSERT(index < ITEM_COUNT);
    }
    /// @return the offset of the item at index, which must be checked with @ref check_index
    constexpr static std::size_t offset(std::size_t index)
    {
        return base::offset() + (index * STRIDE);
    }
    template <typename T>
    constexpr static T extract_field(T memory, std::size_t index)
    {
        return (memory >> offset(index)) & base::template mask<T>();
    }
    template <typename T>
    constexpr static T position_field(T value, std::size_t index)
    {
        return (value & base::template mask<T>()) << offset(index);
    }
    template <typename T>
    constexpr static T insert_field(T memory, T value, std::size_t index)
    {
        return (memory & ~(base::template mask<T>() << offset(index))) |
               position_field(value, index);
    }
};

struct base
{
    /// @brief  The bitfield_ops class defines the bitfield operations on its containing type
    /// @tparam T: The owner type, which provides the memory storage and access for bitfield
    ///         operations
    /// @tparam ACCESS: The type of access that is permitted on this memory location
    template <typename T, enum access ACCESS = access::readwrite>
    struct bitfield_ops
    {
        static constexpr enum access access() { return ACCESS; }
        using int_type = T::value_type;
        /// @return the number of bits accessible through int_type (packed integers might
        ///         store fewer bytes than the size of their integral type)
        static constexpr std::size_t storage_bits()
        {
            return std::min(value_bits<int_type>, byte_bits * sizeof(T));
        }
        /// @return the bits where writing 1 triggers an action (none unless the storage defines it)
        static constexpr int_type one_to_mask()
        {
            if constexpr (DefinesWriteActions<T>)
            {
                return static_cast<int_type>(T::one_to_mask);
            }
            else
            {
                return int_type{};
            }
        }
        /// @return the bits where writing 0 triggers an action (none unless the storage defines it)
        static constexpr int_type zero_to_mask()
        {
            if constexpr (DefinesWriteActions<T>)
            {
                return static_cast<int_type>(T::zero_to_mask);
            }
            else
            {
                return int_type{};
            }
        }

        /// @return the bits that a write may write as 0 instead of preserving them
        ///         (none unless the storage defines it)
        static constexpr int_type zero_fill_mask()
        {
            if constexpr (DefinesZeroFill<T>)
            {
                return static_cast<int_type>(T::zero_fill_mask);
            }
            else
            {
                return int_type{};
            }
        }

        /// @return the storage value that a composed value starts from (see @ref builder_t):
        ///         a field write without reading, the action bits with their no-effect value
        static constexpr int_type initial_value() { return zero_to_mask(); }
        /// @brief  Inserts a field's value in a composed storage value, without accessing memory.
        template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
        static constexpr void compose_field(int_type& storage,
                                            bitfield_props<FIRST_BIT, LAST_BIT> /*props*/,
                                            int_type value)
        {
            storage = bitfield_props<FIRST_BIT, LAST_BIT>::insert_field(storage, value);
        }
        /// @brief  Inserts an item's value in a composed storage value, without accessing memory.
        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE>
        static constexpr void
        compose_item(int_type& storage,
                     regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE> /*props*/,
                     std::size_t index, int_type value)
        {
            using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
            props::check_index(index);
            storage = props::insert_field(storage, value, index);
        }

      protected:
        /// @brief  The bit field properties are located at the address of their owner object.
        template <typename Tptr>
        static copy_cv_t<Tptr&, T> owner(Tptr& ptr)
        {
            return detail::descriptor_owner<T>(ptr);
        }
        template <typename Tptr>
        static auto getter(Tptr& ptr)
        {
            return static_cast<int_type>(owner(ptr));
        }
        /// @return the storage bits that a write must preserve, by writing back their current value
        static constexpr int_type preserve_mask()
        {
            return static_cast<int_type>(
                bitfield_props<0, storage_bits() - 1>::template mask<int_type>() &
                ~(one_to_mask() | zero_to_mask() | zero_fill_mask()));
        }
        /// @brief  Computes the value of the storage that a field write starts from:
        ///         the preserved bits keep their current value, the action bits get the value
        ///         that triggers no action (ONE_TO bits 0, ZERO_TO bits 1).
        ///         The storage is only read if any preserved bit lies outside of OVERWRITTEN
        ///         (the bits that the field write always replaces). The zero-fill bits are 0
        ///         without a read, and keep their current value with one (either is valid,
        ///         keeping them only clears the action bits, instead of masking with an
        ///         irregular constant that may not fit in an instruction).
        ///         A non-volatile copy of a write-once register is always read, even if the
        ///         register itself isn't readable: its fields are written one by one on the copy,
        ///         which is then stored in the register as a whole.
        template <int_type OVERWRITTEN, typename Tptr>
        static int_type write_base(Tptr& ptr)
        {
            constexpr bool readable =
                is_readable<bitfield_ops::access()> or
                (is_once<bitfield_ops::access()> and not std::is_volatile_v<Tptr>);
            if constexpr (readable and ((preserve_mask() & ~OVERWRITTEN) != 0))
            {
                return static_cast<int_type>((stored(ptr) & (preserve_mask() | zero_fill_mask())) |
                                             zero_to_mask());
            }
            else
            {
                return zero_to_mask();
            }
        }
        template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename Tptr>
        static void write_field(Tptr& ptr, int_type value)
        {
            using props = bitfield_props<FIRST_BIT, LAST_BIT>;
            constexpr auto overwritten = props::position_field(static_cast<int_type>(~int_type{}));
            setter(ptr, props::insert_field(write_base<overwritten>(ptr), value));
        }
        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE, typename Tptr>
        static void write_item(Tptr& ptr, std::size_t index, int_type value)
        {
            using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
            // the overwritten bits depend on the run-time index, unless there is a single item
            constexpr auto overwritten =
                (ITEM_COUNT == 1) ? props::position_field(static_cast<int_type>(~int_type{}), 0)
                                  : int_type{};
            setter(ptr, props::insert_field(write_base<overwritten>(ptr), value, index));
        }

        /// @brief  Reads the storage, also when it doesn't grant read access
        ///         (for write-once register copies, see @ref write_base).
        template <typename Tptr>
        static int_type stored(Tptr& ptr)
        {
            if constexpr (requires { static_cast<int_type>(owner(ptr)); })
            {
                return getter(ptr);
            }
            else
            {
                return owner(ptr).raw;
            }
        }
        template <typename Tptr>
        static void setter(Tptr& ptr, int_type v)
        {
            // NOLINTNEXTLINE(bugprone-assignment-in-if-condition)
            if constexpr (std::is_void_v<decltype(owner(ptr) = v)>)
            {
                owner(ptr) = v;
            }
            else
            {
                // the assignment might return a volatile-qualified reference
                // avoid reading it by keeping it a reference, and casting away the qualifier
                // all this is to avoid warnings
                // NOLINTNEXTLINE(readability-identifier-length)
                [[maybe_unused]] auto& _ = const_cast<T&>(owner(ptr) = v);
            }
        }

      public:
        template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
        static void set_field(BITFILLED_FIELD_PROPS_PARAM_T& bf, TVal value)
            requires(is_writeable<bitfield_ops::access()>)
        {
            detail::check_field<TVal, bitfield_ops, FIRST_BIT, LAST_BIT>();
            write_field<FIRST_BIT, LAST_BIT>(bf, static_cast<int_type>(value));
        }
        template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
        static void set_field(volatile BITFILLED_FIELD_PROPS_PARAM_T& bf, TVal value)
            requires(is_writeable<bitfield_ops::access()> and
                     // write-once registers are written whole, fields only on a copy
                     !is_once<bitfield_ops::access()>)
        {
            detail::check_field<TVal, bitfield_ops, FIRST_BIT, LAST_BIT>();
            write_field<FIRST_BIT, LAST_BIT>(bf, static_cast<int_type>(value));
        }

        template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
        static TVal get_field(const BITFILLED_FIELD_PROPS_PARAM_T& bf)
            requires(is_readable<bitfield_ops::access()>)
        {
            detail::check_field<TVal, bitfield_ops, FIRST_BIT, LAST_BIT>();
            auto typeval =
                static_cast<TVal>(bitfield_props<FIRST_BIT, LAST_BIT>::extract_field(getter(bf)));
            return bitfield_props<FIRST_BIT, LAST_BIT>::sign_extend(typeval);
        }
        template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
        static TVal get_field(const volatile BITFILLED_FIELD_PROPS_PARAM_T& bf)
            requires(is_readable<bitfield_ops::access()>)
        {
            detail::check_field<TVal, bitfield_ops, FIRST_BIT, LAST_BIT>();
            auto typeval =
                static_cast<TVal>(bitfield_props<FIRST_BIT, LAST_BIT>::extract_field(getter(bf)));
            return bitfield_props<FIRST_BIT, LAST_BIT>::sign_extend(typeval);
        }

        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE = ITEM_SIZE, typename TVal>
        static BITFILLED_ALWAYS_INLINE void set_item(BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                     std::size_t index, TVal value)
            requires(is_writeable<bitfield_ops::access()>)
        {
            detail::check_items<TVal, bitfield_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
            regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>::check_index(index);
            write_item<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>(bf, index,
                                                              static_cast<int_type>(value));
        }
        template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE = ITEM_SIZE, typename TVal>
        static BITFILLED_ALWAYS_INLINE void set_item(volatile BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                     std::size_t index, TVal value)
            requires(is_writeable<bitfield_ops::access()> and
                     // write-once registers are written whole, fields only on a copy
                     !is_once<bitfield_ops::access()>)
        {
            detail::check_items<TVal, bitfield_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
            regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>::check_index(index);
            write_item<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>(bf, index,
                                                              static_cast<int_type>(value));
        }

        template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE = ITEM_SIZE>
        static BITFILLED_ALWAYS_INLINE TVal get_item(const BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                     std::size_t index)
            requires(is_readable<bitfield_ops::access()>)
        {
            using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
            detail::check_items<TVal, bitfield_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
            props::check_index(index);
            auto typeval = static_cast<TVal>(props::extract_field(getter(bf), index));
            return props::sign_extend(typeval);
        }
        template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
                  std::size_t STRIDE = ITEM_SIZE>
        static BITFILLED_ALWAYS_INLINE TVal
        get_item(const volatile BITFILLED_FIELDSET_PROPS_PARAM_T& bf, std::size_t index)
            requires(is_readable<bitfield_ops::access()>)
        {
            using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
            detail::check_items<TVal, bitfield_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
            props::check_index(index);
            auto typeval = static_cast<TVal>(props::extract_field(getter(bf), index));
            return props::sign_extend(typeval);
        }
    };
};

} // namespace bitfilled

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

// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <cstddef>

// SPDX-License-Identifier: MPL-2.0

#include <atomic>
#include <concepts>
#include <cstddef>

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

// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <cstddef>
#include <cstdint>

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

#include <type_traits>

// On MSVC bit fields are `__declspec(property)` accessors, which have no member functions.
#ifndef _MSC_VER

namespace bitfilled
{
/// @brief  The bit field operations of @ref atomic_storage. They only locate the fields in the
///         atomic words, the named atomic operations are those of @ref atomic_field.
/// @details They are deliberately not derived from @ref base, and have none of its accessors
///          (`get_field`, `set_item`, ...): these load and store the storage in two separate
///          accesses, and would provide the fields' operators, which hide that in an expression.
/// @tparam TStorage: the atomic storage type
template <typename TStorage>
struct atomic_ops
{
    using int_type = TStorage::word_type;
    static constexpr std::size_t storage_bits() { return TStorage::size() * word_bits; }
    /// @return whether one word holds the bits first_bit to last_bit: a field can't be larger,
    ///         as the words are accessed one at a time
    static constexpr bool in_one_word(std::size_t first_bit, std::size_t last_bit)
    {
        return (first_bit / word_bits) == (last_bit / word_bits);
    }

  private:
    static constexpr std::size_t word_bits = value_bits<int_type>;

    /// @return the location of the storage bit in its word (const if the descriptor is)
    template <typename TProps>
    static BITFILLED_ALWAYS_INLINE auto location(TProps& props, std::size_t bit)
    {
        auto& words = detail::descriptor_owner<TStorage>(props).words_;
        using atomic_type = std::remove_reference_t<decltype(words[0])>;
        return atomic_location<int_type, atomic_type>{
            .word = words[bit / word_bits],
            .shift = bit % word_bits,
        };
    }

  public:
    /// @return the location of a field, or of a bit field set that lies in one word
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static auto locate(bitfield_props<FIRST_BIT, LAST_BIT>& bf)
        requires BitRangeInOneWord<atomic_ops, FIRST_BIT, LAST_BIT>
    {
        return location(bf, FIRST_BIT);
    }
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static auto locate(const bitfield_props<FIRST_BIT, LAST_BIT>& bf)
        requires BitRangeInOneWord<atomic_ops, FIRST_BIT, LAST_BIT>
    {
        return location(bf, FIRST_BIT);
    }

    /// @return the location of an item of a bit field set
    /// @details No item of a set crosses the words, which is checked where the set is declared
    ///          (@ref ItemsInOneWord). It can't be checked here: @ref group_ops locates the items
    ///          of its sets among all bit positions that they may occupy in any element.
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
    static BITFILLED_ALWAYS_INLINE auto
    locate(regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>& bf, std::size_t index)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        props::check_index(index);
        return location(bf, props::offset(index));
    }
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
    static BITFILLED_ALWAYS_INLINE auto
    locate(const regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>& bf, std::size_t index)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        props::check_index(index);
        return location(bf, props::offset(index));
    }
};

/// @brief  atomic_storage holds bit fields that several threads, or a thread and an interrupt
///         handler, access without further guards: an array of COUNT atomic words, where bit `b` is
///         bit `b % W` of word `b / W`, with words of W bits.
/// @details The fields of its owners have named atomic operations (`load()`, `store()`,
///          `exchange()`, ..., see @ref atomic_field) instead of operators, so that each atomic
///          access is visible in the code:
/// @code
///         struct shared_state : bitfilled::atomic_storage<std::uint32_t, 3>
///         {
///             BF_OWNER(shared_state)
///             BF_BITS(bool, 0) ready;
///             BF_BITS(std::uint8_t, 8, 15) count;
///             BF_BITSET(bool, 1, 64, 32) slots; // items in two words
///         };
///         shared.ready.store(true);
///         shared.count.fetch_add(1);
///         bool taken = shared.slots[40].exchange(true);
/// @endcode
///          The words are accessed one at a time: a field, or an item of a bit field set, can't
///          cross them, and fields in different words can't be read or written together. A storage
///          of one word is also read and written as a whole, through a plain owner with the same
///          fields (@ref SnapshotOwner), usually another instance of the same owner template.
///          Like `std::atomic`, it can't be copied.
/// @tparam WORD: the unsigned integer that each atomic word holds
/// @tparam COUNT: the number of words
/// @tparam ATOMIC: the class template of the atomic words, for targets where `std::atomic` isn't
///         available. `ATOMIC<WORD>` is default constructible to 0, and has these member functions
///         of `std::atomic<WORD>`, called with explicit memory orders (compare_exchange_weak with
///         both): `load`, `store`, `exchange`, `fetch_or`, `fetch_and`, `compare_exchange_weak`.
template <std::unsigned_integral WORD, std::size_t COUNT = 1,
          template <typename> class ATOMIC = std::atomic>
    requires((not std::same_as<WORD, bool>) and (COUNT > 0))
struct atomic_storage
{
    using superclass = atomic_storage;
    using word_type = WORD;
    using bf_ops = atomic_ops<atomic_storage>;

    constexpr atomic_storage() = default;
    atomic_storage(const atomic_storage&) = delete;
    atomic_storage(atomic_storage&&) = delete;
    atomic_storage& operator=(const atomic_storage&) = delete;
    atomic_storage& operator=(atomic_storage&&) = delete;
    ~atomic_storage() = default;

    /// @return the number of words
    static constexpr std::size_t size() { return COUNT; }

    /// @brief  Reads all fields at one point in time.
    /// @tparam TPlain: the plain owner to return, with the same fields
    template <SnapshotOwner<WORD> TPlain>
    [[nodiscard]] TPlain load(std::memory_order order = std::memory_order_seq_cst) const
        requires(COUNT == 1)
    {
        return to_plain<TPlain>(words_.front().load(order));
    }
    /// @brief  Writes all fields at once, e.g. from a value made by the @ref builder of the plain
    ///         owner.
    /// @param  order: an order that is valid for `std::atomic::store`
    template <SnapshotOwner<WORD> TPlain>
    void store(const TPlain& plain, std::memory_order order = std::memory_order_seq_cst)
        requires(COUNT == 1)
    {
        words_.front().store(static_cast<WORD>(plain), order);
    }
    /// @brief  Writes all fields at once.
    /// @return their previous values
    template <SnapshotOwner<WORD> TPlain>
    TPlain exchange(const TPlain& plain, std::memory_order order = std::memory_order_seq_cst)
        requires(COUNT == 1)
    {
        return to_plain<TPlain>(words_.front().exchange(static_cast<WORD>(plain), order));
    }
    /// @brief  Changes several fields at once: `change(plain)` modifies a snapshot, which is stored
    ///         if no field has changed since it was taken, otherwise it is retried with a new one.
    /// @param  change: a function taking a `TPlain&` and returning nothing, which must not have
    ///         side effects, as it may be called several times. One that takes the snapshot by
    ///         value or as const is rejected, as it couldn't change it.
    /// @param  order: the memory order of the write, the snapshots are loaded with its load part
    /// @return the previous values of the fields
    template <SnapshotOwner<WORD> TPlain, typename TChange>
        requires(std::is_void_v<std::invoke_result_t<TChange&, TPlain&>> and
                 // only a non-const lvalue reference doesn't bind to a temporary
                 not std::is_invocable_v<TChange&, TPlain>)
    TPlain fetch_update(TChange change, std::memory_order order = std::memory_order_seq_cst)
        requires(COUNT == 1)
    {
        const auto changed = [&change](WORD current)
        {
            auto plain = to_plain<TPlain>(current);
            change(plain);
            return static_cast<WORD>(plain);
        };
        auto& word = words_.front();
        const auto failure_order = detail::load_order(order);
        WORD current = word.load(failure_order);
        while (not word.compare_exchange_weak(current, changed(current), order, failure_order))
        {
        }
        return to_plain<TPlain>(current);
    }

  private:
    friend bf_ops;

    template <typename TPlain>
    static constexpr TPlain to_plain(WORD word)
    {
        return detail::construct_owner<TPlain>(static_cast<TPlain::bf_ops::int_type>(word));
    }

    std::array<ATOMIC<WORD>, COUNT> words_{};
};

} // namespace bitfilled

#endif // _MSC_VER

// SPDX-License-Identifier: MPL-2.0

#include <cstddef>
#include <cstdint>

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

// SPDX-License-Identifier: MPL-2.0

#include <array>
#include <concepts>
#include <cstddef>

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
        (inits.apply(storage), ...);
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
        return detail::construct_owner<TOwner>(compose(inits...));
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

// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include <type_traits>

namespace bitfilled
{
namespace detail
{
/// @brief  The smallest unsigned integer type that holds a bit field of WIDTH bits.
/// @note   Words narrower than int are promoted to int in arithmetic, which is safe: the shifted
///         intermediate values (a byte or a WIDTH bit value, shifted by less than WIDTH bits) stay
///         below 2^15 for std::uint8_t words, and below 2^24 for std::uint16_t words (which are
///         only promoted to int if it is wider than 16 bits). Results are cast back to the word
///         type.
template <std::size_t WIDTH>
using bytes_word_t = sized_unsigned_t<std::bit_ceil((WIDTH + byte_bits - 1) / byte_bits)>;

/// @return the mask of the low width bits, width must be in [1, bits of TWord]
template <typename TWord>
constexpr TWord low_mask(std::size_t width)
{
    constexpr auto all_ones = static_cast<TWord>(~TWord{});
    return static_cast<TWord>(all_ones >> (value_bits<TWord> - width));
}
template <typename TWord, std::size_t WIDTH>
constexpr TWord low_mask()
{
    static_assert((WIDTH > 0) and (WIDTH <= value_bits<TWord>));
    return low_mask<TWord>(WIDTH);
}

/// @brief  A field width known at compile time, which keeps the width a constant expression
///         in the shared run-time position code, for the same optimized code as a template
///         parameter would produce.
template <std::size_t WIDTH>
using static_width = std::integral_constant<std::size_t, WIDTH>;

/// @brief  A field width: std::size_t at run time, or @ref static_width at compile time.
template <typename T>
concept FieldWidth = std::same_as<T, std::size_t> or std::same_as<T, static_width<T::value>>;

/// @brief  The layout of the bytes in a bit field set's items.
enum class item_layout : std::uint_fast8_t
{
    any,          ///< items may span multiple bytes, at any bit offset
    single_byte,  ///< each item is contained within a single byte
    byte_aligned, ///< each item consists of whole bytes
};

/// @brief  Reads and writes bit fields located in a byte array.
/// @details The bit numbering follows the endianness convention of network protocol specifications:
///          - little endian: LSB0, bit N is (1 << (N % 8)) of byte (N / 8),
///            the bit field's least significant bit is FIRST_BIT
///          - big endian: MSB0, bit N is (0x80 >> (N % 8)) of byte (N / 8),
///            the bit field's most significant bit is FIRST_BIT
///          Either way, a bit field is a contiguous [FIRST_BIT, LAST_BIT] range, its bytes ordered
///          according to the endianness. The bytes of a field are indexed by their significance
///          (k = 0 is the least significant byte), the field value is shifted left
///          by `shift` bits within the bytes.
template <std::endian ENDIAN>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
struct byte_codec
{
    static constexpr bool little = ENDIAN == std::endian::little;

    static constexpr unsigned shift_of(std::size_t first_bit, std::size_t last_bit)
    {
        return static_cast<unsigned>(little ? (first_bit % byte_bits)
                                            : (byte_bits - 1 - (last_bit % byte_bits)));
    }

    /// @return the bits of the k-th least significant byte of a field, at their position
    template <typename TWord>
    static constexpr TWord gather(std::uint8_t byte, std::size_t k, unsigned shift)
    {
        if (k == 0)
        {
            return static_cast<TWord>(static_cast<TWord>(byte) >> shift);
        }
        return static_cast<TWord>(static_cast<TWord>(byte) << ((byte_bits * k) - shift));
    }
    /// @return the k-th least significant byte of the field value
    template <typename TWord>
    static constexpr std::uint8_t scatter(TWord value, std::size_t k, unsigned shift)
    {
        if (k == 0)
        {
            return static_cast<std::uint8_t>(value << shift);
        }
        return static_cast<std::uint8_t>(value >> ((byte_bits * k) - shift));
    }

    /// @brief  The compile-time layout of a bit field.
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    struct layout
    {
        static constexpr std::size_t width = 1 + LAST_BIT - FIRST_BIT;
        using word = bytes_word_t<width>;
        static constexpr std::size_t first_byte = FIRST_BIT / byte_bits;
        static constexpr std::size_t last_byte = LAST_BIT / byte_bits;
        static constexpr std::size_t count = 1 + last_byte - first_byte;
        static constexpr unsigned shift = shift_of(FIRST_BIT, LAST_BIT);
        static constexpr word mask = low_mask<word, width>();
        /// the field ends at the top of its most significant byte, reading needs no masking
        static constexpr bool top_aligned = (byte_bits * count) == (shift + width);

        static constexpr std::size_t index(std::size_t k)
        {
            return little ? (first_byte + k) : (last_byte - k);
        }
    };

    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static constexpr auto read(std::span<const std::uint8_t> data)
    {
        using L = layout<FIRST_BIT, LAST_BIT>;
        using word = L::word;
        if constexpr (L::count == 1)
        {
            // single byte access, no assembly of bytes
            const auto byte = static_cast<std::uint8_t>(data[L::first_byte] >> L::shift);
            if constexpr (L::top_aligned)
            {
                return static_cast<word>(byte);
            }
            else
            {
                return static_cast<word>(byte & static_cast<std::uint8_t>(L::mask));
            }
        }
        else
        {
            const auto value = [data]<std::size_t... K>(std::index_sequence<K...>)
            {
                return static_cast<word>((gather<word>(data[L::index(K)], K, L::shift) | ...));
            }(std::make_index_sequence<L::count>{});
            if constexpr (L::top_aligned)
            {
                return value;
            }
            else
            {
                return static_cast<word>(value & L::mask);
            }
        }
    }

    template <typename L, std::size_t K>
    static constexpr void write_byte(std::span<std::uint8_t> data, L::word value)
    {
        constexpr auto byte_mask = scatter(L::mask, K, L::shift);
        std::uint8_t& byte = data[L::index(K)];
        if constexpr (byte_mask == 0xffU)
        {
            // the whole byte belongs to the field, no read is necessary
            byte = scatter(value, K, L::shift);
        }
        else
        {
            byte = static_cast<std::uint8_t>((byte & ~byte_mask) |
                                             (scatter(value, K, L::shift) & byte_mask));
        }
    }

    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static constexpr void write(std::span<std::uint8_t> data,
                                layout<FIRST_BIT, LAST_BIT>::word value)
    {
        using L = layout<FIRST_BIT, LAST_BIT>;
        if constexpr (L::count == 1)
        {
            write_byte<L, 0>(data, value);
        }
        else
        {
            [data, value]<std::size_t... K>(std::index_sequence<K...>)
            {
                (write_byte<L, K>(data, value), ...);
            }(std::make_index_sequence<L::count>{});
        }
    }

    /// @brief  Read a field of run-time width, located at a run-time bit position.
    /// @tparam TWord: the unsigned word type of the field value, at least width bits wide
    /// @tparam LAYOUT: the layout guarantee of the field's bytes, enabling fast paths
    /// @note   The bit range is bounds checked by the caller.
    template <std::unsigned_integral TWord, item_layout LAYOUT = item_layout::any,
              FieldWidth TWidth = std::size_t>
    static constexpr TWord read(std::span<const std::uint8_t> data, std::size_t first_bit,
                                TWidth width)
    {
        const TWord mask = low_mask<TWord>(width);
        const std::size_t last_bit = first_bit + width - 1;
        const std::size_t first_byte = first_bit / byte_bits;
        if constexpr (LAYOUT == item_layout::single_byte)
        {
            return static_cast<TWord>(
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                (static_cast<TWord>(data[first_byte]) >> shift_of(first_bit, last_bit)) & mask);
        }
        else
        {
            const std::size_t last_byte = last_bit / byte_bits;
            const std::size_t count = 1 + last_byte - first_byte;
            const unsigned shift =
                (LAYOUT == item_layout::byte_aligned) ? 0U : shift_of(first_bit, last_bit);
            TWord value = 0;
            for (std::size_t k = 0; k < count; ++k)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                const std::uint8_t byte = data[little ? (first_byte + k) : (last_byte - k)];
                value = static_cast<TWord>(value | gather<TWord>(byte, k, shift));
            }
            if constexpr (LAYOUT == item_layout::byte_aligned)
            {
                return value;
            }
            else
            {
                return static_cast<TWord>(value & mask);
            }
        }
    }

    /// @brief  Write a field of run-time width, located at a run-time bit position.
    /// @tparam TWord: the unsigned word type of the field value, at least width bits wide
    /// @tparam LAYOUT: the layout guarantee of the field's bytes, enabling fast paths
    /// @note   The bit range is bounds checked by the caller.
    template <std::unsigned_integral TWord, item_layout LAYOUT = item_layout::any,
              FieldWidth TWidth = std::size_t>
    static constexpr void write(std::span<std::uint8_t> data, std::size_t first_bit, TWidth width,
                                TWord value)
    {
        const TWord mask = low_mask<TWord>(width);
        const std::size_t last_bit = first_bit + width - 1;
        const std::size_t first_byte = first_bit / byte_bits;
        const std::size_t last_byte = last_bit / byte_bits;
        const std::size_t count = 1 + last_byte - first_byte;
// GCC false positive: it vectorizes the loops, without knowing that the range check of the
// caller bounds count (https://gcc.gnu.org/bugzilla/show_bug.cgi?id=118557)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
        if constexpr (LAYOUT == item_layout::byte_aligned)
        {
            for (std::size_t k = 0; k < count; ++k)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                data[little ? (first_byte + k) : (last_byte - k)] = scatter(value, k, 0);
            }
        }
        else
        {
            const unsigned shift = shift_of(first_bit, last_bit);
            for (std::size_t k = 0; k < count; ++k)
            {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                std::uint8_t& byte = data[little ? (first_byte + k) : (last_byte - k)];
                const auto byte_mask = scatter(mask, k, shift);
                byte = static_cast<std::uint8_t>((byte & ~byte_mask) |
                                                 (scatter(value, k, shift) & byte_mask));
            }
        }
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
    }

    /// @brief  Read a WIDTH bits wide field, located at a run-time bit position.
    /// @note   The bit position is bounds checked by the caller (bit field set index assertion).
    template <std::size_t WIDTH, item_layout LAYOUT = item_layout::any>
    static constexpr bytes_word_t<WIDTH> read(std::span<const std::uint8_t> data,
                                              std::size_t first_bit)
    {
        return read<bytes_word_t<WIDTH>, LAYOUT>(data, first_bit, static_width<WIDTH>{});
    }

    /// @brief  Write a WIDTH bits wide field, located at a run-time bit position.
    template <std::size_t WIDTH, item_layout LAYOUT = item_layout::any>
    static constexpr void write(std::span<std::uint8_t> data, std::size_t first_bit,
                                bytes_word_t<WIDTH> value)
    {
        write<bytes_word_t<WIDTH>, LAYOUT>(data, first_bit, static_width<WIDTH>{}, value);
    }
};

/// @brief  The unsigned word type that holds any bit field of value type TVal.
template <typename TVal>
using bytes_value_word_t = bytes_word_t<value_bits<TVal>>;

/// @brief  Convert a width bits wide field word to its value type, sign extending signed integers.
template <typename TVal, std::unsigned_integral TWord>
constexpr TVal from_field_word(TWord word, std::size_t width)
{
    if constexpr (std::is_signed_v<TVal>)
    {
        if (width < value_bits<TWord>)
        {
            // flip the sign bit, then subtract it: two's complement sign extension
            const auto sign = static_cast<TWord>(TWord{1} << (width - 1));
            word = static_cast<TWord>(static_cast<TWord>(word ^ sign) - sign);
        }
    }
    return static_cast<TVal>(word);
}

/// @brief  The bounds of a span field (see @ref get_bits, @ref set_bits) for @ref check_field:
///         the value width of @ref bytes_ops, while the span size is only checked at run time.
struct span_field_bounds
{
    using int_type = std::uint64_t;
    static constexpr std::size_t storage_bits() { return std::numeric_limits<std::size_t>::max(); }
};

/// @brief  Check the compile-time bit range and value type of a span field.
template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
constexpr void check_static_span_field()
{
    check_field<TVal, span_field_bounds, FIRST_BIT, LAST_BIT>();
}

/// @brief  Check that a run-time bit range is valid, and fits in a byte span and in TVal.
template <typename TVal>
constexpr bool span_field_fits(std::span<const std::uint8_t> data, std::size_t first_bit,
                               std::size_t last_bit)
{
    static_assert(BitfieldValue<TVal>,
                  "bit field value type must be a cv-unqualified integral or enum type");
    static_assert(value_bits<TVal> <= value_bits<std::uint64_t>,
                  "bit field value type is wider than the widest supported value type");
    return (first_bit <= last_bit) and (last_bit - first_bit < value_bits<TVal>) and
           (last_bit / byte_bits < data.size());
}
} // namespace detail

/// @brief  The bit field operations of byte arrays (see @ref bytes).
/// @tparam T: the owner type, which provides `endianness`, `size()` and `as_array()`
template <typename T>
struct bytes_ops
{
    /// @brief  The widest bit field value type (also used to copy bit field sets as a whole).
    using int_type = std::uint64_t;
    static constexpr std::size_t storage_bits() { return T::size() * byte_bits; }

  protected:
    using codec = detail::byte_codec<T::endianness>;

  public:
    /// @return the storage value that a composed value starts from (see @ref builder_t): zero bytes
    static constexpr auto initial_value() { return std::array<std::uint8_t, T::size()>{}; }
    /// @brief  Inserts a field's value in a composed storage value, without accessing memory.
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static constexpr void compose_field(std::span<std::uint8_t> storage,
                                        bitfield_props<FIRST_BIT, LAST_BIT> /*props*/,
                                        int_type value)
    {
        using word = codec::template layout<FIRST_BIT, LAST_BIT>::word;
        codec::template write<FIRST_BIT, LAST_BIT>(storage, static_cast<word>(value));
    }
    /// @brief  Inserts an item's value in a composed storage value, without accessing memory.
    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET, std::size_t STRIDE>
    static constexpr void
    compose_item(std::span<std::uint8_t> storage,
                 regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE> /*props*/,
                 std::size_t index, int_type value)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        props::check_index(index);
        codec::template write<ITEM_SIZE, items_layout<ITEM_SIZE, OFFSET, STRIDE>()>(
            storage, props::offset(index), static_cast<detail::bytes_word_t<ITEM_SIZE>>(value));
    }

  protected:
    template <std::size_t ITEM_SIZE, std::size_t OFFSET, std::size_t STRIDE>
    static constexpr detail::item_layout items_layout()
    {
        if constexpr (((byte_bits % ITEM_SIZE) == 0) and ((OFFSET % ITEM_SIZE) == 0) and
                      ((STRIDE % ITEM_SIZE) == 0))
        {
            return detail::item_layout::single_byte;
        }
        else if constexpr (((ITEM_SIZE % byte_bits) == 0) and ((OFFSET % byte_bits) == 0) and
                           ((STRIDE % byte_bits) == 0))
        {
            return detail::item_layout::byte_aligned;
        }
        else
        {
            return detail::item_layout::any;
        }
    }

    /// @brief  The bit field properties are located at the address of their owner object.
    template <typename Tptr>
    static copy_cv_t<Tptr&, T> owner(Tptr& ptr)
    {
        return detail::descriptor_owner<T>(ptr);
    }

  public:
    template <std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
    static void set_field(BITFILLED_FIELD_PROPS_PARAM_T& bf, TVal value)
    {
        detail::check_field<TVal, bytes_ops, FIRST_BIT, LAST_BIT>();
        // only instantiate the byte operations for a valid range (avoiding follow-up errors)
        if constexpr (FIRST_BIT <= LAST_BIT)
        {
            using word = codec::template layout<FIRST_BIT, LAST_BIT>::word;
            codec::template write<FIRST_BIT, LAST_BIT>(owner(bf).as_array(),
                                                       static_cast<word>(value));
        }
    }

    template <typename TVal, std::size_t FIRST_BIT, std::size_t LAST_BIT>
    static TVal get_field(const BITFILLED_FIELD_PROPS_PARAM_T& bf)
    {
        detail::check_field<TVal, bytes_ops, FIRST_BIT, LAST_BIT>();
        // only instantiate the byte operations for a valid range (avoiding follow-up errors)
        if constexpr (FIRST_BIT <= LAST_BIT)
        {
            auto typeval =
                static_cast<TVal>(codec::template read<FIRST_BIT, LAST_BIT>(owner(bf).as_array()));
            return bitfield_props<FIRST_BIT, LAST_BIT>::sign_extend(typeval);
        }
        else
        {
            return TVal{};
        }
    }

    template <std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t STRIDE = ITEM_SIZE, typename TVal>
    static BITFILLED_ALWAYS_INLINE void set_item(BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                 std::size_t index, TVal value)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        detail::check_items<TVal, bytes_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
        props::check_index(index);
        codec::template write<ITEM_SIZE, items_layout<ITEM_SIZE, OFFSET, STRIDE>()>(
            owner(bf).as_array(), props::offset(index),
            static_cast<detail::bytes_word_t<ITEM_SIZE>>(value));
    }

    template <typename TVal, std::size_t ITEM_SIZE, std::size_t ITEM_COUNT, std::size_t OFFSET,
              std::size_t STRIDE = ITEM_SIZE>
    static BITFILLED_ALWAYS_INLINE TVal get_item(const BITFILLED_FIELDSET_PROPS_PARAM_T& bf,
                                                 std::size_t index)
    {
        using props = regbitfieldset_props<ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>;
        detail::check_items<TVal, bytes_ops, ITEM_SIZE, ITEM_COUNT, OFFSET, STRIDE>();
        props::check_index(index);
        auto typeval = static_cast<TVal>(
            codec::template read<ITEM_SIZE, items_layout<ITEM_SIZE, OFFSET, STRIDE>()>(
                owner(bf).as_array(), props::offset(index)));
        return props::sign_extend(typeval);
    }
};

/// @brief  bytes is a byte array with a defined endianness, typically representing (a part of)
///         a network protocol data unit, whose bit fields may span multiple bytes.
/// @details The bit fields follow the bit numbering convention of the endianness:
///          - little endian: LSB0, bit 0 is the least significant bit of byte 0,
///            multi-byte fields are little endian (e.g. Bluetooth LE, USB, CAN Intel signals)
///          - big endian: MSB0, bit 0 is the most significant bit of byte 0,
///            multi-byte fields are big endian (e.g. IETF RFC diagrams: IP, TCP, UDP)
///          The type has no alignment requirement and no padding, so it can be copied to
///          and from network buffers as-is.
/// @tparam SIZE: the number of bytes
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit fields
template <std::size_t SIZE, std::endian ENDIAN>
    requires((SIZE > 0) and ((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big)))
struct bytes
{
  protected: // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes)
    std::array<std::uint8_t, SIZE> storage{};

  public:
    using superclass = bytes;
    using bf_ops = bytes_ops<bytes>;
    using array_type = std::array<std::uint8_t, SIZE>;

    static constexpr auto endianness = ENDIAN;

    constexpr bytes() = default;
    constexpr explicit bytes(const array_type& arr) : storage(arr) {}
    /// @brief  Takes a storage value composed from bit field values (see @ref builder_t).
    constexpr bytes(detail::storage_value_tag /*unused*/, const array_type& arr) : storage(arr) {}
    // NOLINTNEXTLINE
    constexpr explicit bytes(const std::uint8_t (&arr)[SIZE])
    {
        std::copy_n(arr, SIZE, storage.data());
    }

    static constexpr std::size_t size() { return SIZE; }
    [[nodiscard]] constexpr std::uint8_t* data() { return storage.data(); }
    [[nodiscard]] constexpr const std::uint8_t* data() const { return storage.data(); }
    [[nodiscard]] constexpr array_type& as_array() { return storage; }
    [[nodiscard]] constexpr const array_type& as_array() const { return storage; }

    friend constexpr bool operator==(const bytes& lhs, const bytes& rhs)
    {
        return lhs.storage == rhs.storage;
    }

    BITFILLED_OPS_FORWARDING
};

/// @brief  Reads a bit field located at a run-time position of a byte span.
/// @details The bit numbering is the same as of @ref bytes:
///          - little endian: LSB0, bit N is (1 << (N % 8)) of byte (N / 8)
///          - big endian: MSB0, bit N is (0x80 >> (N % 8)) of byte (N / 8)
///          The bit range is checked before accessing the data, then only the bytes of
///          the field are accessed. Signed integer values are sign extended.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam TVal: the value type of the bit field
/// @param  data: the bytes containing the bit field
/// @param  first_bit: the first bit of the field's [first_bit, last_bit] range
/// @param  last_bit: the last bit of the field's [first_bit, last_bit] range
/// @return the value of the bit field, or std::nullopt if first_bit > last_bit,
///         or the range doesn't fit in data or in TVal
template <std::endian ENDIAN, typename TVal = std::uint64_t>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr std::optional<TVal> get_bits(std::span<const std::uint8_t> data,
                                                     std::size_t first_bit, std::size_t last_bit)
{
    if (not detail::span_field_fits<TVal>(data, first_bit, last_bit))
    {
        return std::nullopt;
    }
    using word = detail::bytes_value_word_t<TVal>;
    const std::size_t width = 1 + last_bit - first_bit;
    return detail::from_field_word<TVal>(
        detail::byte_codec<ENDIAN>::template read<word>(data, first_bit, width), width);
}

/// @brief  Writes a bit field located at a run-time position of a byte span.
/// @details The bit numbering is the same as of @ref get_bits. The bit range is checked before
///          accessing the data, then only the bytes of the field are accessed, the bits outside
///          the field are preserved. The value is truncated to the width of the field.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam TVal: the value type of the bit field
/// @param  data: the bytes containing the bit field
/// @param  first_bit: the first bit of the field's [first_bit, last_bit] range
/// @param  last_bit: the last bit of the field's [first_bit, last_bit] range
/// @param  value: the new value of the bit field
/// @return true if the field was written, false (leaving data unmodified) if
///         first_bit > last_bit, or the range doesn't fit in data or in TVal
template <std::endian ENDIAN, typename TVal>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr bool set_bits(std::span<std::uint8_t> data, std::size_t first_bit,
                                      std::size_t last_bit, TVal value)
{
    if (not detail::span_field_fits<TVal>(data, first_bit, last_bit))
    {
        return false;
    }
    using word = detail::bytes_value_word_t<TVal>;
    detail::byte_codec<ENDIAN>::template write<word>(data, first_bit, 1 + last_bit - first_bit,
                                                     static_cast<word>(value));
    return true;
}

/// @brief  Reads a bit field located at a compile-time position of a byte span.
/// @details Same as the run-time positioned @ref get_bits, but the bit range is a template
///          argument, so the byte layout is resolved at compile time, with the same byte
///          operations as the bit fields of @ref bytes. Only the span size is checked at run time.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam FIRST_BIT: the first bit of the field's [FIRST_BIT, LAST_BIT] range
/// @tparam LAST_BIT: the last bit of the field's [FIRST_BIT, LAST_BIT] range
/// @tparam TVal: the value type of the bit field
/// @param  data: the bytes containing the bit field
/// @return the value of the bit field, or std::nullopt if the range doesn't fit in data
template <std::endian ENDIAN, std::size_t FIRST_BIT, std::size_t LAST_BIT,
          typename TVal = std::uint64_t>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr std::optional<TVal> get_bits(std::span<const std::uint8_t> data)
{
    detail::check_static_span_field<TVal, FIRST_BIT, LAST_BIT>();
    // only instantiate the byte operations for a valid range (avoiding follow-up errors)
    if constexpr (FIRST_BIT <= LAST_BIT)
    {
        if ((LAST_BIT / byte_bits) >= data.size())
        {
            return std::nullopt;
        }
        // extend from a word as wide as the value type, the field's own word may be narrower
        return detail::from_field_word<TVal>(
            static_cast<detail::bytes_value_word_t<TVal>>(
                detail::byte_codec<ENDIAN>::template read<FIRST_BIT, LAST_BIT>(data)),
            1 + LAST_BIT - FIRST_BIT);
    }
    else
    {
        return std::nullopt;
    }
}

/// @brief  Writes a bit field located at a compile-time position of a byte span.
/// @details Same as the run-time positioned @ref set_bits, but the bit range is a template
///          argument, so the byte layout is resolved at compile time, with the same byte
///          operations as the bit fields of @ref bytes. Only the span size is checked at run time.
/// @tparam ENDIAN: the byte order and bit numbering convention of the bit field
/// @tparam FIRST_BIT: the first bit of the field's [FIRST_BIT, LAST_BIT] range
/// @tparam LAST_BIT: the last bit of the field's [FIRST_BIT, LAST_BIT] range
/// @param  data: the bytes containing the bit field
/// @param  value: the new value of the bit field, truncated to the width of the field
/// @return true if the field was written, false (leaving data unmodified) if the range
///         doesn't fit in data
template <std::endian ENDIAN, std::size_t FIRST_BIT, std::size_t LAST_BIT, typename TVal>
    requires((ENDIAN == std::endian::little) or (ENDIAN == std::endian::big))
[[nodiscard]] constexpr bool set_bits(std::span<std::uint8_t> data, TVal value)
{
    detail::check_static_span_field<TVal, FIRST_BIT, LAST_BIT>();
    // only instantiate the byte operations for a valid range (avoiding follow-up errors)
    if constexpr (FIRST_BIT <= LAST_BIT)
    {
        if ((LAST_BIT / byte_bits) >= data.size())
        {
            return false;
        }
        using word = detail::byte_codec<ENDIAN>::template layout<FIRST_BIT, LAST_BIT>::word;
        detail::byte_codec<ENDIAN>::template write<FIRST_BIT, LAST_BIT>(data,
                                                                        static_cast<word>(value));
        return true;
    }
    else
    {
        return false;
    }
}

} // namespace bitfilled

// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>

namespace bitfilled
{

/// @brief  An array type for flexibly storing an integer value.
template <std::size_t SIZE>
struct integer_storage : public std::array<sized_unsigned_t<1>, SIZE>
{
    using base_type = std::array<sized_unsigned_t<1>, SIZE>;
    using base_type::operator=;
    static constexpr sized_unsigned_t<1> sign_extend_byte = 0xff;

    constexpr integer_storage() : base_type() {}
    constexpr explicit integer_storage(const base_type& arr) : base_type(arr) {}
    // NOLINTNEXTLINE
    constexpr explicit integer_storage(const sized_unsigned_t<1> (&arr)[SIZE])
    {
        std::copy_n(arr, SIZE, base_type::data());
    }
    template <std::integral T>
    constexpr explicit integer_storage(T value, std::endian endianness = std::endian::native)
        : base_type()
    {
#if __cpp_lib_byteswap
        // convert directly when the sizes match: the loop below generates larger code
        if constexpr (SIZE == sizeof(T))
        {
            base_type::operator=(std::bit_cast<base_type>(
                (endianness == std::endian::native) ? value : std::byteswap(value)));
            return;
        }
#endif
        // store byte by byte: std::copy() can end up as a memmove() call when optimizing for size
        const bool negative = std::is_signed_v<T> and (value < static_cast<T>(0));
        const auto bits = static_cast<sized_unsigned_t<sizeof(T)>>(value);
        for (std::size_t i = 0; i < SIZE; ++i)
        {
            // the bytes beyond the value's size hold the sign extension
            std::uint8_t byte = negative ? sign_extend_byte : 0U;
            if (i < sizeof(T))
            {
                byte = static_cast<std::uint8_t>(bits >> (8 * i));
            }
            (*this)[(endianness == std::endian::little) ? i : SIZE - 1 - i] = byte;
        }
    }

    template <std::integral T>
    [[nodiscard]] constexpr T to_integral(std::endian endianness = std::endian::native) const
    {
#if __cpp_lib_byteswap
        // convert directly when the sizes match: the copying below can end up as a memcpy() call
        // when optimizing for size
        if constexpr (SIZE == sizeof(T))
        {
            const auto native = std::bit_cast<T>(*this);
            return (endianness == std::endian::native) ? native : std::byteswap(native);
        }
#endif
        integer_storage<sizeof(T)> value_repr;

        // if the value is signed, fill the target with sign extend bytes
        if constexpr (std::is_signed_v<T>)
        {
            if ((endianness == std::endian::little ? this->back() : this->front()) & 0x80U)
            {
                std::fill(value_repr.begin(), value_repr.end(), sign_extend_byte);
            }
        }

        // transfer the bytes to the correct position
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#pragma GCC diagnostic ignored "-Warray-bounds"
#endif
        constexpr auto size_diff =
            static_cast<std::ptrdiff_t>(SIZE) - static_cast<std::ptrdiff_t>(sizeof(T));
        constexpr auto min_size = std::min(sizeof(T), SIZE);
        if (endianness == std::endian::little)
        {
            std::copy(this->data(), this->data() + min_size, value_repr.data());
        }
        else
        {
            if constexpr (size_diff == 0)
            {
                value_repr = *this;
            }
            else if constexpr (size_diff > 0)
            {
                std::copy(this->data() + size_diff, this->data() + size_diff + sizeof(T),
                          value_repr.data());
            }
            else // size_diff < 0
            {
                std::copy(this->data(), this->data() + SIZE, value_repr.data() - size_diff);
            }
        }
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

        // if not native endianness, reverse byte order
#if !__cpp_lib_byteswap
        if (endianness != std::endian::native)
        {
            std::reverse(value_repr.begin(), value_repr.end());
        }
#endif
        auto value = std::bit_cast<T>(value_repr);
#if __cpp_lib_byteswap
        if (endianness != std::endian::native)
        {
            value = std::byteswap(value);
        }
#endif
        return value;
    }
};

/// @brief  packed_integer stores an integer value in a packed byte array, with a defined
///         endianness.
/// @details The bit fields follow the bit numbering convention of @ref bytes:
///          LSB0 for little endian (bit 0 is the least significant bit of the value),
///          MSB0 for big endian (bit 0 is the most significant bit of the value).
/// @tparam ENDIAN: the endianness to use to convert between the integral value and the underlying
/// memory storage
/// @tparam SIZE: the integer storage size in octets
/// @tparam T: the native integral representation to use
template <std::endian ENDIAN, std::size_t SIZE, Integral T = sized_unsigned_t<std::bit_ceil(SIZE)>>
struct packed_integer : public bytes<SIZE, ENDIAN>
{
  private:
    using bytes_type = bytes<SIZE, ENDIAN>;

  protected:
    using bytes_type::storage;

  public:
    using superclass = packed_integer;
    using bf_ops = bytes_ops<packed_integer>;
    using value_type = T;

    constexpr packed_integer() = default;
    constexpr packed_integer(value_type value)
        : bytes_type(integer_storage<SIZE>(value, bytes_type::endianness))
    {}
    // NOLINTNEXTLINE
    constexpr explicit packed_integer(const sized_unsigned_t<1> (&arr)[SIZE]) : bytes_type(arr) {}
    /// @brief  Takes a storage value composed from bit field values (see @ref builder_t).
    constexpr packed_integer(detail::storage_value_tag tag,
                             const std::array<sized_unsigned_t<1>, SIZE>& arr)
        : bytes_type(tag, arr)
    {}

    constexpr packed_integer& operator=(value_type value)
    {
        storage = integer_storage<SIZE>(value, bytes_type::endianness);
        return *this;
    }
    constexpr operator value_type() const
    {
        return integer_storage<SIZE>(storage).template to_integral<value_type>(
            bytes_type::endianness);
    }
    [[nodiscard]] constexpr std::array<sized_unsigned_t<1>, SIZE> to_array() const
    {
        return storage;
    }

    BITFILLED_OPS_FORWARDING
};

/// @brief  The host_integer class wraps an arithmetic type to allow subclassing it
///         (e.g. for the purpose of adding bitfields to it).
/// @tparam T: the arithmetic type to wrap
/// @tparam TOps: the type containing the bitfield_ops type for bitfield operations
template <Integral T, OpsPolicy TOps = bitfilled::base>
struct host_integer
{
    using superclass = host_integer;
    using value_type = T;
    using bf_ops = TOps::template bitfield_ops<host_integer>;

    constexpr host_integer() = default;
    constexpr host_integer(T v) : raw_(v) {}
    /// @brief  Takes a storage value composed from bit field values (see @ref builder_t).
    constexpr host_integer(detail::storage_value_tag /*unused*/, T v) : raw_(v) {}
    constexpr host_integer& operator=(T other)
    {
        raw_ = other;
        return *this;
    }
    BITFILLED_OPS_FORWARDING

  private:
    T raw_{};

  public:
    constexpr operator auto&() { return raw_; }
    constexpr operator auto&() const { return raw_; }
    constexpr operator auto&() volatile { return raw_; }
    constexpr operator auto&() const volatile { return raw_; }
    // constexpr bool operator<=>(const defund&) const = default;
};

} // namespace bitfilled

// SPDX-License-Identifier: MPL-2.0

#include <array>
#include <cstddef>

namespace bitfilled
{
namespace detail
{
// the conversion operators cannot be selectively enabled via concepts,
// so separate base classes are used instead
template <enum access ACCESS, class TReadOnly, class TWriteOnly, class TReadWrite>
struct accesscondition
{};
template <class TReadOnly, class TWriteOnly, class TReadWrite>
struct accesscondition<access::read, TReadOnly, TWriteOnly, TReadWrite>
{
    using type = TReadOnly;
};
template <class TReadOnly, class TWriteOnly, class TReadWrite>
struct accesscondition<access::write, TReadOnly, TWriteOnly, TReadWrite>
{
    using type = TWriteOnly;
};
template <class TReadOnly, class TWriteOnly, class TReadWrite>
struct accesscondition<access::readwrite, TReadOnly, TWriteOnly, TReadWrite>
{
    using type = TReadWrite;
};
template <Integral T>
struct mmr_r
{
    constexpr operator const auto &() { return raw; }
    constexpr operator const auto &() volatile { return raw; }
    constexpr operator auto &() const { return raw; }
    constexpr operator auto &() const volatile { return raw; }

  protected:
    T raw{}; // NOLINT(cppcoreguidelines-non-private-member-variables-in-classes)
};
template <Integral T>
struct mmr_w
{
  protected:
    T raw{}; // NOLINT(cppcoreguidelines-non-private-member-variables-in-classes)
};
template <Integral T>
struct mmr_rw
{
    constexpr operator auto &() { return raw; }
    constexpr operator auto &() volatile { return raw; }
    constexpr operator auto &() const { return raw; }
    constexpr operator auto &() const volatile { return raw; }

  protected:
    T raw{}; // NOLINT(cppcoreguidelines-non-private-member-variables-in-classes)
};
} // namespace detail

/// @brief  mmreg represents a memory mapped register.
/// @tparam T: the underlying integer type of the register
/// @tparam ACCESS: the access rights of the register
/// @tparam TOps: the type containing the bitfield_ops type for bitfield operations
/// @tparam ONE_TO: the bits where writing 1 triggers an action, and writing 0 has no effect
///         (SVD modifiedWriteValues oneToClear, oneToSet, oneToToggle)
/// @tparam ZERO_TO: the bits where writing 0 triggers an action, and writing 1 has no effect
///         (SVD modifiedWriteValues zeroToClear, zeroToSet, zeroToToggle)
/// @tparam ZERO_FILL: the bits that field writes may write as 0 instead of preserving them,
///         as writing 0 doesn't change them: read-only bits, and reserved bits whose reset
///         value is 0. Unlike the action bits, these don't prevent bit-band access.
/// @details Field writes preserve all other bits, except the action bits, which are written
///          with their no-effect value (ONE_TO bits as 0, ZERO_TO bits as 1),
///          and the ZERO_FILL bits, which are written as 0.
///          The register is only read if a bit outside of the written field needs preserving.
template <Integral T, enum access ACCESS = access::readwrite, OpsPolicy TOps = bitfilled::base,
          T ONE_TO = 0, T ZERO_TO = 0, T ZERO_FILL = 0>
    requires ValidWriteMasks<ONE_TO, ZERO_TO, ZERO_FILL>
struct mmreg
    : public detail::accesscondition<ACCESS & bitfilled::access::readwrite, detail::mmr_r<T>,
                                     detail::mmr_w<T>, detail::mmr_rw<T>>::type
{
    using superclass = mmreg;
    using value_type = T;
    using bf_ops = TOps::template bitfield_ops<mmreg, ACCESS>;
    static constexpr T one_to_mask = ONE_TO;
    static constexpr T zero_to_mask = ZERO_TO;
    static constexpr T zero_fill_mask = ZERO_FILL;

  private:
    using base_type =
        detail::accesscondition<ACCESS & bitfilled::access::readwrite, detail::mmr_r<T>,
                                detail::mmr_w<T>, detail::mmr_rw<T>>::type;
    using base_type::raw;
    // the field operations write fields of write-once register copies,
    // which needs reading them, even if the register isn't readable
    friend struct base::bitfield_ops<mmreg, ACCESS>;

  public:
    static constexpr enum access access() { return ACCESS; }
    constexpr mmreg() = default;
    constexpr mmreg(T other)
        requires(is_readwrite<ACCESS>)
    {
        raw = other;
    }

    /// @brief  Takes a storage value composed from bit field values (see @ref builder_t),
    ///         which is also available to registers that can't be constructed from a value
    ///         (e.g. write-once registers, whose fields are composed before the single store).
    constexpr mmreg(detail::storage_value_tag /*unused*/, T value) { raw = value; }

    ~mmreg() = default;
    mmreg(mmreg&&) = delete;
    mmreg& operator=(mmreg&&) = delete;

    constexpr static auto size() { return sizeof(raw); }

    constexpr void operator=(T other)
        requires(is_writeonly<ACCESS>)
    {
        raw = other;
    }
    // clang-format off
    constexpr void operator=(T other) volatile
        requires(is_writeonly<ACCESS>)
    {
        raw = other;
    }
    // clang-format on
    constexpr BITFILLED_ASSIGN_RETURN_DECL(auto&) operator=(T other)
        requires(is_readwrite<ACCESS>)
    {
        raw = other;
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
    }
    // clang-format off
    constexpr BITFILLED_ASSIGN_RETURN_DECL(auto&) operator=(T other) volatile
        requires(is_readwrite<ACCESS>)
    {
        raw = other;
        // when BITFILLED_ASSIGN_RETURNS_REF != 0
        // GCC warning: implicit dereference will not access object of type '' in statement
        // eliminating the warning: [[maybe_unused]] auto& _ = const_cast<decltype(a)::superclass&>(a = b);
        return BITFILLED_ASSIGN_RETURN_EXPR(*this);
    }
    // clang-format on

    // clang-format off
    /// @brief  Stores a (non-volatile) copy of a write-once register in a single write,
    ///         after its fields have been set on the copy.
    constexpr void operator=(const mmreg& other) volatile
        requires(is_once<ACCESS>)
    {
        raw = other.raw;
    }
    // clang-format on

    // readable registers can be copied, e.g. into a (non-volatile) RAM snapshot,
    // write-only registers can't be read for a copy
    constexpr mmreg(const mmreg&)
        requires(!is_readable<ACCESS>)
    = delete;
    constexpr mmreg& operator=(const mmreg&)
        requires(!is_readable<ACCESS>)
    = delete;
    constexpr mmreg(const mmreg&)
        requires(is_readable<ACCESS>)
    = default;
    constexpr mmreg& operator=(const mmreg&)
        requires(is_readable<ACCESS>)
    = default;

    /// @brief  Takes a snapshot of a read-only register in a single read, so that its fields
    ///         can be read without further side effects (e.g. SVD readAction).
    ///         Read-write registers do the same through the integer assignment.
    constexpr mmreg& operator=(const volatile mmreg& other)
        requires(is_readonly<ACCESS>)
    {
        raw = other.raw;
        return *this;
    }

    BITFILLED_OPS_FORWARDING
};

/// @brief  The reserved space of SIZE elements of WIDTH bytes between the registers of a register
///         map, declared with @ref BF_MMREG_RESERVED.
/// @details Its contents are private, so the gap can't be accessed. Like the registers, it is
///          zero-initialized, so that the register map can be constructed (e.g. as simulated
///          registers in RAM) and copied.
template <std::size_t WIDTH, std::size_t SIZE>
class mmreg_reserved
{
    [[maybe_unused]] std::array<sized_unsigned_t<WIDTH>, SIZE> space_{};
};

} // namespace bitfilled

/// @brief  The default bit field operations of the registers defined with @ref BF_MMREG and
///         @ref BF_MMREG_MODWRITE. The macros name it unqualified, so a `bf_mmr_ops` declaration
///         in an enclosing class (e.g. the peripheral) or namespace takes precedence, e.g.
///         `using bf_mmr_ops = ::bitfilled::bitband<PERIPH_BASE>;`
using bf_mmr_ops = ::bitfilled::base;

// SPDX-License-Identifier: MPL-2.0

#include <array>
#include <cstddef>
#include <utility>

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

// SPDX-License-Identifier: MPL-2.0

/// @file
/// @brief  The version of bitfilled (https://semver.org), the same as the CMake project's version
///         (checked by the tests). Before 1.0, a minor version may break the API.

#define BITFILLED_VERSION_MAJOR 0
#define BITFILLED_VERSION_MINOR 2
#define BITFILLED_VERSION_PATCH 0

/// @brief  The version as a single number to compare: 10000 * major + 100 * minor + patch,
///         e.g. `#if BITFILLED_VERSION >= 200` for 0.2.0 or later.
#define BITFILLED_VERSION                                                                          \
    (BITFILLED_VERSION_MAJOR * 10000 + BITFILLED_VERSION_MINOR * 100 + BITFILLED_VERSION_PATCH)

