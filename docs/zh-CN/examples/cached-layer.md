# 刷新窗口时复用缓存图层

[English](../../en/examples/cached-layer.md) · 中文 · [API](../API.md) · [示例目录](README.md)

调整窗口尺寸，面板会保持居中。程序仅在需要时重绘窗口，并始终复用首次生成的离屏像素。

## C++20 程序

将可执行目标链接到 [`vk_window_lib::vk_window_lib`](../../../README.zh-CN.md#安装与链接)。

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

    bool dirty = true;
    app.Run([&] {
        using Type = Input::Event::Type;
        while (const auto event = window.GetInput().NextEvent())
        {
            if (event->type == Type::CloseRequested) return false;
            if (event->type == Type::Refresh || event->type == Type::Resized ||
                event->type == Type::FramebufferResized || event->type == Type::Restored ||
                event->type == Type::ContentScaleChanged) dirty = true;
        }
        if (dirty)
        {
            const auto result = canvas.Render([&](Frame& frame) {
                const auto size = window.GetSize();
                frame.DrawTexture({size.width / 2 - 64, size.height / 2 - 64, 128, 128}, layer);
            });
            dirty = result != FrameResult::Submitted;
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
