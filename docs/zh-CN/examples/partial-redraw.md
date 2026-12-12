# 局部重绘闪烁的光标

[English](../../en/examples/partial-redraw.md) · 中文 · [API](../API.md) · [示例目录](README.md)

蓝色光标每半秒切换一次显示状态。首帧绘制整个窗口，之后只更新光标所在的矩形，面板其余部分保持不变。

## 何时重绘

- 首帧将 `region` 留空。即使传入与窗口等大的矩形，库也会按局部重绘处理。
- 画布会先清空重绘区域。光标显示和隐藏时都要画回面板底色，才能擦掉旧光标。回调仍沿用窗口坐标。
- 收到 `Retry` 时保留原请求。收到 `NeedsFullRedraw` 时清空区域并保留请求。本例丢弃空区域或主动取消的请求。窗口尺寸变化和刷新事件会触发全量重绘。
- 局部重绘限制的是绘制范围，呈现时仍可能复制整张画布。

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

    // caret 描述光标所在的矩形，单位为逻辑点。request.region 留空时重绘整个窗口，设为 caret 时只重绘光标区域。
    const vk_window_lib::Rect caret{80, 64, 3, 32};
    vk_window_lib::WindowFrameOptions request{.background = vk_window_lib::color_white};

    // dirty 表示需要重绘，visible 决定是否画出光标，nextBlink 记录下次切换的时间。
    bool dirty = true;
    bool visible = true;
    double nextBlink = vk_window_lib::Application::Now() + 0.5;

    app.Run([&] {
        // NextEvent 每次从当前窗口的 Input 队列中取出一个事件。
        while (const std::optional<vk_window_lib::Input::Event> event = window.GetInput().NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
            if (event->type == vk_window_lib::Input::Event::Type::Refresh || event->type == vk_window_lib::Input::Event::Type::Resized ||
                event->type == vk_window_lib::Input::Event::Type::FramebufferResized || event->type == vk_window_lib::Input::Event::Type::Restored ||
                event->type == vk_window_lib::Input::Event::Type::ContentScaleChanged)
            {
                request.region.reset();
                dirty = true;
            }
        }

        const double now = vk_window_lib::Application::Now();
        if (now >= nextBlink)
        {
            visible = !visible;
            nextBlink = now + 0.5;
            if (!dirty) request.region = caret;
            dirty = true;
        }

        if (dirty)
        {
            // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
            const vk_window_lib::FrameResult result = canvas.Render(request, [&](vk_window_lib::Frame& frame) {
                frame.DrawRoundedRect({48, 48, 280, 64}, 8, vk_window_lib::color_gray_100);
                if (visible) frame.DrawRect(caret, vk_window_lib::color_blue_700);
            });

            // 收到 NeedsFullRedraw 时清除区域限制，下一次重绘整个窗口。收到 Retry 时保留当前请求。
            if (result == vk_window_lib::FrameResult::NeedsFullRedraw) request.region.reset();
            else if (result != vk_window_lib::FrameResult::Retry) dirty = false;
        }

        double wait = nextBlink - vk_window_lib::Application::Now();

        if (dirty) wait = 1.0 / 60.0;

        if (wait > 0) app.WaitEvents(wait);
        return true;
    });
}
```

## 相关 API

[局部重绘](../API.md#局部重绘) · [用 `Render` 提交一帧](../API.md#用-render-提交一帧) · [运行事件循环](../API.md#运行事件循环) · [帧尺寸、区域清除与取消](../API.md#帧尺寸区域清除与取消)
