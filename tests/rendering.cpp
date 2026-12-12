#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/window.hpp>

#include "render_checks.hpp"

using namespace vk_window_lib;
using namespace test;

namespace
{
void TestFragmentShaders(Window& window)
{
    const GraphicsDevice device = window.GetDevice();
    Canvas& canvas = window.GetCanvas();
    const float px = 1 / window.GetDisplayScale();
    const RenderTexture target = device.CreateRenderTexture({6, 4});
    const Rect rect{px, px, 4 * px, 2 * px};
    const std::string path = "效果 " + std::to_string(std::random_device{}()) + ".fs";
    const std::filesystem::path file(std::u8string(path.begin(), path.end()));
    ExpectError<ShaderError>([&] { device.LoadShader(path); }, "Missing shader accepted");
    ExpectError<ArgumentError>([&] { device.LoadShader(std::string_view("a\0b", 3)); }, "Invalid shader path accepted");
    std::ofstream(file, std::ios::binary) << "\xEF\xBB\xBF" << R"(// void mainImage() {}
#version 330 core
in vec2 fragTexCoord; in vec4 fragColor;
uniform vec2 resolution;
uniform float /* seconds */ time;
uniform int frame;
uniform vec2 mouse;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
out vec4 finalColor;
void main() {
    finalColor = vec4(1, 0, 0, 1);
    if (distance(resolution, vec2(4, 2)) > 0.001 || frame != 16777217 || distance(mouse, vec2(2, 1.5)) > 0.001) return;
    finalColor = texture(texture0, fragTexCoord) * colDiffuse * fragColor;
    finalColor.rgb *= vec3(time, gl_FragCoord.y > 1.0 ? 1.0 : 0.0, gl_FragCoord.x < 1.0 ? 1.0 : 0.0);
})";
    Shader shader;
    try
    {
        shader = device.LoadShader(path, Shader::Format::Raylib);
        CheckTest(shader.GetFormat() == Shader::Format::Raylib, "Explicit file format");
        try
        {
            device.LoadShader(path, Shader::Format::Shadertoy);
            CheckTest(false, "Wrong file format accepted");
        }
        catch (const ShaderError& error)
        {
            CheckTest(std::string_view(error.what()).starts_with(path), "Shader diagnostic lost the UTF-8 file path");
        }
    }
    catch (...)
    {
        std::filesystem::remove(file);
        throw;
    }
    std::filesystem::remove(file);
    const Texture texture = device.CreateTexture(Image{{1, 1}, {255, 255, 255, 128}});
    const std::array<TextureView, 1> sources{texture};
    Render(canvas, target,
           [&](Frame& f) { f.DrawShader(rect, shader, {.time = 0.5f, .mouse = Point{2 * px, 0.5f * px}, .frame = 16777217, .sources = sources}); });
    const Image image = target.ReadPixels();
    CheckPixel(image, 1, 1, {128, 255, 255, 128}, "Local fragment coordinates and display RGB");
    CheckPixel(image, 4, 2, {128, 0, 0, 128}, "Fragment origin and alpha");
    CheckPixel(image, 0, 0, {0, 0, 0, 0}, "Fragment escaped destination");

    const Shader toy = device.CreateShader(R"(
        void mainImage(out vec4 fragColor, in vec2 fragCoord) {
            vec2 uv = fragCoord / iResolution.xy;
            fragColor = vec4(iTime, uv.y, float(iFrame), texture(iChannel1, uv).a);
        })");
    CheckTest(toy.GetFormat() == Shader::Format::Shadertoy, "Auto-detected Shadertoy format");
    const Texture stripe = device.CreateTexture(Image{{1, 2}, {255, 255, 255, 128, 255, 255, 255, 255}});
    const std::array<TextureView, 2> channels{target, stripe};
    const RenderTexture other = device.CreateRenderTexture({6, 4});
    Render(canvas, other, [&](Frame& f) {
        f.DrawShader(rect, toy, {.time = 0.25f, .frame = 1, .sources = channels});
        f.DrawShader({0, 0, px, px}, toy);
    });
    const Image pixels = other.ReadPixels();
    CheckPixel(pixels, 1, 1, {64, 191, 255, 128}, "mainImage inputs");
    CheckPixel(pixels, 1, 2, {64, 64, 255, 255}, "mainImage channel orientation");
    CheckPixel(pixels, 0, 0, {0, 128, 0, 255}, "Default inputs and per-draw resolution");
    const Shader native = device.CreateShader("// void main() {}\nvec4 shade(vec2 uv) { return canvas.params[1]; }");
    CheckTest(native.GetFormat() == Shader::Format::Native && Shader{}.GetFormat() == Shader::Format::Auto, "Native and empty shader formats");
    Shader::Parameters params{};
    params[1] = {1, 0, 0, 1};
    Render(canvas, target, [&](Frame& f) { f.DrawShader(rect, native, params); });
    CheckPixel(target.ReadPixels(), 1, 1, red, "Native shader parameters changed");
}

void TestCurves(Window& window)
{
    Canvas& canvas = window.GetCanvas();
    const float px = 1 / window.GetDisplayScale();
    RenderTexture target = window.GetDevice().CreateRenderTexture({40, 12});
    for (int segments : {1, 2, 32, std::numeric_limits<int>::max()})
    {
        Render(canvas, target, [&](Frame& f) {
            f.DrawCubicBezier({4 * px, 5 * px}, {14 * px, 5 * px}, {24 * px, 5 * px}, {34 * px, 5 * px}, {1, 0, 0, 0.5f}, 4 * px, segments);
        });
        const Image strip = target.ReadPixels({4, 5, 30, 1});
        for (int x = 0; x < 30; ++x)
            CheckPixel(strip, x, 0, half_red, "Straight Bezier joint");
    }

    Render(canvas, target, [&](Frame& f) {
        f.PushTransform(Transform2D::Translation(2 * px, px));
        f.DrawCubicBezier({4 * px, 2 * px}, {4 * px, 10 * px}, {32 * px, 10 * px}, {32 * px, 2 * px}, {1, 0, 0, 0.5f}, 4 * px);
        f.PopTransform();
    });
    const Image curve = target.ReadPixels();
    CheckPixel(curve, 20, 9, half_red, "Transformed Bezier midpoint");
    CheckPixel(curve, 20, 3, {0, 0, 0, 0}, "Bezier followed its chord");
    for (std::size_t i = 3; i < curve.rgba8.size(); i += 4)
        CheckTest(curve.rgba8[i] <= 129, "Overdraw along Bezier");

    // The path doubles back over itself. Both passes and the cusp are a single translucent stroke.
    Render(canvas, target, [&](Frame& f) {
        f.DrawCubicBezier({4 * px, 5 * px}, {36 * px, 5 * px}, {36 * px, 5 * px}, {4 * px, 5 * px}, {1, 0, 0, 0.5f}, 4 * px, 64);
    });
    const Image loop = target.ReadPixels();
    CheckPixel(loop, 18, 5, half_red, "Retraced stroke");
    CheckPixel(loop, 28, 5, half_red, "Bezier cusp");

    Render(canvas, target, [&](Frame& f) {
        const Point p{5 * px, 5 * px};
        f.DrawCubicBezier(p, p, p, p, {1, 0, 0, 0.5f}, 4 * px);
    });
    CheckPixel(target.ReadPixels(), 5, 5, half_red, "Degenerate stroke");
}

void TestAtlas(Window& window)
{
    const float px = 1 / window.GetDisplayScale();
    Canvas& canvas = window.GetCanvas();
    GraphicsDevice device = window.GetDevice();
    const Texture atlas = device.CreateTexture(Image{{3, 1}, {0, 255, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255}}, true);
    const PixelRect tile{1, 0, 1, 1};
    const Rect rect{0, 0, 4 * px, px};
    RenderTexture target = device.CreateRenderTexture({4, 1});
    for (Canvas::Filter filter : {Canvas::Filter::Linear, Canvas::Filter::Nearest})
    {
        Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, atlas, {.source_pixels = tile, .filter = filter}); });
        const Image image = target.ReadPixels();
        for (int x = 0; x < 4; ++x)
            CheckPixel(image, x, 0, red, "Adjacent atlas tile bled into crop");
    }
    Render(canvas, target, [&](Frame& f) { f.DrawNinePatch(rect, atlas, {.source_pixels = tile}); });
    CheckPixel(target.ReadPixels(), 3, 0, red, "Nine-patch crop");
    Render(canvas, target, [&](Frame& f) { f.DrawTexture({0, 0, 2 * px, px}, atlas, {.source_pixels = PixelRect{1, 0, 2, 1}}); });
    const Image exact = target.ReadPixels();
    CheckPixel(exact, 0, 0, red, "First 1:1 texel");
    CheckPixel(exact, 1, 0, {0, 0, 255, 255}, "Second 1:1 texel");

    // The red tile straddles two different mip texels. Clamping UVs alone cannot undo their color mixing.
    const Texture sheet = device.CreateTexture(Image{{4, 1}, {0, 255, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255}}, true);
    Render(canvas, target, [&](Frame& f) {
        f.DrawTexture({0, 0, px, px}, sheet, {.source_pixels = PixelRect{1, 0, 2, 1}});
        f.DrawNinePatch({px, 0, px, px}, sheet, {.source_pixels = PixelRect{1, 0, 2, 1}});
        f.DrawTexture({2 * px, 0, px, px}, sheet, {.source_pixels = PixelRect{1.25f, 0, 0.5f, 1}});
    });
    const Image small = target.ReadPixels();
    CheckPixel(small, 0, 0, red, "Minified atlas crop");
    CheckPixel(small, 1, 0, red, "Minified nine-patch crop");
    CheckPixel(small, 2, 0, red, "Sub-texel crop");

    Render(canvas, target, [&](Frame& f) {
        f.DrawTexture({0, 0, 2 * px, px}, sheet, {.source_pixels = PixelRect{0.75f, 0, 0.5f, 1}, .filter = Canvas::Filter::Nearest});
    });
    const Image fractional = target.ReadPixels();
    CheckPixel(fractional, 0, 0, {0, 255, 0, 255}, "First fractional nearest sample");
    CheckPixel(fractional, 1, 0, red, "Second fractional nearest sample");
}

void TestFiltering(Window& window)
{
    Canvas& canvas = window.GetCanvas();
    GraphicsDevice device = window.GetDevice();
    const float px = 1 / window.GetDisplayScale();
    const Rect rect{0, 0, 3 * px, px};
    const Image source{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 0}};
    Texture texture = device.CreateTexture(source);
    CheckTest(texture.ReadPixels().rgba8 == source.rgba8, "Hidden RGB lost on upload");
    RenderTexture target = device.CreateRenderTexture({3, 1});
    Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, texture); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Transparent neighbor affected filtering");

    const std::array<Canvas::Vertex2D, 4> quad{{{{0, 0}, {0, 0}}, {{3 * px, 0}, {1, 0}}, {{3 * px, px}, {1, 1}}, {{0, px}, {0, 1}}}};
    const std::array<std::uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    Render(canvas, target, [&](Frame& f) { f.DrawMesh2D(quad, indices, texture); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Mesh filtering");

    const Shader shader = device.CreateShader("vec4 shade(vec2 uv) { return sampleSource(uv); }");
    Render(canvas, target, [&](Frame& f) { f.DrawShader(rect, shader, texture); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Shader sampling");
    ExpectError<ShaderError>([&] { device.CreateShader("vec4 shade(vec2 uv) { return missing; }"); }, "Invalid GLSL accepted");

    const RenderTexture layer = device.CreateRenderTexture({2, 1});
    Render(canvas, layer, [&](Frame& f) { f.DrawRect({0, 0, px, px}, color_red); });
    Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, layer); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Render texture filtering");

    Texture mip = device.CreateTexture(source, true);
    RenderTexture one = device.CreateRenderTexture({1, 1});
    Render(canvas, one, [&](Frame& f) { f.DrawTexture({0, 0, px, px}, mip); });
    CheckPixel(one.ReadPixels(), 0, 0, half_red, "Mipmap filtering");
    const Image patch{{1, 1}, {12, 47, 86, 3}};
    mip.Update({1, 0, 1, 1}, patch.rgba8);
    CheckTest(mip.ReadPixels({1, 0, 1, 1}).rgba8 == patch.rgba8, "Partial update did not round-trip exactly");
    CheckPixel(mip.ReadPixels(), 0, 0, red, "Partial update changed adjacent texel");
}
}

int main()
try
{
    Application app;
    Window::Options options;
    options.visible = options.focus_on_show = false;
    options.width = 160;
    options.height = 100;
    Window window(options);
    TestFragmentShaders(window);
    TestCurves(window);
    TestAtlas(window);
    TestFiltering(window);
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
