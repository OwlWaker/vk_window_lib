# Reuse a cached layer on refresh

English · [中文](../../zh-CN/examples/cached-layer.md) · [API](../API.md) · [Examples](README.md)

Resize the window. The panel stays centered. The program rerenders the window only when needed and keeps the original offscreen pixels.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

using namespace vk_window_lib;

int main()
{
    Application app;
    Window window;
    auto& canvas = window.GetCanvas();
    auto layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();
    const auto painted = canvas.Render(layer, [&](Frame& frame) {
        frame.DrawRect({0, 0, side, side}, color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, color_amber_400);
    });
    if (painted != FrameResult::Submitted) return 1;

    bool dirty = true;
    app.Run([&] {
        using Type = Input::Event::Type;
        while (const auto event = window.GetInput().NextEvent())
        {
            if (event->type == Type::CloseRequested) return false;
            if (event->type == Type::Refresh || event->type == Type::Resized ||
                event->type == Type::FramebufferResized || event->type == Type::Restored ||
                event->type == Type::ContentScaleChanged) dirty = true;
        }
        if (dirty)
        {
            const auto result = canvas.Render([&](Frame& frame) {
                const auto size = window.GetSize();
                frame.DrawTexture({size.width / 2 - 64, size.height / 2 - 64, 128, 128}, layer);
            });
            dirty = result != FrameResult::Submitted;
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
