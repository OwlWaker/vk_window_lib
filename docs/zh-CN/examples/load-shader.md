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

    // 图形设备只需编译一次着色器。之后每帧调用 DrawShader 都能复用 effect。
    vk_window_lib::Shader effect = window.GetDevice().LoadShader("auroras.fs");

    // start 是计算动画经过秒数的起点。只有成功提交一帧后，帧序号 index 才会递增。
    const double start = vk_window_lib::Application::Now();
    std::int32_t index = 0;

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        const float seconds = static_cast<float>(vk_window_lib::Application::Now() - start);

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result =
            canvas.Render([&](vk_window_lib::Frame& frame) { frame.DrawShader({0, 0, 640, 360}, effect, {.time = seconds, .frame = index}); });
        if (result == vk_window_lib::FrameResult::Submitted) ++index;
        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        return true;
    });
}
```

## 实现要点

`LoadShader` 会识别 `void main()`。调用方传入经过的秒数，库提供 UV 坐标，并在混合前转换输出颜色。

## 相关 API

[编译与加载着色器](../API.md#编译与加载着色器) · [使用 raylib 或 Shadertoy 特效](../API.md#使用-raylib-或-shadertoy-特效) · [用着色器绘制](../API.md#用着色器绘制)
