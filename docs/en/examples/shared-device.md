# Share a texture between windows

English · [中文](../../zh-CN/examples/shared-device.md) · [API](../API.md) · [Examples](README.md)

Two windows draw the same four-color texture. Upload the pixels once and pass the first window’s device to the second window. Closing either window ends this example.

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
    vk_window_lib::Window first;

    // Window::Options gives the preview the same GraphicsDevice as the first window so both can draw the same texture.
    vk_window_lib::Window::Options options;
    options.title = "Preview";
    options.device = first.GetDevice();
    vk_window_lib::Window second(options);

    // Image holds RGBA pixels in CPU memory. CreateTexture uploads them to the graphics device once.
    const vk_window_lib::Image image{{2, 2}, {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255}};
    vk_window_lib::Texture texture = first.GetDevice().CreateTexture(image);

    app.Run([&] {
        bool retry = false;
        for (vk_window_lib::Window* window : {&first, &second})
        {
            // NextEvent drains this window’s Input queue one event at a time.
            while (const std::optional<vk_window_lib::Input::Event> event = window->GetInput().NextEvent())
            {
                if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
            }
            // The current window’s Canvas supplies a temporary Frame to record commands. FrameResult reports the submission outcome.
            const vk_window_lib::FrameResult result = window->GetCanvas().Render([&](vk_window_lib::Frame& frame) {
                // Nearest keeps each source pixel sharply defined when enlarged.
                frame.DrawTexture({32, 32, 192, 192}, texture, {.filter = vk_window_lib::Canvas::Filter::Nearest});
            });
            if (result != vk_window_lib::FrameResult::Submitted) retry = true;
        }
        if (retry) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

Each window owns its canvas and queue. One call to `Application::Run` drives both. To verify sharing, compare the two device handles with `IsSameDevice`.

## Related API

[Create a standard window](../API.md#create-a-standard-window) · [Obtain and share a device](../API.md#obtain-and-share-a-device) · [Check ownership and sampling access](../API.md#check-ownership-and-sampling-access)
