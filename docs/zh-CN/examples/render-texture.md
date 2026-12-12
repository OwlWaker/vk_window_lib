# 绘制离屏纹理

[English](../../en/examples/render-texture.md) · 中文 · [API](../API.md) · [示例目录](README.md)

先把圆形画入一张 256 × 256 的纹理，再在同一个窗口帧里以两种尺寸显示已提交的纹理。

## C++20 程序

将可执行目标链接到 [`vk_window_lib::vk_window_lib`](../../../README.zh-CN.md#安装与链接)。

```cpp
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application 统一处理系统事件。每个 Window 都有独立的输入队列和画布。
    vk_window_lib::Application app;
    vk_window_lib::Window window;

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

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            // 两次绘制都读取同一个 layer，目标矩形决定它在窗口中的显示尺寸。
            frame.DrawTexture({16, 16, 128, 128}, layer);
            frame.DrawTexture({160, 16, 256, 256}, layer);
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

目标尺寸使用物理像素。除以窗口缩放比后得到离屏绘制所需的逻辑边长。两个目标都以左上角为原点。

## 相关 API

[`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标) · [用 `Render` 提交一帧](../API.md#用-render-提交一帧) · [纹理采样](../API.md#纹理采样)
