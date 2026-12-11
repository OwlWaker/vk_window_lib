# Save a render texture as PNG

English · [中文](../../zh-CN/examples/readback.md) · [API](../API.md) · [Examples](README.md)

A hidden window supplies the canvas. The program writes a 256 × 256 image to `layer.png` in the working directory and exits. An existing file of the same name will be replaced.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

using namespace vk_window_lib;

int main()
{
    Window window(Window::Options{.visible = false});
    auto& canvas = window.GetCanvas();
    auto layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();
    const auto painted = canvas.Render(layer, [&](Frame& frame) {
        frame.DrawRect({0, 0, side, side}, color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, color_amber_400);
    });
    if (painted != FrameResult::Submitted) return 1;
    layer.ReadPixels().SavePng("layer.png");
}
```

## How it works

`ReadPixels` waits for the GPU copy and returns an independent CPU image. Read only after a successful submission on the device thread.

## Related API

[Read pixels from textures and views](../API.md#read-pixels-from-textures-and-views) · [Crop, resize and save PNG](../API.md#crop-resize-and-save-png) · [`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets)
