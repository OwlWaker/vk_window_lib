# 对离屏图层应用着色器

[English](../../en/examples/layer-shader.md) · 中文 · [API](../API.md) · [示例目录](README.md)

按住鼠标左键时面板变为灰度，松开后恢复原色。整个过程复用同一张离屏图层和已编译的着色器。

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

    // GraphicsDevice 创建一张 256 × 256 像素的离屏纹理。绘制前用显示缩放比例把边长换算成逻辑点。
    vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();

    // 这次 Frame 的绘制目标是 layer。先通过 painted 确认提交成功，再读取或绘制这张纹理。
    const vk_window_lib::FrameResult painted = canvas.Render(layer, [&](vk_window_lib::Frame& frame) {
        frame.DrawRect({0, 0, side, side}, vk_window_lib::color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_amber_400);
    });
    if (painted != vk_window_lib::FrameResult::Submitted) return 1;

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

    app.Run([&] {
        // Input 由这个窗口持有。NextEvent 每次从队列中取出一个事件。
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        // 通过快照判断本轮事件处理完毕后，鼠标左键是否仍按着。
        const bool pressed = input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left).down;
        if (pressed) parameters[0][0] = 1.0f;

        else parameters[0][0] = 0.0f;

        // Frame 只在回调中有效，用来记录绘制命令。FrameResult 告诉调用方这一帧是否提交成功。
        const vk_window_lib::FrameResult result =
            canvas.Render([&](vk_window_lib::Frame& frame) { frame.DrawShader({32, 32, 256, 256}, grayscale, layer, parameters); });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## 实现要点

先提交图层再采样。`DrawShader` 会在每次绘制时复制参数值，后续修改不会改变已经录制的命令。

## 相关 API

[用着色器绘制](../API.md#用着色器绘制) · [`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标) · [编写原生画布着色器](../API.md#编写原生画布着色器)
