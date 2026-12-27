// SPDX-License-Identifier: MPL-2.0
#pragma once

/// @file
/// @brief  The version of bitfilled (https://semver.org), the same as the CMake project's version
///         (checked by the tests). Before 1.0, a minor version may break the API.

#define BITFILLED_VERSION_MAJOR 0
#define BITFILLED_VERSION_MINOR 1
#define BITFILLED_VERSION_PATCH 0

/// @brief  The version as a single number to compare: 10000 * major + 100 * minor + patch,
///         e.g. `#if BITFILLED_VERSION >= 200` for 0.2.0 or later.
#define BITFILLED_VERSION                                                                          \
    (BITFILLED_VERSION_MAJOR * 10000 + BITFILLED_VERSION_MINOR * 100 + BITFILLED_VERSION_PATCH)
