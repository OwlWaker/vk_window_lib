# Reuse a cached layer on refresh

English · [中文](../../zh-CN/examples/cached-layer.md) · [API](../API.md) · [Examples](README.md)

Resize the window. The panel stays centered. The program rerenders the window only when needed and keeps the original offscreen pixels.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application pumps events for all windows. Each Window owns its input queue and canvas.
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Canvas schedules drawing for this window or an offscreen texture.
    vk_window_lib::Canvas& canvas = window.GetCanvas();

    // The GraphicsDevice creates a 256 × 256 pixel offscreen target. Convert its side length to logical points for drawing.
    vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();

    // Frame records commands into layer. Check the submission result before reading or sampling the layer.
    const vk_window_lib::FrameResult painted = canvas.Render(layer, [&](vk_window_lib::Frame& frame) {
        frame.DrawRect({0, 0, side, side}, vk_window_lib::color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_amber_400);
    });
    if (painted != vk_window_lib::FrameResult::Submitted) return 1;

    // dirty keeps the redraw pending until the window is updated.
    bool dirty = true;
    app.Run([&] {
        // NextEvent drains this window’s Input queue one event at a time.
        while (const std::optional<vk_window_lib::Input::Event> event = window.GetInput().NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
            if (event->type == vk_window_lib::Input::Event::Type::Refresh || event->type == vk_window_lib::Input::Event::Type::Resized ||
                event->type == vk_window_lib::Input::Event::Type::FramebufferResized || event->type == vk_window_lib::Input::Event::Type::Restored ||
                event->type == vk_window_lib::Input::Event::Type::ContentScaleChanged)
                dirty = true;
        }
        if (dirty)
        {
            // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
            const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
                // Size gives the current content width and height in logical points.
                const vk_window_lib::Size size = window.GetSize();
                frame.DrawTexture({size.width / 2 - 64, size.height / 2 - 64, 128, 128}, layer);
            });
            dirty = result != vk_window_lib::FrameResult::Submitted;
        }
        if (dirty) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

A successful window submission clears `dirty`. A failed presentation keeps it set, so the loop retries without rebuilding the layer.

## Related API

[`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets) · [Event types and fields](../API.md#event-types-and-fields) · [Run the event loop](../API.md#run-the-event-loop)
