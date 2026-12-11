#include "platform/audio.hpp"

namespace vk_window_lib
{
ma_result InitNativeSound(ma_engine& engine, const std::filesystem::path& path, ma_uint32 flags, ma_sound& voice)
{
    return ma_sound_init_from_file_w(&engine, path.c_str(), flags, nullptr, nullptr, &voice);
}
}
