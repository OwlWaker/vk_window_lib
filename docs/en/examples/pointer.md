# Draw at the pointer

English · [中文](../../zh-CN/examples/pointer.md) · [API](../API.md) · [Examples](README.md)

Hold the left mouse button to draw a circle at the pointer. The position from `GetMousePosition()` goes straight into `DrawCircle` because both use logical points. Escape or a close request exits the program. If drawing is temporarily unavailable, the loop waits briefly before retrying.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application pumps events for all windows. Each Window owns its input queue and canvas.
    vk_window_lib::Application application;
    vk_window_lib::Window window;
    application.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();

        // The snapshot holds the key, button and pointer states published at the start of this iteration.
        const vk_window_lib::Input::Snapshot& snapshot = input.GetSnapshot();

        if (snapshot.GetState(vk_window_lib::Input::Key::Escape).pressed) return false;

        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        // The current window’s Canvas supplies a temporary Frame to record commands. FrameResult reports the submission outcome.
        const vk_window_lib::FrameResult result = window.GetCanvas().Render([&](vk_window_lib::Frame& frame) {
            if (snapshot.GetState(vk_window_lib::Input::MouseButton::Left).down)
            {
                frame.DrawCircle(snapshot.GetMousePosition(), 10, vk_window_lib::color_blue);
            }
        });

        if (result != vk_window_lib::FrameResult::Submitted) application.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

## How it works

The event queue preserves close requests. The snapshot supplies the current button state even when the pointer stays still.

## Related API

[Read the event queue](../API.md#read-the-event-queue) · [Pointer and scrolling](../API.md#pointer-and-scrolling) · [Shapes and outlines](../API.md#shapes-and-outlines)
