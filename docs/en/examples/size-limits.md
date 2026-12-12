# Constrain the window size

English · [中文](../../zh-CN/examples/size-limits.md) · [API](../API.md) · [Examples](README.md)

Resize the window by dragging an edge. A blue rectangle keeps a 20-point margin. The content area can range from 640 × 480 to 1600 × 900 logical points.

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

    // SizeLimits constrains the content area in logical points. The current size still depends on the user’s resize.
    window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            // Size gives the current content width and height in logical points.
            const vk_window_lib::Size size = window.GetSize();
            frame.DrawRect({20, 20, size.width - 40, size.height - 40}, vk_window_lib::color_blue_500);
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

Passing `{}` to `SetSizeLimits` clears both bounds. In windowed mode a change of limits can immediately resize the content.

## Related API

[Position, size and scale](../API.md#position-size-and-scale) · [Resize policy and live resize](../API.md#resize-policy-and-live-resize)
