// SPDX-License-Identifier: MPL-2.0
#pragma once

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
