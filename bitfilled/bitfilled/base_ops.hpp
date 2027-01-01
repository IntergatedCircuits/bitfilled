// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include "bitfilled/access.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/macros.hpp"
#include "bitfilled/size.hpp"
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
