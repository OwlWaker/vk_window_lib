English · [中文](README.zh-CN.md) · [API](docs/en/API.md) · [Examples](docs/en/examples/README.md)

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

VK Window Lib is a C++20 library for Vulkan-based 2D drawing in native windows on macOS and Windows. **It’s designed for developers who’ve built apps with raylib and want the same immediate-mode workflow for desktop tools and editors.**

## From raylib to VK Window Lib

The drawing logic between `BeginDrawing` and `EndDrawing` goes in a `Canvas::Render` callback. Its `Frame` draws shapes, text and images into a window or a `RenderTexture`.

| Desktop app task | How VK Window Lib handles it |
| --- | --- |
| Open a preview window without uploading textures twice. | Each window has its own canvas and input. [Share a graphics device](docs/en/API.md#obtain-and-share-a-device) to reuse textures and shaders. |
| Reuse a raylib fragment shader with `time` and `resolution`. | Call [`device.LoadShader("effect.fs")`](docs/en/API.md#shader-pipelines-and-glsl) once, then `frame.DrawShader(rect, shader, {.time = seconds})` each frame. The rectangle supplies the resolution. |
| Catch a click that starts and ends between two calls to `IsMouseButtonDown`. | [`NextEvent`](docs/en/API.md#read-the-event-queue) returns press and release events in order, each with its own pointer position. `GetSnapshot` gives the state at the last event pump. |
| Draw an offscreen image without [negating the source height](https://github.com/raysan5/raylib/blob/6.2/examples/core/core_2d_camera_split_screen.c#L50-L52). | A window and a [render texture](docs/en/API.md#rendertexture-offscreen-targets) both use a top-left origin. Draw the texture directly with `DrawTexture`. |
| Redraw only a blinking caret. | Use `WaitEvents` with a timeout, then [redraw the caret region](docs/en/examples/partial-redraw.md). Repaint the whole window if you get `NeedsFullRedraw`. |

## The biggest change is text rendering

In [raylib’s font example](https://github.com/raysan5/raylib/blob/6.2/examples/text/text_codepoints_loading.c#L40-L51), you collect code points before calling `LoadFontEx`. With VK Window Lib, you don’t need to predict what users will type. When someone renames `notes.txt` to `杭州游记.txt`, pass the full UTF-8 filename to [`CacheText`](docs/en/API.md#cache-and-remove-glyphs) while the canvas is idle. It adds only the glyphs missing from the cache.

- **System fonts and shaping.** The default is the system UI font. Core Text on macOS and DirectWrite on Windows handle ligatures, contextual forms and font fallback.
- **Measurement and alignment.** [`MeasureText`](docs/en/API.md#measure-text-with-measuretext) reports a line’s advance width, ascent, descent and optional ink bounds. [`DrawText`](docs/en/API.md#draw-cached-text) aligns each line independently and lets you set the line spacing.
- **Glyph reuse.** When the text, font or pixel size changes, `IsFontCached` tells you whether the glyphs are ready. If any are missing, `DrawText` throws `FontUsageError` before recording the text. It never rasterizes glyphs during drawing.

## Run Game of Life

The [demo](examples/main.cpp) reuses a static grid texture and [caches the ten digits](examples/view.hpp#L158-L180) at the current pixel size, so the counter can go from 99 to 100 without caching more glyphs. Drag to draw or erase cells. Space toggles playback and the right arrow advances one generation.

Run the commands below from the repository root.

**macOS** requires Xcode Command Line Tools, CMake 3.25+, Vulkan headers, MoltenVK, SPIRV-Headers and Shaderc (`glslc` and `libshaderc_shared`).

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

**Windows 11 x64 with MSVC.** Install Visual Studio 2022 with the Desktop development with C++ workload and a Windows 11 SDK (10.0.22621 or newer), CMake 3.25+, and the [LunarG Vulkan SDK for Windows x64](https://vulkan.lunarg.com/sdk/home#windows). Open a new Developer PowerShell for VS 2022 so CMake can find `VULKAN_SDK`. The build copies the SDK’s `shaderc_shared.dll` next to the demo and test executables. Running the demo requires a Vulkan 1.1 driver.

```powershell
cmake --preset windows-msvc -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows-msvc
.\out\windows-msvc\Release\vk_window_lib.exe
```

To debug in VS Code, open the repository folder and install Microsoft's C/C++ extension. Select **Debug Desktop Demo (Windows / MSVC)** in Run and Debug and press **F5**. The task builds and launches the Debug demo with symbols. It uses `VULKAN_SDK` when set and also supports a local SDK in `out/VulkanSDK`.

Run the regression tests in a Windows 11 desktop session with a Vulkan driver.

```powershell
cmake --preset windows-msvc -DVK_WINDOW_LIB_BUILD_TESTS=ON
cmake --build --preset windows-msvc
ctest --test-dir out/windows-msvc -C Release --output-on-failure
```

In an x64 Developer PowerShell, substitute `windows-msvc-asan` (Visual Studio AddressSanitizer) or `windows-clangcl-ubsan` (LLVM and Ninja) for `windows-msvc` in all three commands, and use `RelWithDebInfo` in place of `Release`.

**Windows 11 x64 with MSYS2 CLANG64.** Build and run in the same CLANG64 shell so the runtime DLLs are on `PATH`. For distribution, ship the required redistributable DLLs with the executable.

```sh
pacman -S --needed mingw-w64-clang-x86_64-{clang,cmake,ninja,vulkan-headers,vulkan-loader,shaderc,spirv-headers}
cmake --preset windows -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows
./out/windows/vk_window_lib.exe
```

## Platform implementations and tests

The [public API](include/vk_window_lib) delegates to shared code in `src/` for validation, state management and image orientation. Headers in [src/platform](src/platform) declare internal window, input, image, audio and font interfaces. CMake selects the [Windows](src/platform/windows) or [macOS](src/platform/macos) implementations for the target system. Fonts keep native state in `FontSource::Impl`. Windows select their presentation backend through [WindowPresenter](src/vulkan/presentation.hpp).

Configure either platform with `-DVK_WINDOW_LIB_BUILD_TESTS=ON`. Run `ctest --test-dir out/macos --output-on-failure` on macOS or use the Windows command above. Add a label filter to run a subset.

| CTest filter | Coverage |
| --- | --- |
| `-L cpu` | Image I/O, EXIF orientation, transforms, cameras, intersections and shader compilation. No window required. |
| `-L gpu` | Offscreen pixels, filtering, curves, shaders, glyph caches, shared uploads, cancellation and simulated device loss. Requires a desktop session and Vulkan. |
| `-L desktop` | Windows appearance, input, presentation and canvas readback. |

To check synchronization locally, install the Khronos validation layer and set `VK_WINDOW_LIB_VALIDATION=1` and `VK_LAYER_VALIDATE_SYNC=1` before running CTest. On macOS, configure with `-DVK_WINDOW_LIB_USE_VULKAN_LOADER=ON` for validation.

## Install and link

For MSVC, use `out/windows-msvc` and add `--config Release`. For MSYS2, use `out/windows`. Set `CMAKE_PREFIX_PATH` to the install prefix when configuring your app.

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 1.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[GLFW license](deps/glfw/LICENSE.md) · [miniaudio license](deps/miniaudio/LICENSE)
