# 加载 raylib 片元着色器

[English](../../en/examples/load-shader.md) · 中文 · [API](../API.md) · [示例目录](README.md)

将下方 GLSL 保存到程序工作目录中的 `auroras.fs`。程序只加载一次文件，然后绘制随时间变化的绿色条纹。

## `auroras.fs`

```glsl
#version 330
uniform float time;
in vec2 fragTexCoord;
out vec4 finalColor;

void main()
{
    float glow = 0.5 + 0.5 * sin(time + fragTexCoord.x * 8.0);
    finalColor = vec4(0.1, glow, fragTexCoord.y, 1.0);
}
```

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
    auto effect = window.GetDevice().LoadShader("auroras.fs");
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

`LoadShader` 会识别 `void main()`。调用方传入经过的秒数，库提供 UV 坐标，并在混合前转换输出颜色。

## 相关 API

[编译与加载着色器](../API.md#编译与加载着色器) · [使用 raylib 或 Shadertoy 特效](../API.md#使用-raylib-或-shadertoy-特效) · [用着色器绘制](../API.md#用着色器绘制)
