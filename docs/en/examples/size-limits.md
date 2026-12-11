# Constrain the window size

English · [中文](../../zh-CN/examples/size-limits.md) · [API](../API.md) · [Examples](README.md)

Resize the window by dragging an edge. A blue rectangle keeps a 20-point margin. The content area can range from 640 × 480 to 1600 × 900 logical points.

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
    window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            const auto size = window.GetSize();
            frame.DrawRect({20, 20, size.width - 40, size.height - 40}, color_blue_500);
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

Passing `{}` to `SetSizeLimits` clears both bounds. In windowed mode a change of limits can immediately resize the content.

## Related API

[Position, size and scale](../API.md#position-size-and-scale) · [Resize policy and live resize](../API.md#resize-policy-and-live-resize)
