# 将离屏纹理保存为 PNG

[English](../../en/examples/readback.md) · 中文 · [API](../API.md) · [示例目录](README.md)

程序通过隐藏窗口取得画布，生成 256 × 256 的图像，写入工作目录中的 `layer.png` 后退出。已有同名文件会被替换。

## C++20 程序

将可执行目标链接到 [`vk_window_lib::vk_window_lib`](../../../README.zh-CN.md#安装与链接)。

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // 隐藏窗口提供图形设备和画布，整个过程无需显示窗口。
    vk_window_lib::Window window(vk_window_lib::Window::Options{.visible = false});

    // Canvas 负责把绘制命令提交到窗口或离屏纹理。
    vk_window_lib::Canvas& canvas = window.GetCanvas();

    // GraphicsDevice 创建一张 256 × 256 像素的离屏纹理。绘制前用显示缩放比例把边长换算成逻辑点。
    vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();

    // 这次 Frame 的绘制目标是 layer。先通过 painted 确认提交成功，再读取或绘制这张纹理。
    const vk_window_lib::FrameResult painted = canvas.Render(layer, [&](vk_window_lib::Frame& frame) {
        frame.DrawRect({0, 0, side, side}, vk_window_lib::color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_amber_400);
    });
    if (painted != vk_window_lib::FrameResult::Submitted) return 1;

    // ReadPixels 将纹理像素读回 CPU，返回 Image。SavePng 把这张图像写入文件。
    layer.ReadPixels().SavePng("layer.png");
}
```

## 实现要点

`ReadPixels` 会等待 GPU 复制完成并返回独立的 CPU 图像。请在成功提交后于设备所属线程读回。

## 相关 API

[读回纹理与视图的像素](../API.md#读回纹理与视图的像素) · [裁切、缩放与保存 PNG](../API.md#裁切缩放与保存-png) · [`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标)
