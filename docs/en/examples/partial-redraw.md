# Partial redraw for a blinking caret

English · [中文](../../zh-CN/examples/partial-redraw.md) · [API](../API.md) · [Examples](README.md)

The blue caret blinks every half second. The first frame paints the whole window. Later frames repaint only the caret rectangle while the rest of the panel stays intact.

## When to redraw

- Leave `region` empty for the first frame. Even a rectangle as large as the window requests a partial redraw.
- The canvas clears the damaged area before drawing. Paint the panel there on both phases of the blink so the caret disappears cleanly. The callback keeps the original window coordinates.
- `Retry` keeps the request pending. `NeedsFullRedraw` clears the region and keeps the request pending. This example drops empty or cancelled requests. Resize and refresh events request a full frame.
- A partial frame limits drawing work. Presentation can still copy the entire canvas.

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
    const Rect caret{80, 64, 3, 32};
    WindowFrameOptions request{.background = color_white};
    bool dirty = true;
    bool visible = true;
    double nextBlink = Application::Now() + 0.5;

    app.Run([&] {
        using Type = Input::Event::Type;
        while (const auto event = window.GetInput().NextEvent())
        {
            if (event->type == Type::CloseRequested) return false;
            if (event->type == Type::Refresh || event->type == Type::Resized ||
                event->type == Type::FramebufferResized || event->type == Type::Restored ||
                event->type == Type::ContentScaleChanged)
            {
                request.region.reset();
                dirty = true;
            }
        }

        const double now = Application::Now();
        if (now >= nextBlink)
        {
            visible = !visible;
            nextBlink = now + 0.5;
            if (!dirty) request.region = caret;
            dirty = true;
        }

        if (dirty)
        {
            const auto result = canvas.Render(request, [&](Frame& frame) {
                frame.DrawRoundedRect({48, 48, 280, 64}, 8, color_gray_100);
                if (visible) frame.DrawRect(caret, color_blue_700);
            });
            if (result == FrameResult::NeedsFullRedraw) request.region.reset();
            else if (result != FrameResult::Retry) dirty = false;
        }

        const double wait = dirty ? 1.0 / 60.0 : nextBlink - Application::Now();
        if (wait > 0) app.WaitEvents(wait);
        return true;
    });
}
```

## Related API

[Partial redraw](../API.md#partial-redraw) · [Submit a frame with `Render`](../API.md#submit-a-frame-with-render) · [Run the event loop](../API.md#run-the-event-loop) · [Frame size, clearing and cancellation](../API.md#frame-size-clearing-and-cancellation)
