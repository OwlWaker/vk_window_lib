# Share a texture between windows

English · [中文](../../zh-CN/examples/shared-device.md) · [API](../API.md) · [Examples](README.md)

Two windows draw the same four-color texture. Upload the pixels once and pass the first window’s device to the second window. Closing either window ends this example.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

using namespace vk_window_lib;

int main()
{
    Application app;
    Window first;
    Window::Options options;
    options.title = "Preview";
    options.device = first.GetDevice();
    Window second(options);
    const Image image{{2, 2}, {255, 0, 0, 255,   0, 255, 0, 255,
                              0, 0, 255, 255,   255, 255, 0, 255}};
    auto texture = first.GetDevice().CreateTexture(image);

    app.Run([&] {
        bool retry = false;
        for (auto* window : {&first, &second})
        {
            while (const auto event = window->GetInput().NextEvent())
            {
                if (event->type == Input::Event::Type::CloseRequested) return false;
            }
            const auto result = window->GetCanvas().Render([&](Frame& frame) {
                frame.DrawTexture({32, 32, 192, 192}, texture, {.filter = Canvas::Filter::Nearest});
            });
            if (result != FrameResult::Submitted) retry = true;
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

[Create a window](../API.md#create-a-window) · [Obtain and share a device](../API.md#obtain-and-share-a-device) · [Check ownership and sampling access](../API.md#check-ownership-and-sampling-access)
