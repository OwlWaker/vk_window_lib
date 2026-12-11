# 示例目录

[English](../../en/examples/README.md) · 中文 · [API](../API.md)

每个 C++ 示例都有自己的 `main`。一次编译一个示例，使用 C++20 并链接 `vk_window_lib::vk_window_lib`。[构建与链接](../../../README.zh-CN.md#安装与链接)

## 窗口与输入

- [在指针位置画圆](pointer.md)
- [限制窗口尺寸](size-limits.md)

## 绘制与呈现

- [局部重绘闪烁的光标](partial-redraw.md)
- [叠加半透明填充色](color.md)

## 字体与文字

- [缓存并绘制输入文字](text-input.md)

## 纹理与读回

- [绘制离屏纹理](render-texture.md)
- [刷新窗口时复用缓存图层](cached-layer.md)
- [跨窗口共享纹理](shared-device.md)
- [将离屏纹理保存为 PNG](readback.md)

## 着色器

- [加载 raylib 片元着色器](load-shader.md)
- [绘制 Shadertoy 渐变动画](gradient.md)
- [用原生着色器参数控制灰度](grayscale.md)
- [对离屏图层应用着色器](layer-shader.md)

## 桌面示例

- [生命游戏](game-of-life.md)
