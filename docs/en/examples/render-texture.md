# Draw an offscreen texture

English · [中文](../../zh-CN/examples/render-texture.md) · [API](../API.md) · [Examples](README.md)

Draw a circle into a 256 × 256 texture, then show the submitted texture at two sizes in a single window frame.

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
    auto layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();
    const auto painted = canvas.Render(layer, [&](Frame& frame) {
        frame.DrawRect({0, 0, side, side}, color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, color_amber_400);
    });
    if (painted != FrameResult::Submitted) return 1;

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawTexture({16, 16, 128, 128}, layer);
            frame.DrawTexture({160, 16, 256, 256}, layer);
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

The target size is in physical pixels. Dividing by the display scale gives the logical side length for the offscreen draw. Both targets use a top-left origin.

## Related API

[`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets) · [Submit a frame with `Render`](../API.md#submit-a-frame-with-render) · [Texture sampling](../API.md#texture-sampling)
