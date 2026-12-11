# Control grayscale with native shader parameters

English · [中文](../../zh-CN/examples/grayscale.md) · [API](../API.md) · [Examples](README.md)

The left rectangle displays the source texture. The right one mixes 75% grayscale with 25% of the original color. Change `parameters[0][0]` to a value between 0 and 1 to compare the results.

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

## How it works

`sampleSource` returns straight linear color. The shader computes luminance in that space and preserves the source alpha.

## Related API

[Write a native canvas shader](../API.md#write-a-native-canvas-shader) · [Draw with a shader](../API.md#draw-with-a-shader) · [Create and upload textures](../API.md#create-and-upload-textures)
