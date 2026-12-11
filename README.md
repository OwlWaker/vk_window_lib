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
  <a href="docs/API.md"><img alt="API reference"
    src="https://img.shields.io/badge/Docs-API_Reference-629807?style=plastic&amp;logo=readthedocs&amp;logoColor=white"></a>
  <a href="examples/"><img alt="Game of Life example"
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

### From raylib to VK Window Lib

The drawing logic between `BeginDrawing` and `EndDrawing` goes in a `Canvas::Render` callback. Its `Frame` draws shapes, text and images into a window or a `RenderTexture`.

| Desktop app task | How VK Window Lib handles it |
| --- | --- |
| Open a preview window without uploading textures twice. | Each window has its own canvas and input. [Share a graphics device](docs/API.md#obtain-and-share-a-device) to reuse textures and shaders. |
| Catch a click that starts and ends between two calls to `IsMouseButtonDown`. | [`NextEvent`](docs/API.md#read-the-event-queue) returns press and release events in order, each with its own pointer position. `GetSnapshot` gives the state at the last event pump. |
| Draw an offscreen image without [negating the source height](https://github.com/raysan5/raylib/blob/6.2/examples/core/core_2d_camera_split_screen.c#L50-L52). | A window and a [render texture](docs/API.md#rendertexture-offscreen-targets) both use a top-left origin. Draw the texture directly with `DrawTexture`. |
| Redraw only a blinking caret. | Use `WaitEvents` with a timeout, then [redraw the caret region](docs/API.md#submit-a-frame-with-render). Repaint the whole window if you get `NeedsFullRedraw`. |

### The biggest change is text rendering

In [raylib’s font example](https://github.com/raysan5/raylib/blob/6.2/examples/text/text_codepoints_loading.c#L40-L51), you collect code points before calling `LoadFontEx`. With VK Window Lib, you don’t need to predict what users will type. When someone renames `notes.txt` to `杭州游记.txt`, pass the full UTF-8 filename to [`CacheText`](docs/API.md#choose-a-font-and-prepare-glyphs) while the canvas is idle. It adds only the glyphs missing from the cache.

- **System fonts and shaping.** The default is the system UI font. Core Text on macOS and DirectWrite on Windows handle ligatures, contextual forms and font fallback.
- **Measurement and alignment.** [`MeasureText`](docs/API.md#measure-text-with-measuretext) reports a line’s advance width, ascent, descent and optional ink bounds. [`DrawText`](docs/API.md#draw-cached-text) aligns each line independently and lets you set the line spacing.
- **Glyph reuse.** When the text, font or pixel size changes, `IsFontCached` tells you whether the glyphs are ready. If any are missing, `DrawText` throws `FontUsageError` before recording the text. It never rasterizes glyphs during drawing.

### Run Game of Life

The [demo](examples/main.cpp) reuses a static grid texture and [caches the ten digits](examples/view.hpp#L158-L180) at the current pixel size, so the counter can go from 99 to 100 without caching more glyphs. Drag to draw or erase cells. Space toggles playback and the right arrow advances one generation.

Run the commands below from the repository root.

**macOS** requires Xcode Command Line Tools, CMake 3.25+, Vulkan headers, MoltenVK, SPIRV-Headers and Shaderc (`glslc` and `libshaderc_shared`).

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

**Windows 11 x64** requires a Vulkan 1.1 driver. Build and run in the same MSYS2 CLANG64 shell so the runtime DLLs are on `PATH`. For distribution, ship the required redistributable DLLs with the executable.

```sh
pacman -S --needed mingw-w64-clang-x86_64-{clang,cmake,ninja,vulkan-headers,vulkan-loader,shaderc,spirv-headers}
cmake --preset windows -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows
./out/windows/vk_window_lib.exe
```

### Install and link

On Windows, replace `out/macos` with `out/windows`. Set `CMAKE_PREFIX_PATH` to the install prefix when configuring your app.

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 1.0 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[GLFW license](deps/glfw/LICENSE.md) · [miniaudio license](deps/miniaudio/LICENSE)
