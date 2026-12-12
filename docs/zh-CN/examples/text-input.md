# 缓存并绘制输入文字

[English](../../en/examples/text-input.md) · 中文 · [API](../API.md) · [示例目录](README.md)

在窗口中输入文字。每轮事件分发后，程序将已提交的 UTF-8 文字追加一次，再把绘制范围裁到白色文本框内。此例只演示追加文字，未处理删除键等编辑操作。

## C++20 程序

将可执行目标链接到 [`vk_window_lib::vk_window_lib`](../../../README.zh-CN.md#安装与链接)。

```cpp
#include <optional>
#include <string>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application 统一处理系统事件。每个 Window 都有独立的输入队列和画布。
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Canvas 负责把绘制命令提交到窗口或离屏纹理。
    vk_window_lib::Canvas& canvas = window.GetCanvas();

    // value 保存用户已确认输入的 UTF-8 文本。TextFont 指定字体和字号，缓存与绘制要使用同一份设置。
    std::string value;
    const vk_window_lib::TextFont font{.size = 24};

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        // 每轮只追加一次输入快照中的新文本，随后在画布空闲时补齐缺失字形。
        value.append(input.GetSnapshot().GetTextInput());
        if (!canvas.IsFontCached(value, font)) canvas.CacheText(value, font);

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            frame.DrawRect({12, 12, 480, 64}, vk_window_lib::color_white);

            // 从 PushScissor 到 PopScissor，文字只显示在输入框的裁剪区域内。
            frame.PushScissor({20, 16, 464, 56});
            frame.DrawText({20, 20}, 464, value, vk_window_lib::color_black, font);
            frame.PopScissor();
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

在画布空闲时检查完整字符串，缩放变化后也要检查。若在 `Render` 内追加文字，重试绘制时可能重复插入。

## 相关 API

[读取已提交文字](../API.md#读取已提交文字) · [缓存与移除字形](../API.md#缓存与移除字形) · [绘制已缓存的文字](../API.md#绘制已缓存的文字)
