# 缓存并绘制输入文字

[English](../../en/examples/text-input.md) · 中文 · [API](../API.md) · [示例目录](README.md)

在窗口中输入文字。每轮事件分发后，程序将已提交的 UTF-8 文字追加一次，再把绘制范围裁到白色文本框内。此例只演示追加文字，未处理删除键等编辑操作。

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
    std::string value;
    const TextFont font{.size = 24};

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }
        value.append(input.GetSnapshot().GetTextInput());
        if (!canvas.IsFontCached(value, font)) canvas.CacheText(value, font);
        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawRect({12, 12, 480, 64}, color_white);
            frame.PushScissor({20, 16, 464, 56});
            frame.DrawText({20, 20}, 464, value, color_black, font);
            frame.PopScissor();
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

在画布空闲时检查完整字符串，缩放变化后也要检查。若在 `Render` 内追加文字，重试绘制时可能重复插入。

## 相关 API

[读取已提交文字](../API.md#读取已提交文字) · [缓存与移除字形](../API.md#缓存与移除字形) · [绘制已缓存的文字](../API.md#绘制已缓存的文字)
