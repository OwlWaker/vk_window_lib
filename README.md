# VK Window Lib

English · [中文](#中文)

A C++20 library for drawing into native macOS windows. Each window exposes a canvas for shapes, UTF-8 text and images, and an input interface for events. Vulkan renders through MoltenVK. The desktop example uses these interfaces to run Conway’s Game of Life on a grid with wraparound edges. It draws the static grid into a render texture and reuses it as the cells evolve.

### Run Game of Life

From the repository root, with Xcode command-line tools, CMake 3.25+, Vulkan headers, MoltenVK, SPIRV-Headers and Shaderc (`glslc` and `libshaderc_shared`) installed:

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

Choose the pulsars (脉冲星), the glider gun (滑翔机枪) or a blank grid (空白). Drag from an empty cell to draw or from a live cell to erase. Editing pauses the simulation. Space toggles playback and the right arrow advances one generation. Reset (重置) restores the selected pattern. Click the speed control to cycle through 2, 6 and 12 generations per second.

### Install and link

Set `CMAKE_PREFIX_PATH` to the installation prefix when configuring your application.

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 0.4 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[API reference](docs/API.md)

Project code is distributed under the [zlib license](LICENSE). The bundled GLFW sources carry the [GLFW license](deps/glfw/LICENSE.md).

## 中文

[English](#vk-window-lib) · 中文

这是一个用于 macOS 原生窗口的 C++20 二维绘图库。每个窗口通过画布绘制图形、UTF-8 文字和图像，通过输入接口读取事件。底层使用 Vulkan 和 MoltenVK。桌面示例使用这些接口，在上下、左右边缘相连的网格上运行康威生命游戏。示例将静态网格绘制到渲染纹理，细胞演化时复用这张纹理。

### 运行生命游戏

安装 Xcode 命令行工具、CMake 3.25 或更新版本、Vulkan 头文件、MoltenVK、SPIRV-Headers 和 Shaderc（`glslc` 与 `libshaderc_shared`），在仓库根目录运行：

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

选择脉冲星、滑翔机枪或空白网格。从空格子开始拖动可绘制细胞，从活细胞开始拖动可擦除。编辑时自动暂停。空格键播放或暂停，右方向键推进一代。「重置」恢复当前预设。点击速度按钮可在每秒 2、6、12 代之间切换。

### 安装与链接

配置应用时，将 `CMAKE_PREFIX_PATH` 设为安装前缀。

```sh
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

```cmake
find_package(vk_window_lib 0.4 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

[API 文档](docs/API.md#中文)

项目代码采用 [zlib 许可证](LICENSE)。随库编译的 GLFW 使用 [GLFW 许可证](deps/glfw/LICENSE.md)。
