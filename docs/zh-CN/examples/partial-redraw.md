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
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

using namespace vk_window_lib;

int main()
{
    Application app;
    Window window;
    auto& canvas = window.GetCanvas();
    const Rect caret{80, 64, 3, 32};
    WindowFrameOptions request{.background = color_white};
    bool dirty = true;
    bool visible = true;
    double nextBlink = Application::Now() + 0.5;

    app.Run([&] {
        using Type = Input::Event::Type;
        while (const auto event = window.GetInput().NextEvent())
        {
            if (event->type == Type::CloseRequested) return false;
            if (event->type == Type::Refresh || event->type == Type::Resized ||
                event->type == Type::FramebufferResized || event->type == Type::Restored ||
                event->type == Type::ContentScaleChanged)
            {
                request.region.reset();
                dirty = true;
            }
        }

        const double now = Application::Now();
        if (now >= nextBlink)
        {
            visible = !visible;
            nextBlink = now + 0.5;
            if (!dirty) request.region = caret;
            dirty = true;
        }

        if (dirty)
        {
            const auto result = canvas.Render(request, [&](Frame& frame) {
                frame.DrawRoundedRect({48, 48, 280, 64}, 8, color_gray_100);
                if (visible) frame.DrawRect(caret, color_blue_700);
            });
            if (result == FrameResult::NeedsFullRedraw) request.region.reset();
            else if (result != FrameResult::Retry) dirty = false;
        }

        const double wait = dirty ? 1.0 / 60.0 : nextBlink - Application::Now();
        if (wait > 0) app.WaitEvents(wait);
        return true;
    });
}
```

## 相关 API

[局部重绘](../API.md#局部重绘) · [用 `Render` 提交一帧](../API.md#用-render-提交一帧) · [运行事件循环](../API.md#运行事件循环) · [帧尺寸、区域清除与取消](../API.md#帧尺寸区域清除与取消)
