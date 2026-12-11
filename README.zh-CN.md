[English](README.md) · 中文 · [API](docs/zh-CN/API.md) · [示例目录](docs/zh-CN/examples/README.md)

<h1 align="center" id="vk-window-lib">VK Window Lib</h1>

<p align="center">
  <a href="https://github.com/OwlWaker/vk_window_lib/tags"><img alt="最新 Git 标签"
    src="https://img.shields.io/github/v/tag/OwlWaker/vk_window_lib?sort=semver&amp;style=plastic&amp;label=Tag&amp;color=1976A2"></a>
  <a href="LICENSE"><img alt="zlib 许可证"
    src="https://img.shields.io/badge/License-zlib-25833F?style=plastic&amp;logo=opensourceinitiative&amp;logoColor=white"></a>
  <img alt="C++20" src="https://img.shields.io/badge/Language-C%2B%2B20-00599C?style=plastic&amp;logo=cplusplus&amp;logoColor=white">
  <img alt="Vulkan" src="https://img.shields.io/badge/Graphics-Vulkan-AC162C?style=plastic&amp;logo=vulkan&amp;logoColor=white">
  <img alt="macOS 和 Windows" src="https://img.shields.io/badge/Platform-macOS_%7C_Windows-0078D4?style=plastic">
  <a href="#运行生命游戏"><img alt="CMake 3.25 或更高版本"
    src="https://img.shields.io/badge/CMake-3.25%2B-18768F?style=plastic&amp;logo=cmake&amp;logoColor=white"></a>
</p>

<p align="center">
  <a href="docs/zh-CN/API.md"><img alt="API 文档"
    src="https://img.shields.io/badge/Docs-API_Reference-629807?style=plastic&amp;logo=readthedocs&amp;logoColor=white"></a>
  <a href="docs/zh-CN/examples/game-of-life.md"><img alt="生命游戏示例"
    src="https://img.shields.io/badge/Example-Game_of_Life-7951A1?style=plastic&amp;logo=github&amp;logoColor=white"></a>
  <a href="https://github.com/OwlWaker/vk_window_lib/issues"><img alt="未关闭的议题"
    src="https://img.shields.io/github/issues/OwlWaker/vk_window_lib?style=plastic&amp;logo=github&amp;logoColor=white&amp;label=Issues&amp;color=5865A6"></a>
</p>

<p align="center">
  <a href="https://github.com/OwlWaker/vk_window_lib/stargazers"><img alt="GitHub 星标数"
    src="https://img.shields.io/github/stars/OwlWaker/vk_window_lib?style=for-the-badge&amp;color=007ec6"></a>
  <a href="https://github.com/OwlWaker/vk_window_lib/commits/main/"><img alt="main 分支提交数"
    src="https://img.shields.io/github/commit-activity/t/OwlWaker/vk_window_lib?style=for-the-badge&amp;label=Commits&amp;color=44AA00"></a>
</p>

VK Window Lib 是一个基于 Vulkan 的 C++20 二维绘图库，支持 macOS 和 Windows 原生窗口。**如果你用 raylib 写过应用，想沿用熟悉的即时绘制方式开发桌面工具或编辑器，这个项目很适合你。**

## 从 raylib 到 VK Window Lib

原来写在 `BeginDrawing` 和 `EndDrawing` 之间的绘制逻辑，在这里写进 `Canvas::Render` 回调。回调收到的 `Frame` 可以在窗口或 `RenderTexture` 上绘制图形、文字和图像。

| 桌面应用中的需求 | VK Window Lib 的处理方式 |
| --- | --- |
| 另开预览窗口，复用主窗口的纹理。 | 每个窗口有独立的画布和输入队列。[共享图形设备](docs/zh-CN/API.md#取得与共享设备)后，两个窗口可共用纹理和着色器。 |
| 复用带有 `time` 和 `resolution` 的 raylib 片元着色器。 | 用 [`device.LoadShader("effect.fs")`](docs/zh-CN/API.md#shader-管线与-glsl) 加载一次，每帧调用 `frame.DrawShader(rect, shader, {.time = seconds})`。库会按矩形尺寸填入分辨率。 |
| 两次查询 `IsMouseButtonDown` 之间，鼠标已经按下又松开。 | [`NextEvent`](docs/zh-CN/API.md#读取事件队列) 按顺序返回按下和松开事件，各自带有当时的指针位置。`GetSnapshot` 可读取最近一次 `PumpEvents` 发布的状态。 |
| 把离屏图像画回窗口时，容易忘记[将源矩形高度取负](https://github.com/raysan5/raylib/blob/6.2/examples/core/core_2d_camera_split_screen.c#L50-L52)。 | 窗口和[渲染纹理](docs/zh-CN/API.md#rendertexture-离屏绘制目标)都以左上角为原点，直接用 `DrawTexture` 绘制即可。 |
| 编辑器里只有光标在闪。 | 用带超时的 `WaitEvents` 等待输入或下次闪烁，再[局部重绘](docs/zh-CN/examples/partial-redraw.md)光标区域。收到 `NeedsFullRedraw` 时重绘整个窗口。 |

## 变化最大的是文字绘制

[raylib 的字体示例](https://github.com/raysan5/raylib/blob/6.2/examples/text/text_codepoints_loading.c#L40-L51)先收集码点，再调用 `LoadFontEx`。用 VK Window Lib 绘制文字，无需预先列出用户可能输入的字符。比如用户把 `notes.txt` 改名为 `杭州游记.txt`，在画布空闲时将完整的 UTF-8 文件名传给 [`CacheText`](docs/zh-CN/API.md#缓存与移除字形)，它只会补充尚未缓存的字形。

- **系统字体与排版。** 默认使用系统界面字体。macOS 的 Core Text 和 Windows 的 DirectWrite 负责处理连字、随上下文变化的字形和字体回退。
- **测量与对齐。** [`MeasureText`](docs/zh-CN/API.md#用-measuretext-测量文字) 可测量单行排版宽度、基线上下的高度和可选的墨迹范围。[`DrawText`](docs/zh-CN/API.md#绘制已缓存的文字) 支持逐行对齐和自定义行距。
- **字形复用。** 文字、字体或像素字号变化后，可用 `IsFontCached` 检查缓存。`DrawText` 不会临时栅格化字形。只要有一个字形未缓存，就会在录制整段文字前抛出 `FontUsageError`。

## 运行生命游戏

[示例](examples/main.cpp)复用静态网格纹理，并按当前像素字号[缓存十个数字](examples/view.hpp#L158-L180)。代数从 99 变成 100 时，无需再缓存字形。拖动鼠标绘制或擦除细胞，按空格键播放或暂停，按右方向键推进一代。

在仓库根目录执行以下命令。

**macOS** 需要 Xcode 命令行工具、CMake 3.25 或更高版本、Vulkan 头文件、MoltenVK、SPIRV-Headers 和 Shaderc（`glslc` 和 `libshaderc_shared`）。

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

**Windows 11 x64（MSVC）**。安装 Visual Studio 2022，勾选“使用 C++ 的桌面开发”和 Windows 11 SDK（10.0.22621 或更高版本），并安装 CMake 3.25+ 与 [Windows x64 版 Vulkan SDK](https://vulkan.lunarg.com/sdk/home#windows)。安装后打开新的 VS 2022 开发者 PowerShell，使 CMake 能读取 `VULKAN_SDK`。构建时会将 SDK 的 `shaderc_shared.dll` 复制到示例和测试程序旁。运行示例需要支持 Vulkan 1.1 的显卡驱动。

```powershell
cmake --preset windows-msvc -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows-msvc
.\out\windows-msvc\Release\vk_window_lib.exe
```

在 VS Code 中打开仓库根目录，安装 Microsoft 的 C/C++ 扩展。在“运行和调试”下拉框中选择 **Debug Desktop Demo (Windows / MSVC)**，按 **F5**。此配置会自动构建并启动带调试符号的 Debug 示例。构建任务优先使用环境变量 `VULKAN_SDK`，也可以使用仓库中的 `out/VulkanSDK`。

在带 Vulkan 驱动的 Windows 11 桌面会话中运行回归测试。

```powershell
cmake --preset windows-msvc -DVK_WINDOW_LIB_BUILD_TESTS=ON
cmake --build --preset windows-msvc
ctest --test-dir out/windows-msvc -C Release --output-on-failure
```

在 x64 开发者 PowerShell 中，可将上述命令中的 `windows-msvc` 换成 `windows-msvc-asan`（需安装 VS AddressSanitizer）或 `windows-clangcl-ubsan`（需 LLVM 和 Ninja），并将 `Release` 换成 `RelWithDebInfo`。

**Windows 11 x64（MSYS2 CLANG64）**。在同一个 CLANG64 终端中构建和运行，确保能通过 `PATH` 找到运行时 DLL。分发应用时，将所需的可再发行 DLL 放在可执行文件旁。

```sh
pacman -S --needed mingw-w64-clang-x86_64-{clang,cmake,ninja,vulkan-headers,vulkan-loader,shaderc,spirv-headers}
cmake --preset windows -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset windows
./out/windows/vk_window_lib.exe
```

## 平台实现与测试

公共 API 位于 [include/vk_window_lib](include/vk_window_lib)。`src/` 中的公共代码负责校验参数、管理状态和处理图像方向。[src/platform](src/platform) 下的头文件声明窗口、输入、图像、音频和字体的内部接口。CMake 按目标系统选择 [Windows](src/platform/windows) 或 [macOS](src/platform/macos) 实现。字体通过 `FontSource::Impl` 保存原生状态，窗口通过 [WindowPresenter](src/vulkan/presentation.hpp) 选择呈现后端。

两端配置时都加上 `-DVK_WINDOW_LIB_BUILD_TESTS=ON`。macOS 下运行 `ctest --test-dir out/macos --output-on-failure`，Windows 下使用上面的命令。可以按标签筛选测试。

| CTest 参数 | 覆盖范围 |
| --- | --- |
| `-L cpu` | 图像读写、EXIF 方向、坐标变换、相机、相交判定和着色器编译。无需创建窗口。 |
| `-L gpu` | 离屏像素、纹理过滤、曲线、着色器、字形缓存、跨窗口上传、绘制取消和模拟设备丢失。需要桌面会话和 Vulkan。 |
| `-L desktop` | Windows 窗口外观、输入、呈现及画布读回。 |

本地检查同步时，先安装 Khronos 验证层，设置 `VK_WINDOW_LIB_VALIDATION=1` 和 `VK_LAYER_VALIDATE_SYNC=1`，再运行 CTest。macOS 启用验证时还需配置 `-DVK_WINDOW_LIB_USE_VULKAN_LOADER=ON`。

## 安装与链接

使用 MSVC 时，将 `out/macos` 改为 `out/windows-msvc` 并加上 `--config Release`。使用 MSYS2 时，改为 `out/windows`。配置应用时，将 `CMAKE_PREFIX_PATH` 设为安装前缀。

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 1.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[GLFW 许可证](deps/glfw/LICENSE.md) · [miniaudio 许可证](deps/miniaudio/LICENSE)
