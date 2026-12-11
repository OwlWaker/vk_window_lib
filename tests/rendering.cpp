#include <array>
#include <iostream>
#include <limits>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/window.hpp>

#include "render_checks.hpp"

using namespace vk_window_lib;
using namespace test;

namespace
{
void TestCurves(Window& window)
{
    auto& canvas = window.GetCanvas();
    const float px = 1 / window.GetDisplayScale();
    auto target = window.GetDevice().CreateRenderTexture({40, 12});
    for (int segments : {1, 2, 32, std::numeric_limits<int>::max()})
    {
        Render(canvas, target, [&](Frame& f) {
            f.DrawCubicBezier({4 * px, 5 * px}, {14 * px, 5 * px}, {24 * px, 5 * px}, {34 * px, 5 * px}, {1, 0, 0, 0.5f}, 4 * px, segments);
        });
        const auto strip = target.ReadPixels({4, 5, 30, 1});
        for (int x = 0; x < 30; ++x)
            CheckPixel(strip, x, 0, half_red, "Straight Bezier joint");
    }

    Render(canvas, target, [&](Frame& f) {
        f.PushTransform(Transform2D::Translation(2 * px, px));
        f.DrawCubicBezier({4 * px, 2 * px}, {4 * px, 10 * px}, {32 * px, 10 * px}, {32 * px, 2 * px}, {1, 0, 0, 0.5f}, 4 * px);
        f.PopTransform();
    });
    const auto curve = target.ReadPixels();
    CheckPixel(curve, 20, 9, half_red, "Transformed Bezier midpoint");
    CheckPixel(curve, 20, 3, {0, 0, 0, 0}, "Bezier followed its chord");
    for (std::size_t i = 3; i < curve.rgba8.size(); i += 4)
        CheckTest(curve.rgba8[i] <= 129, "Overdraw along Bezier");

    // The path doubles back over itself. Both passes and the cusp are a single translucent stroke.
    Render(canvas, target, [&](Frame& f) {
        f.DrawCubicBezier({4 * px, 5 * px}, {36 * px, 5 * px}, {36 * px, 5 * px}, {4 * px, 5 * px}, {1, 0, 0, 0.5f}, 4 * px, 64);
    });
    const auto loop = target.ReadPixels();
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
    auto& canvas = window.GetCanvas();
    auto device = window.GetDevice();
    const auto atlas = device.CreateTexture(Image{{3, 1}, {0, 255, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255}}, true);
    const PixelRect tile{1, 0, 1, 1};
    const Rect rect{0, 0, 4 * px, px};
    auto target = device.CreateRenderTexture({4, 1});
    for (auto filter : {Canvas::Filter::Linear, Canvas::Filter::Nearest})
    {
        Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, atlas, {.source_pixels = tile, .filter = filter}); });
        const auto image = target.ReadPixels();
        for (int x = 0; x < 4; ++x)
            CheckPixel(image, x, 0, red, "Adjacent atlas tile bled into crop");
    }
    Render(canvas, target, [&](Frame& f) { f.DrawNinePatch(rect, atlas, {.source_pixels = tile}); });
    CheckPixel(target.ReadPixels(), 3, 0, red, "Nine-patch crop");
    Render(canvas, target, [&](Frame& f) { f.DrawTexture({0, 0, 2 * px, px}, atlas, {.source_pixels = PixelRect{1, 0, 2, 1}}); });
    const auto exact = target.ReadPixels();
    CheckPixel(exact, 0, 0, red, "First 1:1 texel");
    CheckPixel(exact, 1, 0, {0, 0, 255, 255}, "Second 1:1 texel");

    // The red tile straddles two different mip texels. Clamping UVs alone cannot undo their color mixing.
    const auto sheet = device.CreateTexture(Image{{4, 1}, {0, 255, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255}}, true);
    Render(canvas, target, [&](Frame& f) {
        f.DrawTexture({0, 0, px, px}, sheet, {.source_pixels = PixelRect{1, 0, 2, 1}});
        f.DrawNinePatch({px, 0, px, px}, sheet, {.source_pixels = PixelRect{1, 0, 2, 1}});
        f.DrawTexture({2 * px, 0, px, px}, sheet, {.source_pixels = PixelRect{1.25f, 0, 0.5f, 1}});
    });
    const auto small = target.ReadPixels();
    CheckPixel(small, 0, 0, red, "Minified atlas crop");
    CheckPixel(small, 1, 0, red, "Minified nine-patch crop");
    CheckPixel(small, 2, 0, red, "Sub-texel crop");

    Render(canvas, target, [&](Frame& f) {
        f.DrawTexture({0, 0, 2 * px, px}, sheet, {.source_pixels = PixelRect{0.75f, 0, 0.5f, 1}, .filter = Canvas::Filter::Nearest});
    });
    const auto fractional = target.ReadPixels();
    CheckPixel(fractional, 0, 0, {0, 255, 0, 255}, "First fractional nearest sample");
    CheckPixel(fractional, 1, 0, red, "Second fractional nearest sample");
}

void TestFiltering(Window& window)
{
    auto& canvas = window.GetCanvas();
    auto device = window.GetDevice();
    const float px = 1 / window.GetDisplayScale();
    const Rect rect{0, 0, 3 * px, px};
    const Image source{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 0}};
    auto texture = device.CreateTexture(source);
    CheckTest(texture.ReadPixels().rgba8 == source.rgba8, "Hidden RGB lost on upload");
    auto target = device.CreateRenderTexture({3, 1});
    Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, texture); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Transparent neighbor affected filtering");

    const std::array<Canvas::Vertex2D, 4> quad{{{{0, 0}, {0, 0}}, {{3 * px, 0}, {1, 0}}, {{3 * px, px}, {1, 1}}, {{0, px}, {0, 1}}}};
    const std::array<std::uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    Render(canvas, target, [&](Frame& f) { f.DrawMesh2D(quad, indices, texture); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Mesh filtering");

    const auto shader = device.CreateShader("vec4 shade(vec2 uv) { return sampleSource(uv); }");
    Render(canvas, target, [&](Frame& f) { f.DrawShader(rect, shader, texture); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Shader sampling");
    ExpectError<ShaderError>([&] { device.CreateShader("vec4 shade(vec2 uv) { return missing; }"); }, "Invalid GLSL accepted");

    const auto layer = device.CreateRenderTexture({2, 1});
    Render(canvas, layer, [&](Frame& f) { f.DrawRect({0, 0, px, px}, color_red); });
    Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, layer); });
    CheckPixel(target.ReadPixels(), 1, 0, half_red, "Render texture filtering");

    auto mip = device.CreateTexture(source, true);
    auto one = device.CreateRenderTexture({1, 1});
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
