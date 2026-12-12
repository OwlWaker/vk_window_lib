# 用原生着色器参数控制灰度

[English](../../en/examples/grayscale.md) · 中文 · [API](../API.md) · [示例目录](README.md)

左边显示原始纹理，右边混入 75% 灰度并保留 25% 原色。将 `parameters[0][0]` 设为 0 到 1 之间的值，可比较不同混合比例。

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

    // Image 在 CPU 内存中保存 RGBA 像素。CreateTexture 将它们上传到图形设备，生成可重复绘制的 Texture。
    const vk_window_lib::Image image{{2, 1}, {255, 72, 0, 255, 0, 128, 255, 255}};
    vk_window_lib::Texture texture = window.GetDevice().CreateTexture(image);

    // 着色器按 uv 坐标读取源纹理的颜色，再按指定比例混合原色和灰度值。
    vk_window_lib::Shader grayscale = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        vec4 color = sampleSource(uv);
        float gray = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
        return vec4(mix(color.rgb, vec3(gray), canvas.params[0].x), color.a);
    }
    )");

    // parameters[0][0] 对应 GLSL 中的 canvas.params[0].x。取 0 保留原色，取 1 完全变为灰度。
    vk_window_lib::Shader::Parameters parameters{};
    parameters[0][0] = 0.75f;

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            frame.DrawTexture({16, 16, 192, 192}, texture);
            frame.DrawShader({224, 16, 192, 192}, grayscale, texture, parameters);
        });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

`sampleSource` 返回非预乘线性颜色。着色器在线性空间计算亮度并保留源 alpha。

## 相关 API

[编写原生画布着色器](../API.md#编写原生画布着色器) · [用着色器绘制](../API.md#用着色器绘制) · [创建与上传纹理](../API.md#创建与上传纹理)
