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

### Install and link

Set `CMAKE_PREFIX_PATH` to the installation prefix when configuring your application.

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 3.0 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[API reference](docs/API.md)

Project code is distributed under the [zlib license](LICENSE). The bundled GLFW sources carry the [GLFW license](deps/glfw/LICENSE.md).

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

### 安装与链接

配置应用时，将 `CMAKE_PREFIX_PATH` 设为安装前缀。

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 3.0 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[API 文档](docs/API.md#中文)

项目代码采用 [zlib 许可证](LICENSE)。随库编译的 GLFW 使用 [GLFW 许可证](deps/glfw/LICENSE.md)。
