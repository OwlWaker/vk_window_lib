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

    // caret bounds the cursor in logical points. An empty request.region redraws the window. Set it to caret to redraw just that area.
    const vk_window_lib::Rect caret{80, 64, 3, 32};
    vk_window_lib::WindowFrameOptions request{.background = vk_window_lib::color_white};

    // dirty requests a redraw, visible controls the caret, and nextBlink schedules the next toggle.
    bool dirty = true;
    bool visible = true;
    double nextBlink = vk_window_lib::Application::Now() + 0.5;

    app.Run([&] {
        // NextEvent drains this window’s Input queue one event at a time.
        while (const std::optional<vk_window_lib::Input::Event> event = window.GetInput().NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
            if (event->type == vk_window_lib::Input::Event::Type::Refresh || event->type == vk_window_lib::Input::Event::Type::Resized ||
                event->type == vk_window_lib::Input::Event::Type::FramebufferResized || event->type == vk_window_lib::Input::Event::Type::Restored ||
                event->type == vk_window_lib::Input::Event::Type::ContentScaleChanged)
            {
                request.region.reset();
                dirty = true;
            }
        }

        const double now = vk_window_lib::Application::Now();
        if (now >= nextBlink)
        {
            visible = !visible;
            nextBlink = now + 0.5;
            if (!dirty) request.region = caret;
            dirty = true;
        }

        if (dirty)
        {
            // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
            const vk_window_lib::FrameResult result = canvas.Render(request, [&](vk_window_lib::Frame& frame) {
                frame.DrawRoundedRect({48, 48, 280, 64}, 8, vk_window_lib::color_gray_100);
                if (visible) frame.DrawRect(caret, vk_window_lib::color_blue_700);
            });

            // NeedsFullRedraw discards the region. Retry keeps the same request pending.
            if (result == vk_window_lib::FrameResult::NeedsFullRedraw) request.region.reset();
            else if (result != vk_window_lib::FrameResult::Retry) dirty = false;
        }

        double wait = nextBlink - vk_window_lib::Application::Now();

        if (dirty) wait = 1.0 / 60.0;

        if (wait > 0) app.WaitEvents(wait);
        return true;
    });
}
```

## Related API

[Partial redraw](../API.md#partial-redraw) · [Submit a frame with `Render`](../API.md#submit-a-frame-with-render) · [Run the event loop](../API.md#run-the-event-loop) · [Frame size, clearing and cancellation](../API.md#frame-size-clearing-and-cancellation)
