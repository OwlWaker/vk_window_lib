#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include <vk_window_lib/graphics_device.hpp>

namespace vk_window_lib::detail
{
// CPU-only result. Vulkan pipeline creation stays with the owning graphics device.
struct CompiledShader
{
    Shader::Format format;
    std::vector<std::uint32_t> fragment;
    std::vector<std::uint32_t> vertex;
};

CompiledShader CompileShader(std::string_view fragment, Shader::Format format, std::string_view vertex = {});
}
