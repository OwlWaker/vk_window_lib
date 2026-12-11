#pragma once

#include <cstdint>
#include <string_view>

// Current public API major version.
#define VK_WINDOW_LIB_VERSION_MAJOR 0
// Current public API minor version.
#define VK_WINDOW_LIB_VERSION_MINOR 6
// Current public API patch version.
#define VK_WINDOW_LIB_VERSION_PATCH 0
#define VK_WINDOW_LIB_VERSION_STRINGIFY_IMPL(value) #value
#define VK_WINDOW_LIB_VERSION_STRINGIFY(value) VK_WINDOW_LIB_VERSION_STRINGIFY_IMPL(value)

namespace vk_window_lib
{
// Compile-time version number encoded as major * 10000 + minor * 100 + patch.
inline constexpr std::uint32_t kVersion = VK_WINDOW_LIB_VERSION_MAJOR * 10000 + VK_WINDOW_LIB_VERSION_MINOR * 100 + VK_WINDOW_LIB_VERSION_PATCH;
// Human-readable version string derived from the version macros above.
inline constexpr std::string_view kVersionString = VK_WINDOW_LIB_VERSION_STRINGIFY(VK_WINDOW_LIB_VERSION_MAJOR) "." VK_WINDOW_LIB_VERSION_STRINGIFY(
    VK_WINDOW_LIB_VERSION_MINOR) "." VK_WINDOW_LIB_VERSION_STRINGIFY(VK_WINDOW_LIB_VERSION_PATCH);
}

#undef VK_WINDOW_LIB_VERSION_STRINGIFY
#undef VK_WINDOW_LIB_VERSION_STRINGIFY_IMPL
