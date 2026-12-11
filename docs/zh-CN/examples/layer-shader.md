# 对离屏图层应用着色器

[English](../../en/examples/layer-shader.md) · 中文 · [API](../API.md) · [示例目录](README.md)

按住鼠标左键时面板变为灰度，松开后恢复原色。整个过程复用同一张离屏图层和已编译的着色器。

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
    auto grayscale = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        vec4 color = sampleSource(uv);
        float gray = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
        return vec4(mix(color.rgb, vec3(gray), canvas.params[0].x), color.a);
    }
    )");
    Shader::Parameters parameters{};

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }
        const bool pressed = input.GetSnapshot().GetState(Input::MouseButton::Left).down;
        parameters[0][0] = pressed ? 1.0f : 0.0f;
        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawShader({32, 32, 256, 256}, grayscale, layer, parameters);
        });

        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

先提交图层再采样。`DrawShader` 会在每次绘制时复制参数值，后续修改不会改变已经录制的命令。

## 相关 API

[用着色器绘制](../API.md#用着色器绘制) · [`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标) · [编写原生画布着色器](../API.md#编写原生画布着色器)
