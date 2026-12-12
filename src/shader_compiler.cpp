#include "shader_compiler.hpp"

#include <span>
#include <string>
#include <unordered_set>

#include <shaderc/shaderc.hpp>
#include <spirv/unified1/spirv.hpp>

#include <vk_window_lib/errors.hpp>

#include "fragment_source.hpp"
#include "shader_inputs.hpp"

namespace vk_window_lib::detail
{
static constexpr std::string_view preamble = R"(#version 450
layout(push_constant, std430) uniform CanvasParameters
{
    vec2 targetSize;
    float sourcePremultiplied;
    uint premultipliedSources;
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

)";

static constexpr std::string_view native_entry = R"(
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
        const spv::Op op = static_cast<spv::Op>(words[i] & spv::OpCodeMask);
        if (op == spv::OpCapability)
        {
            const unsigned int capability = words[i + 1];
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
            const unsigned int storage = words[i + 3];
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
                                          std::string_view functions, Shader::Format format)
{
    const bool vertex = kind == shaderc_vertex_shader;
    const char* name = vertex ? "vertex" : "fragment";
    std::string source(preamble);
    source += format == Shader::Format::Native ? native_fields : effect_fields;
    source += "} canvas;\n";
    source += vertex ? vertex_stage : fragment_stage;
    if (!vertex && format == Shader::Format::Native) source += native_entry;

    if (functions.find('\0') != std::string_view::npos) throw ShaderError(std::string(name) + ": GLSL source contains NUL");

    source += functions;
    const shaderc::SpvCompilationResult result = compiler.CompileGlslToSpv(source, kind, name, options);
    if (result.GetCompilationStatus() != shaderc_compilation_status_success)
    {
        std::string diagnostic = result.GetErrorMessage();

        if (!diagnostic.starts_with(name)) diagnostic = std::string(name) + ": " + diagnostic;

        throw ShaderError(diagnostic);
    }

    std::vector<uint32_t> words(result.cbegin(), result.cend());
    CheckShaderInterface(words, name);
    return words;
}

CompiledShader CompileShader(std::string_view fragment, Shader::Format format, std::string_view vertex)
{
    if (fragment.starts_with("\xEF\xBB\xBF")) fragment.remove_prefix(3);
    if (fragment.empty()) throw ShaderError("fragment: provide shade, main or mainImage");
    if (fragment.find('\0') != fragment.npos) throw ShaderError("fragment: GLSL source contains NUL");

    shaderc::Compiler compiler;

    if (!compiler.IsValid()) throw ShaderError("Cannot initialize the GLSL compiler");

    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_1);
    options.SetGenerateDebugInfo();
    FragmentSource prepared = PrepareFragment(compiler, fragment, format);
    CompiledShader result;
    result.format = prepared.format;
    result.fragment = CompileStage(compiler, options, shaderc_fragment_shader, prepared.source, result.format);
    if (!vertex.empty()) result.vertex = CompileStage(compiler, options, shaderc_vertex_shader, vertex, result.format);
    return result;
}
}
