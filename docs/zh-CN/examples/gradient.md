# 绘制 Shadertoy 渐变动画

[English](../../en/examples/gradient.md) · 中文 · [API](../API.md) · [示例目录](README.md)

红色与绿色通道随横纵坐标变化，蓝色通道随时间变化。着色器源码直接写在程序中。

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
    vk_window_lib::Shader effect = window.GetDevice().CreateShader(R"(
    void mainImage(out vec4 color, in vec2 coord) {
        vec2 uv = coord / iResolution.xy;
        color = vec4(uv, 0.5 + 0.5 * sin(iTime), 1.0);
    }
    )");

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

`iResolution.xy` 表示应用变换之前目标矩形的物理像素尺寸。`coord` 的原点在左下角。应用通过 `time` 向 `iTime` 提供秒数。

## 相关 API

[使用 raylib 或 Shadertoy 特效](../API.md#使用-raylib-或-shadertoy-特效) · [用着色器绘制](../API.md#用着色器绘制) · [测量时间间隔](../API.md#测量时间间隔)
