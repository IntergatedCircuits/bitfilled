// SPDX-License-Identifier: MPL-2.0
#pragma once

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
/// @param ... ACCESS[, OPS]:
///        ACCESS: the access type (e.g., rw, r, w).
///        OPS (optional, deprecated): the bit field operations, declare `bf_mmr_ops` instead.
#define BF_MMREG(TYPE, ...)                                                                        \
  public                                                                                           \
    ::bitfilled::detail::mmreg_or_ops<TYPE, bf_mmr_ops, ::bitfilled::access::__VA_ARGS__>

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
