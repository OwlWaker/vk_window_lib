# 刷新窗口时复用缓存图层

[English](../../en/examples/cached-layer.md) · 中文 · [API](../API.md) · [示例目录](README.md)

调整窗口尺寸，面板会保持居中。程序仅在需要时重绘窗口，并始终复用首次生成的离屏像素。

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

    // dirty 表示窗口仍需重绘。
    bool dirty = true;
    app.Run([&] {
        // NextEvent 每次从当前窗口的 Input 队列中取出一个事件。
        while (const std::optional<vk_window_lib::Input::Event> event = window.GetInput().NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
            if (event->type == vk_window_lib::Input::Event::Type::Refresh || event->type == vk_window_lib::Input::Event::Type::Resized ||
                event->type == vk_window_lib::Input::Event::Type::FramebufferResized || event->type == vk_window_lib::Input::Event::Type::Restored ||
                event->type == vk_window_lib::Input::Event::Type::ContentScaleChanged)
                dirty = true;
        }
        if (dirty)
        {
            // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
            const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
                // Size 保存窗口内容区当前的宽度和高度，单位为逻辑点。
                const vk_window_lib::Size size = window.GetSize();
                frame.DrawTexture({size.width / 2 - 64, size.height / 2 - 64, 128, 128}, layer);
            });
            dirty = result != vk_window_lib::FrameResult::Submitted;
        }
        if (dirty) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

窗口提交成功后清除 `dirty`。呈现需要重试时保留该标记，下一轮继续提交窗口帧，无需重新生成图层。

## 相关 API

[`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标) · [事件类型与字段](../API.md#事件类型与字段) · [运行事件循环](../API.md#运行事件循环)
