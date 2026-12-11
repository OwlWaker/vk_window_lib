#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/graphics_device.hpp>

namespace vk_window_lib::detail
{
// Both layouts follow the same 16-byte canvas header. The command and the Vulkan push constant use the same payload.
inline constexpr std::string_view native_fields = R"(
    layout(offset = 16) vec4 params[4];
)";

inline constexpr std::string_view effect_fields = R"(
    layout(offset = 16) float time;
    int frame;
    vec2 mouse;
    vec2 resolution;
)";

struct EffectParameters
{
    float time;
    std::int32_t frame;
    std::array<float, 2> mouse;
    std::array<float, 2> resolution;
    std::array<float, 10> reserved{};
};

union ShaderPayload
{
    Shader::Parameters native;
    EffectParameters effect;
};

static_assert(offsetof(EffectParameters, time) == 0 && offsetof(EffectParameters, frame) == 4);
static_assert(offsetof(EffectParameters, mouse) == 8 && offsetof(EffectParameters, resolution) == 16);
static_assert(sizeof(EffectParameters) == sizeof(Shader::Parameters) && std::is_trivially_copyable_v<ShaderPayload>);

inline ShaderPayload MakeShaderPayload(Shader::Format format, const Shader::Inputs& inputs, const Shader::Parameters& parameters, Rect pixels,
                                       float scale)
{
    if (format == Shader::Format::Native)
    {
        if (inputs.time != 0 || inputs.frame != 0 || inputs.mouse) throw ArgumentError("Use Shader::Parameters with native shaders");
        return {.native = parameters};
    }
    if (parameters != Shader::Parameters{}) throw ArgumentError("Use Shader::Inputs with raylib and Shadertoy shaders");

    EffectParameters effect{inputs.time, inputs.frame, {}, {std::abs(pixels.w), std::abs(pixels.h)}};
    if (inputs.mouse) effect.mouse = {inputs.mouse->x * scale, effect.resolution[1] - inputs.mouse->y * scale};
    return {.effect = effect};
}
}
