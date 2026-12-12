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

    // The graphics device compiles the effect once. DrawShader reuses it on each frame.
    vk_window_lib::Shader effect = window.GetDevice().LoadShader("auroras.fs");

    // start anchors elapsed time in seconds. index advances only after a successful submission.
    const double start = vk_window_lib::Application::Now();
    std::int32_t index = 0;

    app.Run([&] {
        // Input belongs to this window. NextEvent removes one queued event at a time.
        vk_window_lib::Input& input = window.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        const float seconds = static_cast<float>(vk_window_lib::Application::Now() - start);

        // Frame records commands during the callback. FrameResult tells the caller whether submission succeeded.
        const vk_window_lib::FrameResult result =
            canvas.Render([&](vk_window_lib::Frame& frame) { frame.DrawShader({0, 0, 640, 360}, effect, {.time = seconds, .frame = index}); });
        if (result == vk_window_lib::FrameResult::Submitted) ++index;
        if (result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);
        return true;
    });
}
```

## How it works

`LoadShader` recognizes `void main()`. The caller supplies elapsed seconds. The library supplies the UV coordinates and converts the output color for blending.

## Related API

[Compile and load shaders](../API.md#compile-and-load-shaders) · [Use a raylib or Shadertoy effect](../API.md#use-a-raylib-or-shadertoy-effect) · [Draw with a shader](../API.md#draw-with-a-shader)
