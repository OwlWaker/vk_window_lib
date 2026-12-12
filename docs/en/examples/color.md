# Blend a translucent fill

English · [中文](../../zh-CN/examples/color.md) · [API](../API.md) · [Examples](README.md)

A blue circle straddles a red rectangle and a white rectangle. The two halves show how the same translucent fill blends with different backgrounds.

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

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            frame.DrawRect({32, 32, 240, 144}, vk_window_lib::color_white);
            frame.DrawRect({32, 32, 120, 144}, vk_window_lib::color_red);

            // MakeColor sets alpha to 0.5 so the red and white backgrounds both show through the blue circle.
            frame.DrawCircle({152, 104}, 60, vk_window_lib::MakeColor(0.0f, 0.0f, 1.0f, 0.5f));
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

`MakeColor` accepts straight sRGB and linear opacity. Leave blue at 1 and set opacity to 0.5. The renderer handles premultiplication.

## Related API

[Colors and palettes](../API.md#colors-and-palettes) · [Blend modes](../API.md#blend-modes) · [Shapes and outlines](../API.md#shapes-and-outlines)
