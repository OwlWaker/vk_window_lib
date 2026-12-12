# 限制窗口尺寸

[English](../../en/examples/size-limits.md) · 中文 · [API](../API.md) · [示例目录](README.md)

拖动窗口边缘时，蓝色矩形始终保留 20 个逻辑点的边距。内容区的最小尺寸为 640 × 480，最大尺寸为 1600 × 900，单位为逻辑点。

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

    // SizeLimits 用逻辑点限定内容区的最小和最大尺寸。用户仍可在此范围内调整窗口。
    window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            // Size 保存窗口内容区当前的宽度和高度，单位为逻辑点。
            const vk_window_lib::Size size = window.GetSize();
            frame.DrawRect({20, 20, size.width - 40, size.height - 40}, vk_window_lib::color_blue_500);
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

给 `SetSizeLimits` 传入 `{}` 可清除上下限。在窗口模式下，修改限制可能立即改变内容区尺寸。

## 相关 API

[位置、尺寸与缩放](../API.md#位置尺寸与缩放) · [尺寸限制与实时调整](../API.md#尺寸限制与实时调整)
