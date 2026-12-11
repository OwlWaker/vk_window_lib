# 叠加半透明填充色

[English](../../en/examples/color.md) · 中文 · [API](../API.md) · [示例目录](README.md)

蓝色圆形横跨红、白两块背景。观察圆的两半，可以看到同一个半透明填充色在不同背景上的混合效果。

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

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawRect({32, 32, 240, 144}, color_white);
            frame.DrawRect({32, 32, 120, 144}, color_red);
            frame.DrawCircle({152, 104}, 60, MakeColor(0.0f, 0.0f, 1.0f, 0.5f));
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

`MakeColor` 接收非预乘 sRGB 和线性不透明度。蓝色通道保持 1，不透明度设为 0.5。预乘由绘制器处理。

## 相关 API

[颜色与调色板](../API.md#颜色与调色板) · [混合模式](../API.md#混合模式) · [绘制图形与轮廓](../API.md#绘制图形与轮廓)
