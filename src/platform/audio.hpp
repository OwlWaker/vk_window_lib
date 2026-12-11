#pragma once

#include <filesystem>
#include <miniaudio.h>

namespace vk_window_lib
{
// Use the native path encoding. The caller owns the engine and checks the result.
ma_result InitNativeSound(ma_engine& engine, const std::filesystem::path& path, ma_uint32 flags, ma_sound& voice);
}
