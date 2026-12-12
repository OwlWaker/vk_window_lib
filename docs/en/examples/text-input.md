# Cache and draw committed text

English · [中文](../../zh-CN/examples/text-input.md) · [API](../API.md) · [Examples](README.md)

Type in the window. The program appends committed UTF-8 once per event pump and clips the result to the white field. This example only appends text. It does not implement editing keys.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <optional>
#include <string>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application pumps events for all windows. Each Window owns its input queue and canvas.
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Canvas schedules drawing for this window or an offscreen texture.
    vk_window_lib::Canvas& canvas = window.GetCanvas();

    // value accumulates committed UTF-8 text. Use the same TextFont to prepare glyphs and draw them.
    std::string value;
    const vk_window_lib::TextFont font{.size = 24};

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        // Append this snapshot’s text once, then prepare missing glyphs while the canvas is idle.
        value.append(input.GetSnapshot().GetTextInput());
        if (!canvas.IsFontCached(value, font)) canvas.CacheText(value, font);

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            frame.DrawRect({12, 12, 480, 64}, vk_window_lib::color_white);

            // The scissor clips drawing to the text field until PopScissor restores the previous clip.
            frame.PushScissor({20, 16, 464, 56});
            frame.DrawText({20, 20}, 464, value, vk_window_lib::color_black, font);
            frame.PopScissor();
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

Check the complete string on the idle canvas, including after a scale change. Reading input inside `Render` could append the same text twice if drawing is retried.

## Related API

[Read committed text](../API.md#read-committed-text) · [Cache and remove glyphs](../API.md#cache-and-remove-glyphs) · [Draw cached text](../API.md#draw-cached-text)
