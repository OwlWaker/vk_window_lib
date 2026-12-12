#include <iostream>
#include <string_view>

#include <vk_window_lib/errors.hpp>

#include "check.hpp"
#include "shader_compiler.hpp"
#include "shader_inputs.hpp"

using namespace vk_window_lib;
using detail::CompileShader;
using Format = Shader::Format;

namespace
{
void TestEntryPoints()
{
    constexpr const char* native = R"(
        void mainImage(out vec4 color, in vec2 uv) { color = vec4(uv, 0, 1); }
        vec4 shade(vec2 uv) { vec4 color; mainImage(color, uv); return color; }
    )";
    const detail::CompiledShader compiled = CompileShader(native, Format::Auto, "vec2 vertex(vec2 p, vec2 uv) { return p + canvas.params[3].xy; }");
    CheckTest(compiled.format == Format::Native && !compiled.vertex.empty(), "Native entry with a mainImage helper");
    CheckTest(CompileShader(native, Format::Shadertoy).format == Format::Shadertoy, "Explicit format did not override detection");
    CheckTest(CompileShader(native, Format::Native).format == Format::Native, "Explicit native format");
    ExpectError<ShaderError>([&] { CompileShader(native, Format::Raylib); }, "Mismatched explicit format accepted");
    ExpectError<ArgumentError>([&] { CompileShader(native, static_cast<Format>(99)); }, "Invalid format accepted");

    constexpr const char* toy = R"(
        // void main() {}
        void main();
        uniform sampler2D iChannel3;
        void mainImage(out vec4 color, in vec2 coord) {
            color = texture(iChannel3, coord / iResolution.xy) * (iTime + float(iFrame) + iMouse.x);
        }
    )";
    CheckTest(CompileShader(toy, Format::Auto).format == Format::Shadertoy, "Prototype mistaken for an entry point");
}

void TestPreprocessing()
{
    constexpr const char* source = R"(/* shader */
        #version 330 core
        #if __VERSION__ != 330
        #error wrong version
        #endif
        #define INPUT(type, name) uniform type name
        #define ENTRY main
        #define READ(p) texture(texture0, p)
        #if 0
        uniform float unsupported;
        vec4 shade(vec2 uv) { return vec4(1); }
        #endif
        INPUT(float, time);
        INPUT(sampler2D, texture0);
        out vec4 finalColor;
        void ENTRY() { finalColor = READ(gl_FragCoord.xy / resolution) * time; }
    )";
    const detail::CompiledShader result = CompileShader(source, Format::Auto);
    CheckTest(result.format == Format::Raylib && !result.fragment.empty(), "Preprocessed raylib source");
    constexpr const char* wrapped = R"(
        void mainImage(out vec4 color, in vec2 coord) { color = vec4(coord, 0, 1); }
        void main() { mainImage(finalColor, gl_FragCoord.xy); }
    )";
    CheckTest(CompileShader(wrapped, Format::Auto).format == Format::Raylib, "main wrapper must take precedence over mainImage");
}

void TestDiagnostics()
{
    ExpectError<ShaderError>([] { CompileShader("", Format::Auto); }, "Empty fragment accepted");
    ExpectError<ShaderError>([] { CompileShader(std::string_view("x\0y", 3), Format::Native); }, "Embedded NUL accepted");
    ExpectError<ShaderError>([] { CompileShader("/* void main()", Format::Auto); }, "Unterminated comment accepted");
    ExpectError<ShaderError>([] { CompileShader("#version 120\nvoid main() {}", Format::Auto); }, "Unsupported version accepted");
    ExpectError<ShaderError>([] { CompileShader("void mainImage(out vec4 c, in vec2 p) { c = texture(iChannel4, p); }", Format::Auto); },
                             "Unknown channel accepted");
    try
    {
        CompileShader("#version 330\n// comment\nuniform float amplitude;\nvoid main() {}", Format::Auto);
        CheckTest(false, "Unrecognized uniform accepted");
    }
    catch (const ShaderError& error)
    {
        const std::string_view message = error.what();
        CheckTest(message.find("fragment:3:") != message.npos && message.find("amplitude") != message.npos, "Missing uniform location or name");
    }
}

void TestPayload()
{
    const Shader::Inputs inputs{.time = 1.5f, .mouse = Point{3, 1}, .frame = 16777217};
    const Rect rect{40, 80, 20, 10};
    const detail::ShaderPayload payload = detail::MakeShaderPayload(Format::Raylib, inputs, {}, rect, 2);
    const detail::EffectParameters& effect = payload.effect;
    CheckTest(effect.time == 1.5f && effect.frame == 16777217, "Lossy frame conversion");
    CheckTest(effect.resolution[0] == 20 && effect.resolution[1] == 10 && effect.mouse[0] == 6 && effect.mouse[1] == 8, "Scaled local coordinates");
    Shader::Parameters raw{};
    raw[3][3] = 42;
    CheckTest(detail::MakeShaderPayload(Format::Native, {}, raw, rect, 2).native == raw, "Native parameters changed");
    ExpectError<ArgumentError>([&] { detail::MakeShaderPayload(Format::Native, inputs, {}, rect, 2); }, "Ignored named inputs");
    ExpectError<ArgumentError>([&] { detail::MakeShaderPayload(Format::Shadertoy, {}, raw, rect, 2); }, "Ignored raw parameters");
}
}

int main()
try
{
    TestEntryPoints();
    TestPreprocessing();
    TestDiagnostics();
    TestPayload();
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
