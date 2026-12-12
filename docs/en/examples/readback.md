# Save a render texture as PNG

English · [中文](../../zh-CN/examples/readback.md) · [API](../API.md) · [Examples](README.md)

A hidden window supplies the canvas. The program writes a 256 × 256 image to `layer.png` in the working directory and exits. An existing file of the same name will be replaced.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // The hidden window provides a graphics device and canvas for offscreen drawing.
    vk_window_lib::Window window(vk_window_lib::Window::Options{.visible = false});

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

    // ReadPixels copies the layer into a CPU Image. SavePng writes that image to disk.
    layer.ReadPixels().SavePng("layer.png");
}
```

## How it works

`ReadPixels` waits for the GPU copy and returns an independent CPU image. Read only after a successful submission on the device thread.

## Related API

[Read pixels from textures and views](../API.md#read-pixels-from-textures-and-views) · [Crop, resize and save PNG](../API.md#crop-resize-and-save-png) · [`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets)
