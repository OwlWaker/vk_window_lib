# Compatibility and migration

English · [中文](#中文)

### Upgrading to 3.0

Rebuild the application and include the headers for the objects it uses. Drawing and text belong to the window’s canvas, event consumption to its input interface, and texture creation to its graphics device.

| 2.x | 3.0 |
| --- | --- |
| `window.Draw*`, `window.Redraw`, `window.Present`, text cache and metrics | `auto& canvas = window.GetCanvas();`, then use `canvas` |
| `window.PollEvent`, keyboard or mouse queries | Use `window.GetInput()`. `GetState(key_or_button)` returns `down`, `pressed`, and `released` |
| `WindowOptions`, `WindowSizeLimits`, `WindowBackdropOptions` | `Window::Options`, `Window::SizeLimits`, `Window::Backdrop`. Use `within_window = true` for within-window blending and `clear_glass = true` for clear glass |
| `WindowEvent`, `WindowEventType`, `Key`, `MouseButton`, `event.modifiers.shift` | `Input::Event`, `Input::Event::Type`, `Input::Key`, `Input::MouseButton`, `event.shift`. Control, Alt, and Super are also direct fields |
| `FontOptions`, `FontConfig`, `FontInitialization` | `Canvas::Font`. Configure `Window::Options::font` with `path`, `atlas_size`, `max_pages`, `max_size_caches` and `eager` |
| `GetTextWidth`, `GetLineHeight`, `GetLineMetrics`, `GetTextInkBounds` | `Canvas::MeasureText(text, size)`. Sum `ascent + descent + line_gap` for line height. To read ink, cache the text first and pass `true` as the third argument |
| `TextAlign`, `CornerRadii`, `RenderStats`, `GetRenderStats` | `Canvas::Align`, `Canvas::CornerRadii`, `Canvas::Stats`, `Canvas::GetStats()` |
| `window.CreateTexture`, `window.LoadTexture`, `TextureOptions` | Create and load through `window.GetGraphicsDevice()`. Pass `true` as the last argument to generate mipmaps |
| `TextureLoadTask` and `LoadTextureAsync` | `Texture::LoadTask::Start(path, generate_mipmaps)`, then `Wait(device)` or `TryTake(device)` |
| `GraphicsDeviceStatus` | `GraphicsDevice::Status` |

### What a version guarantees

The installed CMake target and headers under `include/vk_window_lib` define the public surface. A patch fixes defects. A minor release can add compatible interfaces or document a behavior change with migration notes. Source-breaking changes require a new major release. A public interface marked `VK_WINDOW_LIB_DEPRECATED` stays available for at least one minor release. Rebuild consumers after upgrading the static library; minor releases do not promise a stable binary ABI.

The [version header](../include/vk_window_lib/version.hpp) exposes major, minor and patch macros, `kVersionString`, and `kVersion = major * 10000 + minor * 100 + patch`. The installed package uses same-major version matching. [Release history](../CHANGELOG.md)

## 中文

[English](#compatibility-and-migration) · 中文

### 升级到 3.0

重新编译应用，并显式包含所用对象的头文件。绘图和文字由窗口的画布负责，事件读取归输入接口，纹理创建归图形设备。

| 2.x | 3.0 |
| --- | --- |
| `window.Draw*`、`window.Redraw`、`window.Present`、文字缓存与度量 | 先取得 `auto& canvas = window.GetCanvas();`，再用 `canvas` |
| `window.PollEvent`、键鼠查询 | 使用 `window.GetInput()`。`GetState(key_or_button)` 返回 `down`、`pressed`、`released` |
| `WindowOptions`、`WindowSizeLimits`、`WindowBackdropOptions` | `Window::Options`、`Window::SizeLimits`、`Window::Backdrop`。窗口内合成使用 `within_window = true`，透明玻璃样式使用 `clear_glass = true` |
| `WindowEvent`、`WindowEventType`、`Key`、`MouseButton`、`event.modifiers.shift` | `Input::Event`、`Input::Event::Type`、`Input::Key`、`Input::MouseButton`、`event.shift`。Control、Alt 和 Super 同样是直接字段 |
| `FontOptions`、`FontConfig`、`FontInitialization` | 使用 `Canvas::Font`。在 `Window::Options::font` 中设置 `path`、`atlas_size`、`max_pages`、`max_size_caches` 和 `eager` |
| `GetTextWidth`、`GetLineHeight`、`GetLineMetrics`、`GetTextInkBounds` | 使用 `Canvas::MeasureText(text, size)`。行高为 `ascent + descent + line_gap` 之和。测量墨迹前先缓存文字，并将第三个参数设为 `true` |
| `TextAlign`、`CornerRadii`、`RenderStats`、`GetRenderStats` | `Canvas::Align`、`Canvas::CornerRadii`、`Canvas::Stats`、`Canvas::GetStats()` |
| `window.CreateTexture`、`window.LoadTexture`、`TextureOptions` | 通过 `window.GetGraphicsDevice()` 创建或加载。最后一个参数传 `true` 生成 mipmap |
| `TextureLoadTask` 和 `LoadTextureAsync` | `Texture::LoadTask::Start(path, generate_mipmaps)`，再调用 `Wait(device)` 或 `TryTake(device)` |
| `GraphicsDeviceStatus` | `GraphicsDevice::Status` |

### 版本承诺

安装包的 CMake 目标和 `include/vk_window_lib` 下的头文件定义公开接口。补丁版本修复缺陷；次版本可以新增兼容接口，或在附迁移说明的情况下改变行为。破坏源码兼容性的变更需要提升主版本。标有 `VK_WINDOW_LIB_DEPRECATED` 的公开接口至少保留一个次版本。升级静态库后请重新编译调用方，次版本之间不承诺二进制 ABI 稳定。

[版本头文件](../include/vk_window_lib/version.hpp) 提供主、次、补丁版本宏、`kVersionString`，以及 `kVersion = 主版本 * 10000 + 次版本 * 100 + 补丁版本`。安装包按主版本匹配。[版本记录](../CHANGELOG.md#中文)
