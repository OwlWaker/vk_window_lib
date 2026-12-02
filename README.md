# VK Window Lib

English · [中文](#中文)

A C++20 library for drawing into native macOS windows. Each window exposes a canvas for shapes, UTF-8 text and images, and an input interface for events. Vulkan renders through MoltenVK. The calculator example implements its own controls using these public interfaces.

### Run the calculator

From the repository root, with Xcode command-line tools, CMake 3.25+, Vulkan headers, MoltenVK and `glslc` installed:

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

- [First window](docs/GETTING_STARTED.md)
- [API contracts](docs/API.md)
- [Build and install](docs/BUILDING.md)
- [Implementation map](docs/ARCHITECTURE.md)
- [Upgrade from 2.x](docs/COMPATIBILITY.md)
- [Release history](CHANGELOG.md)

Project code is distributed under the [zlib license](LICENSE). The [bundled GLFW sources](deps/README.md) carry their own license.

## 中文

[English](#vk-window-lib) · 中文

这是一个用于 macOS 原生窗口的 C++20 二维绘图库。每个窗口通过画布绘制图形、UTF-8 文字和图像，通过输入接口读取事件。底层使用 Vulkan 和 MoltenVK。仓库里的计算器示例使用这些公开接口自行绘制控件。

### 运行计算器

安装 Xcode 命令行工具、CMake 3.25 或更新版本、Vulkan 头文件、MoltenVK 和 `glslc`，在仓库根目录运行：

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

- [第一个窗口](docs/GETTING_STARTED.md#中文)
- [接口约定](docs/API.md#中文)
- [构建与安装](docs/BUILDING.md#中文)
- [实现结构](docs/ARCHITECTURE.md#中文)
- [从 2.x 迁移](docs/COMPATIBILITY.md#中文)
- [版本记录](CHANGELOG.md#中文)

项目代码采用 [zlib 许可证](LICENSE)。[随库编译的 GLFW](deps/README.md#中文) 使用其自身许可证。
