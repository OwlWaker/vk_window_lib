# Control grayscale with native shader parameters

English · [中文](../../zh-CN/examples/grayscale.md) · [API](../API.md) · [Examples](README.md)

The left rectangle displays the source texture. The right one mixes 75% grayscale with 25% of the original color. Change `parameters[0][0]` to a value between 0 and 1 to compare the results.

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

    // Image holds RGBA pixels in CPU memory. CreateTexture uploads them to the graphics device once.
    const vk_window_lib::Image image{{2, 1}, {255, 72, 0, 255, 0, 128, 255, 255}};
    vk_window_lib::Texture texture = window.GetDevice().CreateTexture(image);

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
    parameters[0][0] = 0.75f;

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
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

## How it works

`sampleSource` returns straight linear color. The shader computes luminance in that space and preserves the source alpha.

## Related API

[Write a native canvas shader](../API.md#write-a-native-canvas-shader) · [Draw with a shader](../API.md#draw-with-a-shader) · [Create and upload textures](../API.md#create-and-upload-textures)
