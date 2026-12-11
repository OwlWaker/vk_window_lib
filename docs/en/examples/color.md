# Blend a translucent fill

English · [中文](../../zh-CN/examples/color.md) · [API](../API.md) · [Examples](README.md)

A blue circle straddles a red rectangle and a white rectangle. The two halves show how the same translucent fill blends with different backgrounds.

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

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawRect({32, 32, 240, 144}, color_white);
            frame.DrawRect({32, 32, 120, 144}, color_red);
            frame.DrawCircle({152, 104}, 60, MakeColor(0.0f, 0.0f, 1.0f, 0.5f));
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

`MakeColor` accepts straight sRGB and linear opacity. Leave blue at 1 and set opacity to 0.5. The renderer handles premultiplication.

## Related API

[Colors and palettes](../API.md#colors-and-palettes) · [Blend modes](../API.md#blend-modes) · [Shapes and outlines](../API.md#shapes-and-outlines)
