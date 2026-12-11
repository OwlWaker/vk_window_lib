# Cache and draw committed text

English · [中文](../../zh-CN/examples/text-input.md) · [API](../API.md) · [Examples](README.md)

Type in the window. The program appends committed UTF-8 once per event pump and clips the result to the white field. This example only appends text. It does not implement editing keys.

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
    std::string value;
    const TextFont font{.size = 24};

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }
        value.append(input.GetSnapshot().GetTextInput());
        if (!canvas.IsFontCached(value, font)) canvas.CacheText(value, font);
        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawRect({12, 12, 480, 64}, color_white);
            frame.PushScissor({20, 16, 464, 56});
            frame.DrawText({20, 20}, 464, value, color_black, font);
            frame.PopScissor();
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

Check the complete string on the idle canvas, including after a scale change. Reading input inside `Render` could append the same text twice if drawing is retried.

## Related API

[Read committed text](../API.md#read-committed-text) · [Cache and remove glyphs](../API.md#cache-and-remove-glyphs) · [Draw cached text](../API.md#draw-cached-text)
