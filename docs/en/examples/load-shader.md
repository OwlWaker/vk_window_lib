# Load a raylib fragment shader

English · [中文](../../zh-CN/examples/load-shader.md) · [API](../API.md) · [Examples](README.md)

Save the GLSL below as `auroras.fs` in the program’s working directory. The example loads it once and draws animated green bands.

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
    auto effect = window.GetDevice().LoadShader("auroras.fs");
    const double start = Application::Now();
    std::int32_t index = 0;

    app.Run([&] {
        auto& input = window.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return false;
        }
        const float seconds = static_cast<float>(Application::Now() - start);
        const auto result = canvas.Render([&](Frame& frame) {
            frame.DrawShader({0, 0, 640, 360}, effect, {.time = seconds, .frame = index});
        });
        if (result == FrameResult::Submitted) ++index;
        if (result != FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        return true;
    });
}
```

## How it works

`LoadShader` recognizes `void main()`. The caller supplies elapsed seconds. The library supplies the UV coordinates and converts the output color for blending.

## Related API

[Compile and load shaders](../API.md#compile-and-load-shaders) · [Use a raylib or Shadertoy effect](../API.md#use-a-raylib-or-shadertoy-effect) · [Draw with a shader](../API.md#draw-with-a-shader)
