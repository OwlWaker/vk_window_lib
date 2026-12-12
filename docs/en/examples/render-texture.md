# Draw an offscreen texture

English · [中文](../../zh-CN/examples/render-texture.md) · [API](../API.md) · [Examples](README.md)

Draw a circle into a 256 × 256 texture, then show the submitted texture at two sizes in a single window frame.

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

    // The GraphicsDevice creates a 256 × 256 pixel offscreen target. Convert its side length to logical points for drawing.
    vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();

    // Frame records commands into layer. Check the submission result before reading or sampling the layer.
    const vk_window_lib::FrameResult painted = canvas.Render(layer, [&](vk_window_lib::Frame& frame) {
        frame.DrawRect({0, 0, side, side}, vk_window_lib::color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_amber_400);
    });
    if (painted != vk_window_lib::FrameResult::Submitted) return 1;

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            // Both draws sample the same layer. The destination rectangle sets the displayed size.
            frame.DrawTexture({16, 16, 128, 128}, layer);
            frame.DrawTexture({160, 16, 256, 256}, layer);
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

The target size is in physical pixels. Dividing by the display scale gives the logical side length for the offscreen draw. Both targets use a top-left origin.

## Related API

[`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets) · [Submit a frame with `Render`](../API.md#submit-a-frame-with-render) · [Texture sampling](../API.md#texture-sampling)
