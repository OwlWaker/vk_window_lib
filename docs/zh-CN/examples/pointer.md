# 在指针位置画圆

[English](../../en/examples/pointer.md) · 中文 · [API](../API.md) · [示例目录](README.md)

按住鼠标左键，程序就在指针位置画一个圆。`GetMousePosition()` 和 `DrawCircle` 都使用逻辑点，坐标可以直接传递。按 Esc 或收到关闭请求时程序退出，暂时无法绘制或呈现时会短暂等待后重试。

## C++20 程序

将可执行目标链接到 [`vk_window_lib::vk_window_lib`](../../../README.zh-CN.md#安装与链接)。

```cpp
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application 统一处理系统事件。每个 Window 都有独立的输入队列和画布。
    vk_window_lib::Application application;
    vk_window_lib::Window window;
    application.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();

        // 快照保存本轮开始时发布的按键、鼠标按钮和指针位置等状态。
        const vk_window_lib::Input::Snapshot& snapshot = input.GetSnapshot();

        if (snapshot.GetState(vk_window_lib::Input::Key::Escape).pressed) return false;

        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        // 当前窗口的 Canvas 提供临时的 Frame 来记录绘制命令。FrameResult 表示这一帧的提交结果。
        const vk_window_lib::FrameResult result = window.GetCanvas().Render([&](vk_window_lib::Frame& frame) {
            if (snapshot.GetState(vk_window_lib::Input::MouseButton::Left).down)
            {
                frame.DrawCircle(snapshot.GetMousePosition(), 10, vk_window_lib::color_blue);
            }
        });

        if (result != vk_window_lib::FrameResult::Submitted) application.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

## 实现要点

关闭请求从事件队列读取。即使指针没有移动，也可以从快照取得当前鼠标按键状态。

## 相关 API

[读取事件队列](../API.md#读取事件队列) · [指针与滚动](../API.md#指针与滚动) · [绘制图形与轮廓](../API.md#绘制图形与轮廓)
