# Apply a shader to an offscreen layer

English · [中文](../../zh-CN/examples/layer-shader.md) · [API](../API.md) · [Examples](README.md)

Hold the left mouse button to turn the panel gray. Release it to restore the original colors. The offscreen layer and compiled shader remain the same.

## C++20 program

Link the executable to [`vk_window_lib::vk_window_lib`](../../../README.md#install-and-link).

```cpp
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application pumps events for all windows. Each Window owns its input queue and canvas.
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Canvas schedules drawing for this window or an offscreen texture.
    vk_window_lib::Canvas& canvas = window.GetCanvas();

    // The GraphicsDevice creates a 256 × 256 pixel offscreen target. Convert its side length to logical points for drawing.
    vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
    const float side = 256.0f / window.GetDisplayScale();

    // Frame records commands into layer. Check the submission result before reading or sampling the layer.
    const vk_window_lib::FrameResult painted = canvas.Render(layer, [&](vk_window_lib::Frame& frame) {
        frame.DrawRect({0, 0, side, side}, vk_window_lib::color_blue_700);
        frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_amber_400);
    });
    if (painted != vk_window_lib::FrameResult::Submitted) return 1;

    // The shader samples the source at uv and mixes the original color with its grayscale value.
    vk_window_lib::Shader grayscale = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        vec4 color = sampleSource(uv);
        float gray = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
        return vec4(mix(color.rgb, vec3(gray), canvas.params[0].x), color.a);
    }
    )");

    // parameters[0][0] maps to canvas.params[0].x in GLSL. Zero keeps the original color and one gives full grayscale.
    vk_window_lib::Shader::Parameters parameters{};

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        // The snapshot tells us whether the button is still held after processing this batch of events.
        const bool pressed = input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left).down;
        if (pressed) parameters[0][0] = 1.0f;

        else parameters[0][0] = 0.0f;

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
        const vk_window_lib::FrameResult result =
            canvas.Render([&](vk_window_lib::Frame& frame) { frame.DrawShader({32, 32, 256, 256}, grayscale, layer, parameters); });

        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
        return true;
    });
}
```

## How it works

Submit the layer before sampling it. `DrawShader` copies the parameter values for each draw, so a later change cannot alter an already recorded command.

## Related API

[Draw with a shader](../API.md#draw-with-a-shader) · [`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets) · [Write a native canvas shader](../API.md#write-a-native-canvas-shader)
