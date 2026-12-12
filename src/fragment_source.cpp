#include "fragment_source.hpp"

#include <algorithm>
#include <cctype>
#include <span>
#include <vector>

#include <shaderc/shaderc.hpp>

#include <vk_window_lib/errors.hpp>

namespace vk_window_lib::detail
{
namespace
{
using Format = Shader::Format;

// Read the leading version before preprocessing so __VERSION__ is evaluated in the original dialect.
std::string_view NextToken(std::string_view& source)
{
    while (!source.empty())
    {
        if (source.starts_with("//"))
        {
            source.remove_prefix(std::min(source.size(), source.find('\n')));
            continue;
        }
        if (source.starts_with("/*"))
        {
            const std::size_t end = source.find("*/", 2);
            if (end == source.npos) throw ShaderError("fragment: unterminated comment");
            source.remove_prefix(end + 2);
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(source.front())))
        {
            source.remove_prefix(1);
            continue;
        }
        std::size_t length = 0;
        while (length < source.size() && (std::isalnum(static_cast<unsigned char>(source[length])) || source[length] == '_'))
            ++length;
        const std::string_view token = source.substr(0, std::max<std::size_t>(1, length));
        source.remove_prefix(token.size());
        return token;
    }
    return {};
}

std::string Preprocess(const shaderc::Compiler& compiler, std::string_view source)
{
    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_1);
    std::string_view prefix = source;
    const bool versioned = NextToken(prefix) == "#" && NextToken(prefix) == "version";
    if (versioned)
    {
        const std::string_view version = NextToken(prefix);
        if (version != "330" && version != "450") throw ShaderError("fragment: expected GLSL 330 or 450");
    }
    else options.SetForcedVersionProfile(450, shaderc_profile_core);

    const shaderc::PreprocessedSourceCompilationResult result =
        compiler.PreprocessGlsl(source.data(), source.size(), shaderc_fragment_shader, "fragment", options);
    if (result.GetCompilationStatus() != shaderc_compilation_status_success) throw ShaderError(result.GetErrorMessage());
    std::string text(result.cbegin(), result.cend());
    if (versioned)
    {
        // Shaderc emits the version on its own line. Keep the newline for diagnostics.
        const std::size_t first = text.find('#');
        if (first != text.npos) text.erase(first, text.find('\n', first) - first);
    }
    return text;
}

// Imported effects work in display RGB. The canvas samples and composites in linear RGB.
constexpr std::string_view common = R"(
vec4 vkwCoord;
vec4 vkwPosition(vec2 uv) {
    return vec4(vec2(uv.x, 1.0 - uv.y) * canvas.resolution, gl_FragCoord.zw);
}
void vkwOutput(vec4 color) {
    color = clamp(color, 0.0, 1.0);
    vec3 rgb = mix(pow((color.rgb + 0.055) / 1.055, vec3(2.4)), color.rgb / 12.92,
                   lessThanEqual(color.rgb, vec3(0.04045)));
    canvasColor = vec4(rgb * color.a, color.a);
}
vec4 vkwSample(int index, vec2 uv) {
    vec4 color = sampleSource(index, uv);
    return vec4(mix(1.055 * pow(max(color.rgb, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055,
                    12.92 * color.rgb, lessThanEqual(color.rgb, vec3(0.0031308))), color.a);
}
)";

// Each adapter owns its entry point, supported global declarations and GLSL glue.
// Overload texture(int, vec2) so calls are resolved by GLSL, including calls inside macros.
struct Declaration
{
    std::string_view qualifier, type, name;
};

struct Adapter
{
    Format format;
    std::string_view entry;
    std::span<const Declaration> declarations;
    std::string_view glue;
};

constexpr Declaration raylib_declarations[] = {
    {"in", "vec2", "fragTexCoord"},    {"in", "vec4", "fragColor"},          {"out", "vec4", "finalColor"},
    {"uniform", "vec2", "resolution"}, {"uniform", "float", "time"},         {"uniform", "int", "frame"},
    {"uniform", "vec2", "mouse"},      {"uniform", "sampler2D", "texture0"}, {"uniform", "vec4", "colDiffuse"},
};

constexpr Adapter raylib{Format::Raylib, "main", raylib_declarations, R"(
vec2 fragTexCoord, resolution, mouse;
vec4 finalColor;
const vec4 fragColor = vec4(1.0), colDiffuse = vec4(1.0);
const int texture0 = 0;
vec4 texture(int slot, vec2 uv) { return vkwSample(slot, uv); }
float time;
int frame;
void vkwMain();
void main() {
    fragTexCoord = canvasUV;
    resolution = canvas.resolution;
    time = canvas.time;
    frame = canvas.frame;
    mouse = canvas.mouse;
    vkwCoord = vkwPosition(canvasUV);
    vkwMain();
    vkwOutput(finalColor);
}
)"};

constexpr Declaration shadertoy_declarations[] = {
    {"uniform", "vec3", "iResolution"},    {"uniform", "float", "iTime"},         {"uniform", "int", "iFrame"},
    {"uniform", "vec4", "iMouse"},         {"uniform", "sampler2D", "iChannel0"}, {"uniform", "sampler2D", "iChannel1"},
    {"uniform", "sampler2D", "iChannel2"}, {"uniform", "sampler2D", "iChannel3"},
};

constexpr Adapter shadertoy{Format::Shadertoy, "mainImage", shadertoy_declarations, R"(
const int iChannel0 = 0, iChannel1 = 1, iChannel2 = 2, iChannel3 = 3;
vec4 texture(int slot, vec2 uv) { return vkwSample(slot, vec2(uv.x, 1.0 - uv.y)); }
vec3 iResolution;
float iTime;
int iFrame;
vec4 iMouse;
void mainImage(out vec4 color, in vec2 coord);
void main() {
    iResolution = vec3(canvas.resolution, 1.0);
    iTime = canvas.time;
    iFrame = canvas.frame;
    iMouse = vec4(canvas.mouse, 0.0, 0.0);
    vkwCoord = vkwPosition(canvasUV);
    vec4 color;
    mainImage(color, vkwCoord.xy);
    vkwOutput(color);
}
)"};

using Tokens = std::span<const std::string_view>;

bool Defines(Tokens tokens, std::string_view type, std::string_view name)
{
    for (std::size_t i = 0; i + 2 < tokens.size(); ++i)
    {
        if (tokens[i] != type || tokens[i + 1] != name || tokens[i + 2] != "(") continue;
        const Tokens args = tokens.subspan(i + 3);
        const Tokens::iterator end = std::find(args.begin(), args.end(), ")");
        if (end != args.end() && end + 1 != args.end() && end[1] == "{") return true;
    }
    return false;
}

const Adapter* SelectAdapter(Tokens tokens, Format format)
{
    // A native shader can call a mainImage helper. A raylib shader can also wrap mainImage.
    if (format == Format::Auto && Defines(tokens, "vec4", "shade")) return nullptr;
    for (const Adapter* adapter : {&raylib, &shadertoy})
    {
        if (format != Format::Auto && format != adapter->format) continue;
        if (Defines(tokens, "void", adapter->entry)) return adapter;
        if (format != Format::Auto) throw ShaderError("fragment: expected void " + std::string(adapter->entry) + " for the requested format");
    }
    if (format != Format::Auto) throw ArgumentError("Unknown shader format");
    throw ShaderError("fragment: expected a shade, main or mainImage definition");
}

bool IsDeclaration(Tokens tokens, const Adapter& adapter)
{
    if (tokens.size() < 4 || tokens[3] != ";") return false;
    return std::any_of(adapter.declarations.begin(), adapter.declarations.end(), [&](const Declaration& declaration) {
        return tokens[0] == declaration.qualifier && tokens[1] == declaration.type && tokens[2] == declaration.name;
    });
}

std::string Adapt(std::string_view source, Tokens tokens, const Adapter& adapter)
{
    std::string result(common);
    result += adapter.glue;
    result += "#line 1\n";
    const char* cursor = source.data();
    int depth = 0;
    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        const std::string_view token = tokens[i];
        if (token == "(" || token == "{") ++depth;
        if (token == ")" || token == "}") --depth;
        if (depth == 0 && IsDeclaration(tokens.subspan(i), adapter))
        {
            result.append(cursor, token.data());
            cursor = tokens[i + 3].data() + 1;
            result.append(std::count(token.data(), cursor, '\n'), '\n');
            i += 3;
        }
        else if (depth == 0 && token == "uniform")
        {
            const std::ptrdiff_t line = 1 + std::count(source.data(), token.data(), '\n');
            std::string_view name = token;

            if (i + 2 < tokens.size()) name = tokens[i + 2];

            throw ShaderError("fragment:" + std::to_string(line) + ": unsupported uniform declaration: " + std::string(name));
        }
        else if (token == "gl_FragCoord" || token == "main")
        {
            result.append(cursor, token.data());
            result += token == "main" ? "vkwMain" : "vkwCoord";
            cursor = token.data() + token.size();
        }
    }
    result.append(cursor, source.data() + source.size());
    return result;
}
}

FragmentSource PrepareFragment(const shaderc::Compiler& compiler, std::string_view source, Format format)
{
    if (format == Format::Native || (format == Format::Auto && source.find('#') == source.npos && source.find("main") == source.npos))
        return {Format::Native, std::string(source)};

    const std::string text = Preprocess(compiler, source);
    std::vector<std::string_view> tokens;
    std::string_view rest = text;
    while (true)
    {
        const std::string_view token = NextToken(rest);
        if (token.empty()) break;
        tokens.push_back(token);
    }
    const Adapter* adapter = SelectAdapter(tokens, format);
    if (!adapter) return {Format::Native, std::string(source)};
    return {adapter->format, Adapt(text, tokens, *adapter)};
}
}
