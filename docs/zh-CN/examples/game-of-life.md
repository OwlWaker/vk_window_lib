# 生命游戏

[English](../../en/examples/game-of-life.md) · 中文 · [API](../API.md) · [示例目录](README.md)

在仓库根目录构建并运行桌面示例。拖动鼠标绘制或擦除细胞。空格键切换播放与暂停，右方向键推进一代。

[在 macOS 或 Windows 上构建与运行](../../../README.zh-CN.md#运行生命游戏)

## 源码导读

- [main.cpp](../../../examples/main.cpp) 处理输入、推进模拟，并等待下次事件或计时更新。
- [life.hpp](../../../examples/life.hpp) 保存细胞状态并计算下一代。
- [view.hpp](../../../examples/view.hpp) 将静态网格缓存到离屏纹理，并提前缓存代数计数器使用的十个数字。计数器从 99 变为 100 时无需再加载字形。

## 相关 API

[运行事件循环](../API.md#运行事件循环) · [缓存与移除字形](../API.md#缓存与移除字形) · [`RenderTexture` 离屏绘制目标](../API.md#rendertexture-离屏绘制目标)
