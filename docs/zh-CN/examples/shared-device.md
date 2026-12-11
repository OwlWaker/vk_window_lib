# 跨窗口共享纹理

[English](../../en/examples/shared-device.md) · 中文 · [API](../API.md) · [示例目录](README.md)

两个窗口绘制同一张四色纹理。像素只上传一次，第二个窗口在构造时接收第一个窗口的设备。关闭任一窗口即可结束示例。

## C++20 程序

将可执行目标链接到 [`vk_window_lib::vk_window_lib`](../../../README.zh-CN.md#安装与链接)。

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

using namespace vk_window_lib;

int main()
{
    Application app;
    Window first;
    Window::Options options;
    options.title = "Preview";
    options.device = first.GetDevice();
    Window second(options);
    const Image image{{2, 2}, {255, 0, 0, 255,   0, 255, 0, 255,
                              0, 0, 255, 255,   255, 255, 0, 255}};
    auto texture = first.GetDevice().CreateTexture(image);

    app.Run([&] {
        bool retry = false;
        for (auto* window : {&first, &second})
        {
            while (const auto event = window->GetInput().NextEvent())
            {
                if (event->type == Input::Event::Type::CloseRequested) return false;
            }
            const auto result = window->GetCanvas().Render([&](Frame& frame) {
                frame.DrawTexture({32, 32, 192, 192}, texture, {.filter = Canvas::Filter::Nearest});
            });
            if (result != FrameResult::Submitted) retry = true;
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

[创建窗口](../API.md#创建窗口) · [取得与共享设备](../API.md#取得与共享设备) · [检查资源归属与采样条件](../API.md#检查资源归属与采样条件)
