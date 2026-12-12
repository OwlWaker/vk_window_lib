# 叠加半透明填充色

[English](../../en/examples/color.md) · 中文 · [API](../API.md) · [示例目录](README.md)

蓝色圆形横跨红、白两块背景。观察圆的两半，可以看到同一个半透明填充色在不同背景上的混合效果。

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

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            frame.DrawRect({32, 32, 240, 144}, vk_window_lib::color_white);
            frame.DrawRect({32, 32, 120, 144}, vk_window_lib::color_red);

            // MakeColor 的最后一个参数表示不透明度。设为 0.5 后，蓝色圆形下方的红白背景仍然可见。
            frame.DrawCircle({152, 104}, 60, vk_window_lib::MakeColor(0.0f, 0.0f, 1.0f, 0.5f));
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

`MakeColor` 接收非预乘 sRGB 和线性不透明度。蓝色通道保持 1，不透明度设为 0.5。预乘由绘制器处理。

## 相关 API

[颜色与调色板](../API.md#颜色与调色板) · [混合模式](../API.md#混合模式) · [绘制图形与轮廓](../API.md#绘制图形与轮廓)
