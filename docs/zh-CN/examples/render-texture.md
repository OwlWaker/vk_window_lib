# 绘制离屏纹理

[English](../../en/examples/render-texture.md) · 中文 · [API](../API.md) · [示例目录](README.md)

先把圆形画入一张 256 × 256 的纹理，再在同一个窗口帧里以两种尺寸显示已提交的纹理。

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
    auto layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();
    const auto painted = canvas.Render(layer, [&](Frame& frame) {
        frame.DrawRect({0, 0, side, side}, color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, color_amber_400);
    });
    if (painted != FrameResult::Submitted) return 1;

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawTexture({16, 16, 128, 128}, layer);
            frame.DrawTexture({160, 16, 256, 256}, layer);
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

目标尺寸使用物理像素。除以窗口缩放比后得到离屏绘制所需的逻辑边长。两个目标都以左上角为原点。

## 相关 API

[`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标) · [用 `Render` 提交一帧](../API.md#用-render-提交一帧) · [纹理采样](../API.md#纹理采样)
