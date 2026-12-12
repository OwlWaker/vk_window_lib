English · [中文](README.zh-CN.md)

<h1 align="center" id="vk-window-lib">VK Window Lib</h1>

<p align="center">
  <a href="https://github.com/OwlWaker/vk_window_lib/tags"><img alt="Latest Git tag"
    src="https://img.shields.io/github/v/tag/OwlWaker/vk_window_lib?sort=semver&amp;style=plastic&amp;label=Tag&amp;color=1976A2"></a>
  <a href="LICENSE"><img alt="zlib license"
    src="https://img.shields.io/badge/License-zlib-25833F?style=plastic&amp;logo=opensourceinitiative&amp;logoColor=white"></a>
  <img alt="C++20" src="https://img.shields.io/badge/Language-C%2B%2B20-00599C?style=plastic&amp;logo=cplusplus&amp;logoColor=white">
  <img alt="Vulkan" src="https://img.shields.io/badge/Graphics-Vulkan-AC162C?style=plastic&amp;logo=vulkan&amp;logoColor=white">
  <img alt="macOS and Windows" src="https://img.shields.io/badge/Platform-macOS_%7C_Windows-0078D4?style=plastic">
  <a href="#run-game-of-life"><img alt="CMake 3.25 or later"
    src="https://img.shields.io/badge/CMake-3.25%2B-18768F?style=plastic&amp;logo=cmake&amp;logoColor=white"></a>
</p>

<p align="center">
  <a href="docs/en/API.md"><img alt="API reference"
    src="https://img.shields.io/badge/Docs-API_Reference-629807?style=plastic&amp;logo=readthedocs&amp;logoColor=white"></a>
  <a href="docs/en/examples/game-of-life.md"><img alt="Game of Life example"
    src="https://img.shields.io/badge/Example-Game_of_Life-7951A1?style=plastic&amp;logo=github&amp;logoColor=white"></a>
  <a href="https://github.com/OwlWaker/vk_window_lib/issues"><img alt="Open issues"
    src="https://img.shields.io/github/issues/OwlWaker/vk_window_lib?style=plastic&amp;logo=github&amp;logoColor=white&amp;label=Issues&amp;color=5865A6"></a>
</p>

<p align="center">
  <a href="https://github.com/OwlWaker/vk_window_lib/stargazers"><img alt="GitHub stars"
    src="https://img.shields.io/github/stars/OwlWaker/vk_window_lib?style=for-the-badge&amp;color=007ec6"></a>
  <a href="https://github.com/OwlWaker/vk_window_lib/commits/main/"><img alt="Commits on main"
    src="https://img.shields.io/github/commit-activity/t/OwlWaker/vk_window_lib?style=for-the-badge&amp;label=Commits&amp;color=44AA00"></a>
</p>

**VK Window Lib** is a C++20 library for native windows and immediate-mode 2D drawing with Vulkan on macOS and Windows.

[Design principles and benefits](#design-principles-and-benefits) · [Your first window](#your-first-window) · [Build requirements](#build-requirements) · [Install and link](#install-and-link) · [Run Game of Life](#run-game-of-life) · [API task index](docs/en/API.md#task-index) · [All examples](docs/en/examples/README.md)

## Design principles and benefits

**Your app decides when to update and what to draw. The library manages Vulkan rendering resources, submits commands and presents the result.**

### Comparison with other graphics libraries

| Project | Focus | Where VK Window Lib helps desktop apps |
| --- | --- | --- |
| [Vulkan2DRenderer](https://github.com/Noxagonal/Vulkan2DRenderer) | Also supports Vulkan 2D drawing and multiple windows, with instancing and mesh deformation. | An editor can combine a [custom native title bar](docs/en/API.md#custom-title-bar), system text layout and [partial redraws](docs/en/examples/partial-redraw.md). A blinking caret needs only its own region redrawn. |
| [vk-bootstrap](https://github.com/charles-lunarg/vk-bootstrap) | Simplifies Vulkan instance, device and swapchain creation. | The library also handles frame synchronization, command submission and presentation. Draw shapes, text and textures through `Frame` without building a 2D renderer. |
| [GLFW](https://www.glfw.org/docs/latest/vulkan_guide.html) | Handles windows and input and creates Vulkan window surfaces. | VK Window Lib builds on GLFW with a canvas per window. Reuse drawing code for windows and [offscreen textures](docs/en/examples/render-texture.md). |
| [raylib](https://github.com/raysan5/raylib/blob/master/examples/core/core_basic_window.c) | Organizes each frame around `BeginDrawing` and `EndDrawing`. | Keep immediate-mode drawing and submit frames independently per window. An editor and a [preview](docs/en/examples/shared-device.md) on the same device can share one image upload. |

### Windows and input

- **One event loop serves multiple windows.** Create `Application` and `Window` independently on the main thread. Each window has its own input queue and canvas. Windows on the same graphics device can [share textures and shaders](docs/en/examples/shared-device.md).
- **Combine native window features.** A [transparent overlay](docs/en/API.md#transparent-overlay) can pass clicks through. A tool panel can stay on top without taking focus or use a [custom title bar](docs/en/API.md#custom-title-bar) with native buttons.
- **Use events for history and snapshots for current state.** Handle a press and release in order even when both occur between redraws. During a drag, read the [input snapshot](docs/en/API.md#read-the-input-snapshot) as often as needed.

### Updates and drawing

- **Sleep between updates.** Use `app.Run` or [keep your own loop](docs/en/API.md#run-the-event-loop). A static view can wait for input. An animation can wait until its next tick. A worker can wake the loop when data is ready.
- **Redraw only what changed.** [Repaint a blinking caret](docs/en/examples/partial-redraw.md) or [cache a static grid](docs/en/examples/cached-layer.md). A partial redraw preserves pixels outside the region, though presentation may still copy the entire canvas.
- **Retry drawing without repeating an action.** Update state outside `Render` and record drawing commands inside its callback. Check [`FrameResult`](docs/en/API.md#handle-frame-results) to decide whether to retry or redraw the whole window.

### Text, images and audio

- **Native text layout with explicit caching.** Core Text and DirectWrite handle shaping and font fallback. Prepare glyphs with [`CacheText`](docs/en/API.md#cache-and-remove-glyphs). If a glyph is missing from the cache, `DrawText` raises an error before recording that text.
- **Decode large images in the background.** [`Image::LoadAsync`](docs/en/API.md#decode-images-in-the-background) keeps the main thread free to handle input. Upload the texture when decoding finishes and update just the pixels that change later.
- **Reuse preview code for export.** Draw to a window or an offscreen texture, then [apply a shader](docs/en/examples/layer-shader.md) or [export a PNG](docs/en/examples/readback.md). You can also adapt [raylib fragment shaders and single-pass Shadertoy effects](docs/en/API.md#use-a-raylib-or-shadertoy-effect).
- **Mix music and effects.** One [audio device](docs/en/API.md#load-and-mix-sounds) can stream background music while playing predecoded sound effects.

### Performance and recovery

- **Batch without reordering.** The library merges consecutive ranges with matching drawing state, reducing draw calls while preserving the order of translucent layers.
- **Measure drawing and uploads separately.** Inspect [draw calls and presentation pixels](docs/en/API.md#read-draw-and-presentation-counters) per window and [upload bytes, batches and wait time](docs/en/API.md#read-upload-counters) per device.
- **Limit recovery to affected resources.** If Windows loses the composition device but Vulkan remains available, you can rebuild just the affected window. [Vulkan device loss](docs/en/API.md#recover-from-device-loss) requires rebuilding the affected windows and GPU resources.

## Your first window

A blue dot follows the pointer. The example handles input, drawing, waiting and closing. Save it as `main.cpp` and follow [Install and link](#install-and-link).

```cpp
#include <functional>
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application runs the event loop for all windows. Each Window owns its own Input and Canvas.
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Run pumps events before each call. Return true to continue or false to exit.
    app.Run([&] {
        // Input exposes both an ordered event queue and a snapshot of the latest state.
        vk_window_lib::Input& input = window.GetInput();

        // Each Event describes one input or window change. NextEvent returns an empty optional when the queue is empty.
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // The snapshot gives the pointer position as a Point. Both input and drawing use logical points from the top left.
        const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition();

        // draw captures pointer by reference and returns void. The Frame supplied by Render is valid only during this call.
        // DrawCircle records a blue circle centered at pointer with a radius of 10 logical points.
        const std::function<void(vk_window_lib::Frame&)> draw = [&pointer](vk_window_lib::Frame& frame) {
            frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
        };

        // GetCanvas returns the window’s canvas. Render calls draw to record a full redraw, then tries to submit it.
        // FrameResult reports the outcome. A minimized window can return Retry without calling draw.
        const vk_window_lib::FrameResult result = window.GetCanvas().Render(draw);

        // Submitted means submission succeeded. The frame may appear later. Wait for the next event.
        if (result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

        // Otherwise, wait up to 1/60 s (about 16.67 ms) before retrying. An event can wake the app sooner.
        else app.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

## Build requirements

Use **CMake 3.25 or later**. Choose one environment below and use the same toolchain for the library and your application.

- **macOS** — Install Xcode Command Line Tools, Vulkan headers, MoltenVK, SPIRV-Headers and Shaderc (`glslc` and `libshaderc_shared`).
- **Windows 11 x64 · MSVC** — Install Visual Studio 2022 with Desktop development with C++, Windows 11 SDK 10.0.22621 or later and the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home#windows). Open a new Developer PowerShell for VS 2022 so CMake can read `VULKAN_SDK`.
- **Windows 11 x64 · MSYS2 CLANG64** — Run the following command in a CLANG64 shell. Use the same shell to build and run the program.

```sh
pacman -S --needed mingw-w64-clang-x86_64-{clang,cmake,ninja,vulkan-headers,vulkan-loader,shaderc,spirv-headers}
```

Windows requires a graphics driver with Vulkan 1.1 support. Include the required redistributable DLLs when distributing your app.

## Install and link

### 1. Install the library

After setting up the [build requirements](#build-requirements), run one block from the **repository root**. It builds only the library and its dependencies, then installs the headers, static libraries and CMake package under `$HOME/vk-window-install`.

**macOS**

```sh
cmake --preset macos
cmake --build --preset macos --target vk_window_lib
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

**Windows · MSVC**

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc --target vk_window_lib
cmake --install out/windows-msvc --config Release --prefix "$HOME/vk-window-install"
```

**Windows · MSYS2 CLANG64**

```sh
cmake --preset windows
cmake --build --preset windows --target vk_window_lib
cmake --install out/windows --prefix "$HOME/vk-window-install"
```

### 2. Create the application

Both platforms use the same C++20 API and CMake target. Create a directory outside the repository. Save [Your first window](#your-first-window) as `main.cpp` and put this `CMakeLists.txt` beside it.

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)

find_package(vk_window_lib 1.2 CONFIG REQUIRED)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

### 3. Build and run

Run the matching block from the **application directory**. If you changed the install location, set `CMAKE_PREFIX_PATH` to the same value you used for `--prefix`.

**macOS**

```sh
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$HOME/vk-window-install"
cmake --build build --config Release
./build/my_app
```

**Windows · MSVC**

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="$HOME/vk-window-install"
cmake --build build --config Release
.\build\Release\my_app.exe
```

**Windows · MSYS2 CLANG64**

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$HOME/vk-window-install"
cmake --build build --config Release
./build/my_app.exe
```

On Windows, make sure `shaderc_shared.dll` is next to your executable or on `PATH` when you launch the app.

## Run Game of Life

After setting up the [build requirements](#build-requirements), build and launch [Game of Life](docs/en/examples/game-of-life.md) from the **repository root**. You can skip installation and the separate `main.cpp`.

**macOS**

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos --target vk_window_lib_example
./out/macos/vk_window_lib
```

**Windows · MSVC**

```powershell
cmake --preset windows-msvc -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows-msvc --target vk_window_lib_example
.\out\windows-msvc\Release\vk_window_lib.exe
```

**Windows · MSYS2 CLANG64**

```sh
cmake --preset windows -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows --target vk_window_lib_example
./out/windows/vk_window_lib.exe
```

Drag to draw or erase cells. Press Space to play or pause and Right Arrow to advance one generation. The [event loop](examples/main.cpp) waits for input while paused and for the next tick during playback. The [renderer](examples/view.hpp) reuses a grid texture and caches all ten digits so the counter can advance from 99 to 100 without loading new glyphs.

**Debug on Windows with VS Code.** Open the repository folder and install Microsoft's C/C++ extension. Select **Debug Desktop Demo (Windows / MSVC)** in Run and Debug and press **F5**. The task builds and launches the Debug demo with symbols. It uses `VULKAN_SDK` when set and also supports a local SDK in `out/VulkanSDK`.

## License and project links

[zlib license](LICENSE) · [GLFW license](deps/glfw/LICENSE.md) · [miniaudio license](deps/miniaudio/LICENSE)
