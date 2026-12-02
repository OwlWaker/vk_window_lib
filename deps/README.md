# Bundled dependencies

English · [中文](#中文)

[GLFW 3.4](https://github.com/glfw/glfw/tree/3.4) is the vendored dependency. The [local target](glfw/CMakeLists.txt) builds the Cocoa subset. Its static archive is exported with the library, so consumers link only `vk_window_lib::vk_window_lib`. Preserve the [GLFW license](glfw/LICENSE.md) when redistributing.

When updating GLFW, check the local [Cocoa window code](glfw/src/cocoa_window.m) for its independent maximum-width and maximum-height handling. Keep the files selected by the local build. Vulkan headers, MoltenVK and Shaderc are external build dependencies. Font shaping and rasterization use the system CoreText and CoreGraphics frameworks. [Build instructions](../docs/BUILDING.md)

## 中文

[English](#bundled-dependencies) · 中文

仓库内置 [GLFW 3.4](https://github.com/glfw/glfw/tree/3.4)。[本地构建目标](glfw/CMakeLists.txt)编译 Cocoa 子集，并随主库导出静态库，调用方只需链接 `vk_window_lib::vk_window_lib`。分发时请保留 [GLFW 许可证](glfw/LICENSE.md)。

升级 GLFW 时，核对[本地 Cocoa 窗口实现](glfw/src/cocoa_window.m)中最大宽度和最大高度可分别设置的行为，并保留本地构建所选文件。Vulkan 头文件、MoltenVK 和 Shaderc 由构建环境提供。字体排版与光栅化使用系统 CoreText 和 CoreGraphics 框架。[构建说明](../docs/BUILDING.md#中文)
