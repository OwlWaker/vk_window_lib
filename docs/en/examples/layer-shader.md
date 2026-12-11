# Apply a shader to an offscreen layer

English · [中文](../../zh-CN/examples/layer-shader.md) · [API](../API.md) · [Examples](README.md)

Hold the left mouse button to turn the panel gray. Release it to restore the original colors. The offscreen layer and compiled shader remain the same.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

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

## How it works

Submit the layer before sampling it. `DrawShader` copies the parameter values for each draw, so a later change cannot alter an already recorded command.

## Related API

[Draw with a shader](../API.md#draw-with-a-shader) · [`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets) · [Write a native canvas shader](../API.md#write-a-native-canvas-shader)
