# Changelog

English · [中文](#中文)

## 0.3.0

Drawing and input moved to window-owned interfaces, and texture creation to the shared device. Font caches are per window. Canvas readback exposes the actual canvas size. Usage, font, image and graphics failures have distinct types. Recompile and follow the [migration table](docs/COMPATIBILITY.md).

## 0.2.1

Background image decoding starts independently of the destination device. Supply that device when consuming the result. Text preparation synchronizes display scale while idle.

## 0.2.0

Draw commands retain their own payloads and reuse recorded geometry. Texture decode tasks became sole owners of their state and require a consumer rebuild. The build removed automated test targets and the build-tests option.

## 0.1.4

Readback preserves canvas contents and reports device loss. Fixes covered event delivery, resize callbacks, window activation, backdrops, newline caching, EXIF orientation, shader embedding and installed loader selection.

## 0.1.3

Consolidated per-window Vulkan state and readback, grouped backend headers and shaders, and standardized macOS-specific file names.

## 0.1.2

Added geometry coverage checks and public-name/version documentation checks. Derived the version string from macros and consolidated duplicated drawing declarations.

## 0.1.1

Reused shaped glyph keys for cache lookup and validated every line before recording text. Cache hits refresh the size budget’s recency tracking.

## 0.1.0

Initial release for macOS with window events, vector primitives, clipping, transforms, explicit glyph caching, textures, async image decoding, canvas readback and device sharing.

## 中文

[English](#changelog) · 中文

### 0.3.0

绘图和输入改由窗口持有的接口提供，纹理通过共享设备创建。每个窗口独立缓存字体，可查询读回使用的实际画布尺寸。调用、字体、图像及图形后端错误有各自类型。请重新编译，并参考[迁移表](docs/COMPATIBILITY.md#中文)。

### 0.2.1

后台图像解码与目标设备解耦，取结果时传入设备。文字准备在空闲状态同步屏幕缩放。

### 0.2.0

绘制命令持有各自的数据并复用已记录的几何信息。纹理解码任务独占自身状态，调用方需重新编译。构建移除了自动测试目标和对应选项。

### 0.1.4

读回保留画布内容并报告设备丢失。修复事件投递、缩放回调、窗口激活、背景材质、换行缓存、EXIF 方向、着色器嵌入和安装包 loader 选择。

### 0.1.3

归并每窗口的 Vulkan 状态和读回路径，整理后端头文件、着色器以及 macOS 专用文件名。

### 0.1.2

新增几何覆盖检查及文档公开名称、版本检查。版本字符串改由宏生成，合并重复的绘图声明。

### 0.1.1

缓存查询复用排版字形键，录制文字前检查所有行。命中会更新字号缓存的最近使用记录。

### 0.1.0

首个 macOS 版本，提供窗口事件、图元、裁剪、变换、显式字形缓存、纹理、异步解码、画布读回和设备共享。
