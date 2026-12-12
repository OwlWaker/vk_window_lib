#include <iostream>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>

#include "render_checks.hpp"
#include "texture.hpp"
#include "vulkan/resources.hpp"

using namespace vk_window_lib;
using namespace test;

namespace
{
const Image green_pixel{{1, 1}, {0, 255, 0, 255}};
const Image red_pixel{{1, 1}, {255, 0, 0, 255}};

void TestRollback(Window& window)
{
    Canvas& canvas = window.GetCanvas();
    GraphicsDevice device = window.GetDevice();
    Texture texture = device.CreateTexture(red_pixel);
    RenderTexture target = device.CreateRenderTexture({1, 1});
    const Rect rect{0, 0, 1, 1};
    CheckTest(!device.CanSample(target), "Uninitialized target was sampleable");
    ExpectError<StateError>([&] { target.ReadPixels(); }, "Uninitialized target was readable");

    Render(canvas, target, [&](Frame& f) {
        CheckTest(!device.CanSample(target), "Active writer was sampleable");
        ExpectError<StateError>([&] { f.DrawTexture(rect, target); }, "Target sampled itself");
        ExpectError<ArgumentError>([&] { f.DrawTexture(rect, texture, {.source_pixels = PixelRect{0, 0, 2, 1}}); }, "Invalid crop accepted");
        f.DrawTexture(rect, texture);
    });
    CheckPixel(target.ReadPixels(), 0, 0, red, "Valid draw after a usage error");

    const FrameResult cancelled = canvas.Render(target, [&](Frame& f) {
        f.DrawTexture(rect, texture);
        ExpectError<StateError>([&] { texture.Update({0, 0, 1, 1}, green_pixel.rgba8); }, "Pending sample allowed an update");
        f.Cancel();
    });
    CheckTest(cancelled == FrameResult::Cancelled && device.CanSample(target), "Cancel left an active writer");
    texture.Update({0, 0, 1, 1}, green_pixel.rgba8);
    CheckPixel(target.ReadPixels(), 0, 0, red, "Cancelled frame changed committed pixels");

    struct CallbackError
    {
    };
    ExpectError<CallbackError>(
        [&] {
            (void)canvas.Render(target, [&](Frame& f) {
                f.DrawTexture(rect, texture);
                throw CallbackError{};
            });
        },
        "Render swallowed a callback exception");
    texture.Update({0, 0, 1, 1}, red_pixel.rgba8);
    ExpectError<TextureUsageError>([&] { texture.Update({1, 0, 1, 1}, green_pixel.rgba8); }, "Out-of-bounds update succeeded");
    CheckTest(texture.ReadPixels().rgba8 == red_pixel.rgba8, "Failed update changed source pixels");
    Render(canvas, target, [&](Frame& f) { f.DrawTexture(rect, texture); });
    CheckPixel(target.ReadPixels(), 0, 0, red, "Rendering after a callback exception");
}

void TestSharedUploads(Window& first, Window::Options options)
{
    GraphicsDevice device = first.GetDevice();
    options.device = device;
    Window second(options);
    CheckTest(second.GetDevice().IsSameDevice(device), "Windows did not share the requested device");
    Texture texture = device.CreateTexture(Image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 0}}, true);
    const GraphicsDevice::UploadStats start = device.GetUploadStats();
    const RenderTexture a = device.CreateRenderTexture({1, 1});
    const RenderTexture b = device.CreateRenderTexture({1, 1});
    // Reuse all staging slots repeatedly. No readback or host wait separates the submissions.
    for (int i = 0; i < 24; ++i)
    {
        const bool even = i % 2 == 0;
        Window* window = &second;
        const RenderTexture* target = &b;
        const Image* pixel = &green_pixel;
        if (even)
        {
            window = &first;
            target = &a;
            pixel = &red_pixel;
        }
        const float px = 1 / window->GetDisplayScale();
        texture.Update({0, 0, 1, 1}, pixel->rgba8);
        Render(window->GetCanvas(), *target, [&](Frame& f) { f.DrawTexture({0, 0, px, px}, texture); });
    }
    CheckTest(device.GetUploadStats().upload_submissions >= start.upload_submissions + 24, "Missing upload submissions");
    CheckPixel(a.ReadPixels(), 0, 0, half_red, "Previous frame sampled a later upload");
    CheckPixel(b.ReadPixels(), 0, 0, {0, 255, 0, 128}, "Stale mip after update");
    Render(first.GetCanvas(), a, [&](Frame& f) { f.DrawTexture({0, 0, 1, 1}, b); });
    CheckPixel(a.ReadPixels(), 0, 0, {0, 255, 0, 128}, "Shared render target sampling");
}

void TestText(Window& window)
{
    Canvas& canvas = window.GetCanvas();
    const RenderTexture target = window.GetDevice().CreateRenderTexture({192, 96});
    canvas.CacheText("A", {});
    canvas.CacheText("Café", {});
    CheckTest(canvas.IsFontCached("Café", {}), "UTF-8 text was not cached");
    canvas.CacheText("B", {});
    CheckTest(canvas.IsFontCached("AB", {}), "Glyph cache was not reusable");
    canvas.RemoveTextCache("B", {});
    CheckTest(canvas.IsFontCached("A", {}) && !canvas.IsFontCached("B", {}), "Glyph eviction affected unrelated text");
    Render(canvas, target, [&](Frame& f) {
        ExpectError<GlyphCacheMissError>([&] { f.DrawText({}, 50, "B", color_white, {}); }, "Uncached glyph drawn");
        f.DrawText({}, 50, "A", color_white, {});
        f.DrawText({0, 20}, 60, "Café", color_white, {});
    });
    const Image image = target.ReadPixels();
    bool has_ink = false;
    for (std::size_t i = 3; i < image.rgba8.size(); i += 4)
        has_ink |= image.rgba8[i] != 0;
    CheckTest(has_ink, "Cached text produced no ink");
    canvas.CacheText("B", {});
    CheckTest(canvas.IsFontCached("AB", {}), "Evicted glyph could not be cached again");
}

void TestDeviceRecovery(Window& window, const Window::Options& options)
{
    GraphicsDevice device = window.GetDevice();
    RenderTexture old = device.CreateRenderTexture({1, 1});
    Render(window.GetCanvas(), old, [](Frame& f) { f.DrawRect({0, 0, 1, 1}, color_red); });
    CheckPixel(old.ReadPixels(), 0, 0, red, "Pre-loss readback");

    // Exercise the same error observer as a failed Vulkan call without resetting the real graphics driver.
    detail::DeviceAccess::Get(device)->device_resources->ObserveResult(VK_ERROR_DEVICE_LOST);
    CheckTest(device.GetStatus() == GraphicsDevice::Status::Lost && !device.CanSample(old), "Lost device remained usable");
    ExpectError<DeviceUnavailableError>([&] { old.ReadPixels(); }, "Lost device allowed readback");
    ExpectError<DeviceUnavailableError>([&] { device.CreateTexture(red_pixel); }, "Lost device allowed uploads");

    Window replacement(options);
    GraphicsDevice next = replacement.GetDevice();
    CheckTest(next.IsUsable() && next.GetGeneration() != device.GetGeneration(), "Failed to replace a lost device");
    CheckTest(!next.CanSample(old), "Stale resource crossed a device generation");
    RenderTexture target = next.CreateRenderTexture({1, 1});
    Render(replacement.GetCanvas(), target, [&](Frame& f) {
        ExpectError<DeviceMismatchError>([&] { f.DrawTexture({0, 0, 1, 1}, old); }, "Old target accepted by a replacement device");
        f.DrawRect({0, 0, 1, 1}, color_red);
    });
    CheckPixel(target.ReadPixels(), 0, 0, red, "Post-loss readback");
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
    TestRollback(window);
    TestSharedUploads(window, options);
    TestText(window);
    TestDeviceRecovery(window, options);
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
