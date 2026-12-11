# 绘制 Shadertoy 渐变动画

[English](../../en/examples/gradient.md) · 中文 · [API](../API.md) · [示例目录](README.md)

红色与绿色通道随横纵坐标变化，蓝色通道随时间变化。着色器源码直接写在程序中。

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
    auto effect = window.GetDevice().CreateShader(R"(
    void mainImage(out vec4 color, in vec2 coord) {
        vec2 uv = coord / iResolution.xy;
        color = vec4(uv, 0.5 + 0.5 * sin(iTime), 1.0);
    }
    )");
    const double start = Application::Now();
    std::int32_t index = 0;

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }
        const float seconds = static_cast<float>(Application::Now() - start);
        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawShader({0, 0, 640, 360}, effect, {.time = seconds, .frame = index});
        });
        if (result == FrameResult::Submitted) ++index;
        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        return true;
    });
}
```

## 实现要点

`iResolution.xy` 表示应用变换之前目标矩形的物理像素尺寸。`coord` 的原点在左下角。应用通过 `time` 向 `iTime` 提供秒数。

## 相关 API

[使用 raylib 或 Shadertoy 特效](../API.md#使用-raylib-或-shadertoy-特效) · [用着色器绘制](../API.md#用着色器绘制) · [测量时间间隔](../API.md#测量时间间隔)
