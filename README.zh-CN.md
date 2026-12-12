[English](README.md) · 中文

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

**VK Window Lib** 是面向 macOS 和 Windows 的 C++20 原生窗口与 Vulkan 2D 绘图库。

[设计理念与优势](#设计理念与优势) · [第一个窗口](#第一个窗口) · [构建环境](#构建环境) · [安装与链接](#安装与链接) · [运行生命游戏](#运行生命游戏) · [API 需求索引](docs/zh-CN/API.md#需求索引) · [全部示例](docs/zh-CN/examples/README.md)

## 设计理念与优势

**应用决定何时更新、画什么，库负责管理 Vulkan 资源、提交命令和呈现画面。**

### 与其他图形库相比

| 项目 | 主要用途 | VK Window Lib 在桌面应用中的优势 |
| --- | --- | --- |
| [Vulkan2DRenderer](https://github.com/Noxagonal/Vulkan2DRenderer) | 同样支持 Vulkan 2D 绘制和多窗口，提供实例化绘制和网格变形。 | 开发编辑器时，可直接组合[原生标题栏](docs/zh-CN/API.md#自定义标题栏窗口)、系统文字排版和[局部重绘](docs/zh-CN/examples/partial-redraw.md)。光标闪烁时只需重画它所在的区域。 |
| [vk-bootstrap](https://github.com/charles-lunarg/vk-bootstrap) | 简化 Vulkan 实例、设备和交换链的创建。 | 库还负责帧同步、绘制命令提交和呈现。通过 `Frame` 就能画图形、文字和纹理，无需自己搭建 2D 渲染器。 |
| [GLFW](https://www.glfw.org/docs/latest/vulkan_guide.html) | 管理窗口和输入，创建 Vulkan 窗口表面。 | 在 GLFW 基础上为每个窗口提供画布，窗口和[离屏纹理](docs/zh-CN/examples/render-texture.md)可以复用同一套绘制代码。 |
| [raylib](https://github.com/raysan5/raylib/blob/master/examples/core/core_basic_window.c) | 用 `BeginDrawing` 和 `EndDrawing` 组织每帧绘制。 | 保留即时绘制方式，各窗口可以独立提交画面。编辑器和[预览窗口](docs/zh-CN/examples/shared-device.md)共享设备时，同一张图片只需上传一次。 |

### 窗口与输入

- **一个事件循环管理多个窗口。** `Application` 和 `Window` 可在主线程上独立创建。各窗口有自己的输入队列和画布，使用同一图形设备时可[共享纹理与着色器](docs/zh-CN/examples/shared-device.md)。
- **按用途组合窗口样式。** [透明覆盖层](docs/zh-CN/API.md#透明覆盖层)能把点击传给下方窗口。工具面板可以置顶而不抢焦点，也可以保留系统按钮并[自定义标题栏](docs/zh-CN/API.md#自定义标题栏窗口)。
- **事件与快照互补。** 两帧之间的按下和松开可按顺序处理，拖动时可反复读取[输入快照](docs/zh-CN/API.md#读取输入快照)。

### 更新与绘制

- **空闲时休眠。** 用 `app.Run` 或接入[已有主循环](docs/zh-CN/API.md#运行事件循环)。输入、动画定时或后台任务都能唤醒主线程。
- **只重绘变化的区域。** 文本框可以[只重绘光标](docs/zh-CN/examples/partial-redraw.md)，画布可以[缓存静态网格](docs/zh-CN/examples/cached-layer.md)。局部重绘保留区域外的像素，呈现时仍可能复制整张画布。
- **绘制重试不重复处理输入。** 在 `Render` 外更新状态，根据 [`FrameResult`](docs/zh-CN/API.md#处理帧返回值) 判断是否需要重试或重绘整窗。

### 文字、图像与音频

- **系统排版，显式缓存。** Core Text 和 DirectWrite 负责文字塑形与字体回退。先用 [`CacheText`](docs/zh-CN/API.md#缓存与移除字形) 准备字形，`DrawText` 遇到缺失的缓存会在记录该段文字前报错。
- **异步加载图片。** [`Image::LoadAsync`](docs/zh-CN/API.md#后台解码图像) 让主线程继续响应输入。解码完成后再上传纹理，后续可以只更新变化的像素。
- **预览和导出共用绘制代码。** 画到离屏纹理后，可[应用着色器](docs/zh-CN/examples/layer-shader.md)或[导出 PNG](docs/zh-CN/examples/readback.md)。也可接入 [raylib 片元着色器或单遍 Shadertoy 特效](docs/zh-CN/API.md#使用-raylib-或-shadertoy-特效)。
- **音频混音。** 同一[音频设备](docs/zh-CN/API.md#加载与混音)可流式播放背景音乐，同时播放预先解码的短音效。

### 性能与故障恢复

- **批处理保留绘制顺序。** 库只合并状态相同且连续的绘制区间，减少绘制命令，同时保持半透明图层的叠放顺序。
- **分开统计绘制与上传。** 按窗口查看[绘制次数和呈现像素数](docs/zh-CN/API.md#查询绘制与呈现计数)，按设备查看[上传字节数、批次和等待时间](docs/zh-CN/API.md#查询上传计数)。
- **按故障范围重建资源。** Windows 合成设备丢失时，若 Vulkan 设备仍可用，可以只重建受影响的窗口。[Vulkan 设备丢失](docs/zh-CN/API.md#设备丢失后恢复)时则需重建相关窗口和 GPU 资源。

## 第一个窗口

蓝色圆点跟随鼠标移动。示例包含事件处理、绘制、等待和退出。保存为 `main.cpp`，按[安装与链接](#安装与链接)构建。

```cpp
#include <functional>
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application 负责所有窗口的事件循环。每个 Window 都有自己的输入对象 Input 和画布 Canvas。
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Run 在每轮回调前处理系统事件。回调返回 true 继续循环，返回 false 退出。
    app.Run([&] {
        // Input 提供事件队列和本轮输入状态的快照。
        vk_window_lib::Input& input = window.GetInput();

        // 每个 Event 描述一次输入或窗口变化。队列为空时，NextEvent 返回空的 optional，结束这层循环。
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // 从快照中读取鼠标位置。Point 的 x、y 与绘制坐标一样，都从窗口内容区左上角起算，单位为逻辑点。
        const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition();

        // draw 按引用捕获鼠标坐标 pointer，返回类型为 void。Render 提供的 Frame 只在这次回调中有效。
        // DrawCircle 在当前帧中记录绘制命令，以 pointer 为圆心，画一个半径为 10 个逻辑点的蓝色圆。
        const std::function<void(vk_window_lib::Frame&)> draw = [&pointer](vk_window_lib::Frame& frame) {
            frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
        };

        // GetCanvas 返回窗口持有的画布。Render 在开始绘制后调用 draw，回调结束后尝试提交整帧。
        // FrameResult 表示这次绘制的结果。窗口最小化时，Render 可能跳过 draw，直接返回 Retry。
        const vk_window_lib::FrameResult result = window.GetCanvas().Render(draw);

        // Submitted 表示提交成功，画面可能稍后才显示。此时等待下一个事件即可。
        if (result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

        // 否则最多等待 1/60 秒（约 16.67 毫秒）再重试。有事件时 WaitEvents 会提前返回。
        else app.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

## 构建环境

需要 **CMake 3.25 或更高版本**。选用下列一种环境，后续构建库和应用时使用同一套工具链。

- **macOS**　安装 Xcode 命令行工具、Vulkan 头文件、MoltenVK、SPIRV-Headers 和 Shaderc（`glslc` 与 `libshaderc_shared`）。
- **Windows 11 x64 · MSVC**　安装 Visual Studio 2022 的“使用 C++ 的桌面开发”工作负载、Windows 11 SDK 10.0.22621 或更高版本，以及 [Vulkan SDK](https://vulkan.lunarg.com/sdk/home#windows)。新开 VS 2022 开发者 PowerShell，让 CMake 读取 `VULKAN_SDK`。
- **Windows 11 x64 · MSYS2 CLANG64**　在 CLANG64 终端中执行以下命令，并在同一终端中构建和运行程序。

```sh
pacman -S --needed mingw-w64-clang-x86_64-{clang,cmake,ninja,vulkan-headers,vulkan-loader,shaderc,spirv-headers}
```

Windows 运行时需要支持 Vulkan 1.1 的显卡驱动。分发应用时，随程序附带所需的可再分发 DLL。

## 安装与链接

### 1. 安装库

准备好[构建环境](#构建环境)后，在**仓库根目录**执行对应的一组命令。它们只构建库及其依赖，并将头文件、静态库和 CMake 包安装到 `$HOME/vk-window-install`。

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

### 2. 创建应用

两个平台使用相同的 C++20 接口和 CMake 目标。在仓库外新建一个应用目录，把[第一个窗口](#第一个窗口)保存为 `main.cpp`，在同一目录创建 `CMakeLists.txt`。

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)

find_package(vk_window_lib 1.2 CONFIG REQUIRED)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

### 3. 编译并运行

在**应用目录**执行对应的命令。如果自定义了安装位置，将 `CMAKE_PREFIX_PATH` 改成安装时使用的 `--prefix`。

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

启动 Windows 应用前，确保 `shaderc_shared.dll` 在可执行文件旁或 `PATH` 中。

## 运行生命游戏

准备好[构建环境](#构建环境)后，直接在**仓库根目录**构建并启动[生命游戏](docs/zh-CN/examples/game-of-life.md)。无需安装库或创建 `main.cpp`。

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

拖动鼠标绘制或擦除细胞，按空格键播放或暂停，按右方向键推进一代。[事件循环](examples/main.cpp)在暂停时等待输入，播放时等待下一次更新。[绘制代码](examples/view.hpp)复用网格纹理，并提前缓存十个数字，因此代数从 99 变成 100 时无需加载新字形。

**使用 VS Code 调试 Windows 示例。** 在 VS Code 中打开仓库根目录，安装 Microsoft 的 C/C++ 扩展。在“运行和调试”下拉框中选择 **Debug Desktop Demo (Windows / MSVC)**，按 **F5**。此配置会自动构建并启动带调试符号的 Debug 示例。构建任务优先使用环境变量 `VULKAN_SDK`，也可以使用仓库中的 `out/VulkanSDK`。

## 许可证与项目链接

[zlib 许可证](LICENSE) · [GLFW 许可证](deps/glfw/LICENSE.md) · [miniaudio 许可证](deps/miniaudio/LICENSE)
