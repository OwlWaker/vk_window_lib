# 用原生着色器参数控制灰度

[English](../../en/examples/grayscale.md) · 中文 · [API](../API.md) · [示例目录](README.md)

左边显示原始纹理，右边混入 75% 灰度并保留 25% 原色。将 `parameters[0][0]` 设为 0 到 1 之间的值，可比较不同混合比例。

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
    const Image image{{2, 1}, {255, 72, 0, 255, 0, 128, 255, 255}};
    auto texture = window.GetDevice().CreateTexture(image);
    auto grayscale = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        vec4 color = sampleSource(uv);
        float gray = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
        return vec4(mix(color.rgb, vec3(gray), canvas.params[0].x), color.a);
    }
    )");
    Shader::Parameters parameters{};
    parameters[0][0] = 0.75f;

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }

        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawTexture({16, 16, 192, 192}, texture);
            frame.DrawShader({224, 16, 192, 192}, grayscale, texture, parameters);
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

`sampleSource` 返回非预乘线性颜色。着色器在线性空间计算亮度并保留源 alpha。

## 相关 API

[编写原生画布着色器](../API.md#编写原生画布着色器) · [用着色器绘制](../API.md#用着色器绘制) · [创建与上传纹理](../API.md#创建与上传纹理)
