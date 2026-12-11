# 限制窗口尺寸

[English](../../en/examples/size-limits.md) · 中文 · [API](../API.md) · [示例目录](README.md)

拖动窗口边缘时，蓝色矩形始终保留 20 个逻辑点的边距。内容区的最小尺寸为 640 × 480，最大尺寸为 1600 × 900，单位为逻辑点。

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
    window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            const auto size = window.GetSize();
            frame.DrawRect({20, 20, size.width - 40, size.height - 40}, color_blue_500);
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

给 `SetSizeLimits` 传入 `{}` 可清除上下限。在窗口模式下，修改限制可能立即改变内容区尺寸。

## 相关 API

[位置、尺寸与缩放](../API.md#位置尺寸与缩放) · [尺寸限制与实时调整](../API.md#尺寸限制与实时调整)
