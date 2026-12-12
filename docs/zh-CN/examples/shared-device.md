# 跨窗口共享纹理

[English](../../en/examples/shared-device.md) · 中文 · [API](../API.md) · [示例目录](README.md)

两个窗口绘制同一张四色纹理。像素只上传一次，第二个窗口在构造时接收第一个窗口的设备。关闭任一窗口即可结束示例。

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
    vk_window_lib::Window first;

    // 通过 Window::Options 让预览窗口使用第一个窗口的 GraphicsDevice，这样两个窗口就能绘制同一张纹理。
    vk_window_lib::Window::Options options;
    options.title = "Preview";
    options.device = first.GetDevice();
    vk_window_lib::Window second(options);

    // Image 在 CPU 内存中保存 RGBA 像素。CreateTexture 将它们上传到图形设备，生成可重复绘制的 Texture。
    const vk_window_lib::Image image{{2, 2}, {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255}};
    vk_window_lib::Texture texture = first.GetDevice().CreateTexture(image);

    app.Run([&] {
        bool retry = false;
        for (vk_window_lib::Window* window : {&first, &second})
        {
            // NextEvent 每次从当前窗口的 Input 队列中取出一个事件。
            while (const std::optional<vk_window_lib::Input::Event> event = window->GetInput().NextEvent())
            {
                if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
            }
            // 当前窗口的 Canvas 提供临时的 Frame 来记录绘制命令。FrameResult 表示这一帧的提交结果。
            const vk_window_lib::FrameResult result = window->GetCanvas().Render([&](vk_window_lib::Frame& frame) {
                // Nearest 使用最近邻采样，放大后仍能看清每个源像素的边界。
                frame.DrawTexture({32, 32, 192, 192}, texture, {.filter = vk_window_lib::Canvas::Filter::Nearest});
            });
            if (result != vk_window_lib::FrameResult::Submitted) retry = true;
        }
        if (retry) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

每个窗口有自己的画布和事件队列，一次 `Application::Run` 驱动两个窗口。可用 `IsSameDevice` 比较两个设备句柄以确认共享关系。

## 相关 API

[创建普通窗口](../API.md#创建普通窗口) · [取得与共享设备](../API.md#取得与共享设备) · [检查资源归属与采样条件](../API.md#检查资源归属与采样条件)
