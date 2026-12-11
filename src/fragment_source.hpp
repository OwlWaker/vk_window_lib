#pragma once

#include <string>
#include <string_view>

#include <vk_window_lib/graphics_device.hpp>

namespace shaderc
{
class Compiler;
}

namespace vk_window_lib::detail
{
struct FragmentSource
{
    Shader::Format format;
    std::string source;
};

FragmentSource PrepareFragment(const shaderc::Compiler& compiler, std::string_view source, Shader::Format format);
}
