# Build and install

English · [中文](#中文)

### Requirements

Build on macOS with Apple Clang (C++20 and Objective-C++), CMake 3.25+, Vulkan headers, Shaderc and MoltenVK. GLFW’s Cocoa backend is in the repository. Install Xcode command-line tools with `xcode-select --install` if needed.

```sh
xcode-select -p
brew install cmake molten-vk vulkan-headers shaderc
```

### Build the static library

Run from the repository root. The `macos` preset writes a Release build to `out/macos`. The build compiles GLSL and embeds the shader bytecode. Installation exports headers, archives, licenses and a CMake package.

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=OFF
cmake --build --preset macos
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

For the example, enable the desktop demo and run it in a graphical session:

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

### Link an application

Use `find_package(vk_window_lib 0.3 CONFIG REQUIRED)` with the installation prefix as shown in [First window](GETTING_STARTED.md). Alternatively, put the repository under `vendor/vk_window_lib` in your source tree and add these lines after defining your executable:

```cmake
add_subdirectory(vendor/vk_window_lib)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

### Build options and diagnostics

- `VK_WINDOW_LIB_BUILD_DESKTOP_DEMO` defaults to `OFF`. The example target is `vk_window_lib_example` and its executable is `vk_window_lib`.
- `VK_WINDOW_LIB_WERROR` defaults to `ON`. Use the `macos-asan` or `macos-ubsan` configure and build presets for sanitizer builds.
- The default link is directly to MoltenVK. For a nonstandard installation, set `VK_WINDOW_LIB_MOLTENVK_LIBRARY` to its library file. If configuration cannot locate the headers or compiler, set `VULKAN_INCLUDE_DIR` or `GLSLC_EXECUTABLE`.
- To enable Vulkan validation, build with the loader and make the MoltenVK ICD and validation layer visible to it:

```sh
brew install vulkan-loader vulkan-validationlayers
cmake -S . -B out/validation -DVK_WINDOW_LIB_USE_VULKAN_LOADER=ON -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build out/validation
VK_WINDOW_LIB_VALIDATION=1 ./out/validation/vk_window_lib
```

If discovery fails, point `VK_ICD_FILENAMES` at the installed MoltenVK ICD manifest and `VK_LAYER_PATH` at the directory containing the Khronos layer manifest. Check that its library path resolves to the installed dylib. Run `python3 tools/check_docs.py` after changing public names or version numbers.

## 中文

[English](#build-and-install) · 中文

### 环境

在 macOS 上使用支持 C++20 与 Objective-C++ 的 Apple Clang、CMake 3.25 或更新版本、Vulkan 头文件、Shaderc 和 MoltenVK。仓库随附 GLFW 的 Cocoa 后端。缺少 Xcode 命令行工具时，先运行 `xcode-select --install`。

```sh
xcode-select -p
brew install cmake molten-vk vulkan-headers shaderc
```

### 编译静态库

从仓库根目录运行。`macos` 预设将 Release 构建写入 `out/macos`。构建时会编译 GLSL，并把着色器字节码嵌入库中。安装内容包含头文件、静态库、许可证与 CMake 包。

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=OFF
cmake --build --preset macos
cmake --install out/macos --prefix "$HOME/vk-window-install"
```

要运行示例，打开桌面示例选项并在图形会话中执行：

```sh
cmake --preset macos -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build --preset macos
./out/macos/vk_window_lib
```

### 链接应用

使用安装包时，按[第一个窗口](GETTING_STARTED.md#中文)设置安装前缀并调用 `find_package(vk_window_lib 0.3 CONFIG REQUIRED)`。也可以把本仓库放在应用的 `vendor/vk_window_lib` 下，在定义可执行目标后添加：

```cmake
add_subdirectory(vendor/vk_window_lib)
target_link_libraries(my_app PRIVATE vk_window_lib::vk_window_lib)
```

### 构建选项与诊断

- `VK_WINDOW_LIB_BUILD_DESKTOP_DEMO` 默认关闭。示例目标名是 `vk_window_lib_example`，可执行文件名是 `vk_window_lib`。
- `VK_WINDOW_LIB_WERROR` 默认开启。需要地址或未定义行为检测时，配置和构建均使用 `macos-asan` 或 `macos-ubsan` 预设。
- 默认直接链接 MoltenVK。安装位置不标准时，把 `VK_WINDOW_LIB_MOLTENVK_LIBRARY` 指向库文件。找不到 Vulkan 头文件或着色器编译器时，分别设置 `VULKAN_INCLUDE_DIR` 或 `GLSLC_EXECUTABLE`。
- 启用 Vulkan 验证时，改为链接 loader，并确保它能找到 MoltenVK ICD 和验证层：

```sh
brew install vulkan-loader vulkan-validationlayers
cmake -S . -B out/validation -DVK_WINDOW_LIB_USE_VULKAN_LOADER=ON -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON
cmake --build out/validation
VK_WINDOW_LIB_VALIDATION=1 ./out/validation/vk_window_lib
```

若加载失败，把 `VK_ICD_FILENAMES` 指向已安装的 MoltenVK ICD 清单，把 `VK_LAYER_PATH` 指向 Khronos 验证层清单所在目录，检查清单中的库路径是否指向已安装的 dylib。公开名称或版本号有改动时运行 `python3 tools/check_docs.py`。
