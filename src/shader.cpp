#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include <shaderc/shaderc.hpp>
#include <spirv/unified1/spirv.hpp>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/graphics_device.hpp>
#include <vk_window_lib/shader.hpp>

#include "texture.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
static constexpr std::string_view preamble = R"(#version 450
layout(push_constant, std430) uniform CanvasParameters
{
    vec2 targetSize;
    float sourcePremultiplied;
    uint premultipliedSources;
    layout(offset = 16) vec4 params[4];
} canvas;
)";

static constexpr std::string_view fragment_stage = R"(
layout(location = 0) in vec2 canvasUV;
layout(location = 0) out vec4 canvasColor;
layout(set = 0, binding = 0) uniform sampler2D canvasSource;

layout(set = 1, binding = 0) uniform sampler2D canvasSource1;
layout(set = 2, binding = 0) uniform sampler2D canvasSource2;
layout(set = 3, binding = 0) uniform sampler2D canvasSource3;

vec4 sampleSource(int index, vec2 uv)
{
    vec4 color;
    switch (index)
    {
        case 0: color = texture(canvasSource, uv); break;
        case 1: color = texture(canvasSource1, uv); break;
        case 2: color = texture(canvasSource2, uv); break;
        case 3: color = texture(canvasSource3, uv); break;
        default: return vec4(1.0);
    }

    if ((canvas.premultipliedSources & (1u << uint(index))) != 0u && color.a > 0.0) color.rgb /= color.a;

    return color;
}

vec4 sampleSource(vec2 uv)
{
    return sampleSource(0, uv);
}

vec4 shade(vec2 uv);
void main()
{
    vec4 color = shade(canvasUV);
    canvasColor = vec4(color.rgb * color.a, color.a);
}
#line 1
)";

static constexpr std::string_view vertex_stage = R"(
layout(location = 0) in vec4 canvasVertex;
layout(location = 0) out vec2 canvasUV;
vec2 vertex(vec2 position, vec2 uv);
void main()
{
    canvasUV = canvasVertex.zw;
    vec2 pixel = vertex(canvasVertex.xy, canvasUV);
    gl_Position = vec4(2.0 * pixel / canvas.targetSize - 1.0, 0.0, 1.0);
}
#line 1
)";

// The canvas supplies all bindings and runs on a device with no optional Vulkan shader features enabled.
static void CheckShaderInterface(std::span<const uint32_t> words, std::string_view stage)
{
    std::unordered_set<uint32_t> canvas_variables;
    for (std::size_t i = 5; i < words.size(); i += words[i] >> spv::WordCountShift)
    {
        const auto op = static_cast<spv::Op>(words[i] & spv::OpCodeMask);
        if (op == spv::OpCapability)
        {
            const auto capability = words[i + 1];
            if (capability != spv::CapabilityShader && capability != spv::CapabilityMatrix && capability != spv::CapabilityImageQuery &&
                capability != spv::CapabilityDerivativeControl)
            {
                throw ShaderError(std::string(stage) + ": unsupported SPIR-V capability " + std::to_string(capability));
            }
        }
        else if (op == spv::OpName)
        {
            const std::string_view name(reinterpret_cast<const char*>(&words[i + 2]));
            if (name == "canvas" || name == "canvasUV" || (stage == "vertex" && name == "canvasVertex") ||
                (stage == "fragment" &&
                 (name == "canvasColor" || name == "canvasSource" || name == "canvasSource1" || name == "canvasSource2" || name == "canvasSource3")))
            {
                canvas_variables.insert(words[i + 1]);
            }
        }
        else if (op == spv::OpDecorate && words[i + 2] == spv::DecorationLocation && !canvas_variables.contains(words[i + 1]))
        {
            throw ShaderError(std::string(stage) + ": additional stage inputs and outputs are unsupported");
        }
        else if (op == spv::OpMemberDecorate && words[i + 3] == spv::DecorationLocation)
        {
            throw ShaderError(std::string(stage) + ": additional stage interface blocks are unsupported");
        }
        else if (op == spv::OpVariable)
        {
            const auto storage = words[i + 3];
            if ((storage == spv::StorageClassUniformConstant || storage == spv::StorageClassUniform || storage == spv::StorageClassPushConstant ||
                 storage == spv::StorageClassStorageBuffer) &&
                !canvas_variables.contains(words[i + 2]))
            {
                throw ShaderError(std::string(stage) + ": use canvas.params and the supplied source texture for shader inputs");
            }
        }
    }
}

static std::vector<uint32_t> CompileStage(const shaderc::Compiler& compiler, const shaderc::CompileOptions& options, shaderc_shader_kind kind,
                                          std::string_view functions)
{
    const char* name = "fragment";
    std::string source(preamble);
    if (kind == shaderc_vertex_shader)
    {
        name = "vertex";
        source += vertex_stage;
    }

    else source += fragment_stage;

    if (functions.find('\0') != std::string_view::npos) throw ShaderError(std::string(name) + ": GLSL source contains NUL");

    source += functions;
    const auto result = compiler.CompileGlslToSpv(source, kind, name, options);
    if (result.GetCompilationStatus() != shaderc_compilation_status_success)
    {
        auto diagnostic = result.GetErrorMessage();

        if (!diagnostic.starts_with(name)) diagnostic = std::string(name) + ": " + diagnostic;

        throw ShaderError(diagnostic);
    }

    std::vector<uint32_t> words(result.cbegin(), result.cend());
    CheckShaderInterface(words, name);
    return words;
}

GraphicsDevice Shader::GetDevice() const noexcept
{
    if (!resource_) return {};

    return resource_->device;
}

Shader GraphicsDevice::CreateShader(std::string_view fragment, std::string_view vertex) const
{
    const auto shared = detail::DeviceAccess::Get(*this);

    if (!shared) throw StateError("CreateShader requires a valid graphics device");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("CreateShader requires a usable graphics device");

    if (fragment.empty()) throw ShaderError("fragment: provide a GLSL shade function");

    shaderc::Compiler compiler;

    if (!compiler.IsValid()) throw ShaderError("Cannot initialize the GLSL compiler");

    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_1);
    options.SetGenerateDebugInfo();
    const auto fs = CompileStage(compiler, options, shaderc_fragment_shader, fragment);
    std::vector<uint32_t> vs;

    if (!vertex.empty()) vs = CompileStage(compiler, options, shaderc_vertex_shader, vertex);

    try
    {
        auto resource = std::make_shared<VulkanShader>();
        resource->device = *this;
        resource->pipeline = shared->pipelines.CreateShaderPipeline(shared->device_resources->GetDevice(), fs, vs);
        shared->GetWhiteTexture();
        Shader shader;
        shader.resource_ = std::move(resource);
        return shader;
    }
    catch (const VulkanError& error)
    {
        shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
        throw;
    }
}
}
