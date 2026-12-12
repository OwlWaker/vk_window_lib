# 生命游戏

[English](../../en/examples/game-of-life.md) · 中文 · [API](../API.md) · [示例目录](README.md)

在仓库根目录构建并运行桌面示例。拖动鼠标绘制或擦除细胞。空格键切换播放与暂停，右方向键推进一代。

[在 macOS 或 Windows 上构建与运行](../../../README.zh-CN.md#运行生命游戏)

## 源码导读

- [main.cpp](../../../examples/main.cpp) 中的 `Application` 负责事件循环，`Window` 持有输入队列和画布。`Demo` 处理输入，按播放速度调用 `Board::Step`，并在需要重绘时调用 `DemoView::Draw`。
- [life.hpp](../../../examples/life.hpp) 中的 `Board` 保存细胞的存活状态并计算下一代。`Cell` 用列号和行号定位一个格子，`Pattern` 指定初始图案。
- [view.hpp](../../../examples/view.hpp) 中的 `Layout` 计算绘制区域，也用这些区域判断鼠标指向哪个按钮或格子。`Controls` 保存播放、悬停和按下状态。`DemoView` 复用网格纹理，并提前缓存十个数字，计数器从 99 变为 100 时无需再加载字形。

## 相关 API

[运行事件循环](../API.md#运行事件循环) · [缓存与移除字形](../API.md#缓存与移除字形) · [`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标)
