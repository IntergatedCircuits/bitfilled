// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <array>
#include <cstddef>
#include "bitfilled/access.hpp"
#include "bitfilled/base_ops.hpp"
#include "bitfilled/concepts.hpp"
#include "bitfilled/group.hpp" // IWYU pragma: keep (the field types of the macros)
#include "bitfilled/macros.hpp"
#include "bitfilled/size.hpp"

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
template <Integral T, enum access ACCESS = access::readwrite, typename TOps = bitfilled::base,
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

namespace detail
{
/// @brief  The register of @ref BF_MMREG, whose bit field operations are optional.
template <Integral T, typename TDefaultOps, enum access ACCESS, typename TOps = TDefaultOps>
using mmreg_or_ops = mmreg<T, ACCESS, TOps>;
} // namespace detail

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
