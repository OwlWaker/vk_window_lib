# Animate a Shadertoy gradient

English · [中文](../../zh-CN/examples/gradient.md) · [API](../API.md) · [Examples](README.md)

The horizontal and vertical color channels follow the pixel coordinates. The blue channel changes with elapsed time. The shader source is embedded in the program.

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
    auto effect = window.GetDevice().CreateShader(R"(
    void mainImage(out vec4 color, in vec2 coord) {
        vec2 uv = coord / iResolution.xy;
        color = vec4(uv, 0.5 + 0.5 * sin(iTime), 1.0);
    }
    )");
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

`iResolution.xy` is the destination size in physical pixels before transforms. `coord` starts at the bottom left. The application supplies `iTime` in seconds.

## Related API

[Use a raylib or Shadertoy effect](../API.md#use-a-raylib-or-shadertoy-effect) · [Draw with a shader](../API.md#draw-with-a-shader) · [Measure elapsed time](../API.md#measure-elapsed-time)
