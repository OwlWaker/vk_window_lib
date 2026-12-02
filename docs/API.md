# API contracts

English · [中文](#中文)

### Frame recording

A `Window` owns its `Canvas` and `Input`. References returned by `GetCanvas` and `GetInput` expire with the window. Create, use and destroy windows on the main thread. Drain events and change window size, visibility or backdrop while the canvas is idle.

| Stage | Contract |
| --- | --- |
| Begin | `Redraw(background)` starts a full frame. `RedrawRegion(rect, background)` preserves pixels outside the region and requires valid canvas contents. A false return opens no frame. After resize, cancellation or scale change, a full redraw may be necessary. |
| Record | Draw in call order. Each new frame starts with the identity transform and a scissor equal to the redraw region. A drawing argument error rolls back that call; an unexpected recording failure can cancel the frame. |
| Finish | `Present` ends recording even if submission throws. `CancelDrawing` abandons an unfinished frame and is safe to repeat. `NeedsPresentationRetry` indicates that presentation should be attempted again. |
| Inspect | After presentation and outside a frame, `ReadPixels` returns tightly packed, top-left-origin, straight sRGB RGBA8 for a nonempty physical region inside `Canvas::GetPixelSize()`. `GetStats` reports cumulative frame counters and shared-device upload counters; subtract two readings to measure an interval. |


### Geometry, clipping and color

Pass logical points to drawing methods. The origin is at the top left, x increases rightward and y downward. The library applies `GetDisplayScale` once. Texture source rectangles, texture updates and canvas readback use physical pixels. `Window::GetPixelSize` measures the framebuffer; `Canvas::GetPixelSize` measures the acquired canvas. `MakeColor` takes straight sRGB floats with linear opacity, normally in [0, 1]. The renderer blends in linear premultiplied space.

| Operation | Behavior |
| --- | --- |
| `DrawRect`, `DrawRoundedRect`, `DrawRoundedOutline` | Border widths extend inward. Individual corner radii are ordered clockwise from top left. |
| `DrawCircle`, `DrawCircleOutline`, `DrawTriangle`, `DrawLine`, `DrawShadow` | Circle position is its center. Lines have round caps. Collinear triangle vertices produce no coverage. Shadow spread is in logical points. |
| `PushTransform`, `PopTransform`, `ResetTransform`, `GetTransform` | Right-multiply local transforms. `Translation * Scale` scales first. Rotation uses degrees. Reset clears the stack. |
| `SetScissor`, `PushScissor`, `PopScissor`, `ClearScissor` | Coordinates are relative to the target, independent of transforms. Set replaces the clip within the redraw region. Push intersects and saves. Clear restores the redraw region while preserving saved clips. |
| `ClearRect` | Clears to transparent black inside the redraw region, ignoring the current transform and user scissor. |

Coordinates and transformed bounds must be finite and representable. Popping an empty stack raises `StateError`. For `Point`, `Rect`, `Size`, `PixelSize`, `PixelRegion` and `Transform2D`, see [types.hpp](../include/vk_window_lib/types.hpp). Rectangle helpers include `FromSize`, `GetTopLeft`, `GetRight`, `GetBottom`, `GetCenterX`, `GetCenterY` and `Contains`. Use `Translation`, `Scale`, `Rotation`, `IsIdentity`, `TryInvert` and `ToTransformed` to build and inspect transforms.

### Text preparation and layout

Call `CacheText` outside a frame with the complete UTF-8 string (including newlines) and the logical font size that `DrawText` will use. Shaping may select ligatures or fallback faces. Preparing an alphabet alone does not cover every shaped run. The cache belongs to the window and uses integer pixel sizes: `floor(size × scale + 0.5)` must be in 1..16384. Validate even an empty string’s size. Prepare again after changing displays.

`IsFontCached` checks the whole string. `RemoveTextCache` removes shared glyph keys at that size, which can affect other strings. `Canvas::Font` controls the font path, eager loading, atlas size, pages per size, and size-cache budget. On page exhaustion a rebuild can replace that size’s glyphs with the current request; exceeding the size budget evicts the least recently prepared other size. Failed preparation preserves the previously published cache.

`DrawText` checks every line before recording any of them. Missing glyphs raise `FontUsageError` even for transparent or clipped text. Draw never prepares missing glyphs. The alignment rectangle sets the first line’s top and horizontal alignment; its height does not clip or wrap. A newline starts another line. Baseline spacing is `(ascent + descent + line_gap) × line_spacing`. Outside a frame, `MeasureText` returns single-line logical metrics. Asking for ink bounds requires cached glyphs. See [drawing.hpp](../include/vk_window_lib/drawing.hpp).

### Devices, images and lifetime

Use `Window::GetGraphicsDevice` to acquire a shared device handle. Pass it in another window’s `Options::device` to guarantee texture sharing. Each window has its own swapchain and font cache. Empty options reuse the runtime’s usable device when available.

`GraphicsDevice::CreateTexture` takes tightly packed RGBA8, `width × height × 4` bytes. `LoadTexture` decodes an image file. Both accept an optional mipmap flag. `Texture::Update` replaces a physical pixel region and rebuilds the available mip chain. `DrawTexture` takes a logical destination, optional source rectangle in texture pixels, clockwise rotation about the destination center, a sampling choice and a tint.

Copies of a `Texture` share pixels. `GetSize` gives its dimensions and `GetDevice` the owner. `Reset` releases one handle; submitted frames retain resources until safe. `IsValid` checks handle presence. Use `CanUse`, `IsSameDevice`, `IsUsable` and `GetStatus` before reusing resources. For background decoding call `Texture::LoadTask::Start`. `IsReady` polls; `TryTake` returns empty while pending; `Wait` blocks. Consume the task once on the main thread with the destination device. [Device](../include/vk_window_lib/graphics_device.hpp) · [Texture](../include/vk_window_lib/texture.hpp)

### Events and windows

Call `Application::PollEvents` once per loop and drain each window’s `Input::PollEvent` queue. `RequestClose` enqueues a window request; the application decides when to destroy it. `IsQuitRequested` reports application-wide quit. `WaitEvents` sleeps indefinitely or for a positive timeout in seconds. It does not publish snapshots. `Wake` can wake the loop from another thread. `Now` returns seconds; `GetPrimaryWorkArea` and `GetPrimaryRefreshRate` query the main display.

`GetState` returns held, pressed and released flags for keys or buttons. `GetScrollDelta` and `GetTextInput` use the same published snapshot. Copy the borrowed UTF-32 text before polling again. Use the event’s position for a click. `GetMousePosition`, `GetMousePixelPosition` and `IsHovered` query current state. Consecutive state-change events may coalesce; monitor `GetDroppedEventCount` for queue pressure. `Options::event_queue_capacity` defaults to 4096. At capacity the oldest event is evicted, except a close request at the head is protected.

| Window operation | Methods |
| --- | --- |
| Bounds in logical points | `Move`, `GetPosition`, `Resize`, `GetSize`, `SetSizeLimits`, `GetSizeLimits` |
| Appearance and input policy | `SetTitle`, `SetBackdrop`, `GetBackdrop`, `SetTitlebarRegion`, `GetTitlebarRegion`, `SetFloating`, `IsFloating`, `SetMousePassthrough`, `IsMousePassthrough`, `SetResizable`, `IsResizable` |
| Visibility and activation | `Show`, `Hide`, `Focus`, `RequestAttention`, `Minimize`, `Maximize`, `Restore`, `IsVisible`, `IsFocused`, `IsPresentable`, `IsMinimized`, `IsMaximized`, `IsFullscreen` |

`GetNativeHandle` borrows an NSWindow for the window’s lifetime. `SetLiveResizeCallback` runs synchronously during native resize. Finish or cancel its drawing before returning. Polling recursively and destroying windows during dispatch are unsupported. [Window options and methods](../include/vk_window_lib/window.hpp) · [Events and payloads](../include/vk_window_lib/input.hpp) · [Application](../include/vk_window_lib/application.hpp)

### Failures and recovery

Catch `UsageError` for invalid arguments, state, thread, missing glyph preparation or mismatched texture devices. Operational failures derive from `WindowError`, `FontError`, `ImageError` or `GraphicsError`. All derive from `Error`; standard allocation failures may propagate separately. `WindowError::GetCode` preserves the GLFW code when available and `VulkanError::GetResult` the Vulkan result.

After device loss, stop submitting work, destroy affected windows and create a new one with an empty device option. Check `GetGeneration` and recreate textures and per-window glyph caches. `IsDrawingUsable` reports the window backend’s health. [Exception types](../include/vk_window_lib/errors.hpp)

## 中文

[English](#api-contracts) · 中文

### 帧录制

每个 `Window` 持有自己的 `Canvas` 和 `Input`。`GetCanvas`、`GetInput` 返回的引用随窗口销毁而失效。在主线程创建、使用并销毁窗口。处理事件、改变窗口尺寸、可见性或背景材质时，画布应处于空闲状态。

| 阶段 | 调用约定 |
| --- | --- |
| 开始 | `Redraw(background)` 开始完整帧。`RedrawRegion(rect, background)` 保留区域外的像素，前提是画布已有有效内容。两者返回 false 都表示本次未开始绘制。尺寸或缩放改变、帧被取消后，可能需要先完整重绘。 |
| 录制 | 按调用顺序绘制。每帧从单位变换开始，初始裁剪区等于重绘区。绘图参数错误只回滚本次调用，其他录制异常可能取消整帧。 |
| 结束 | `Present` 提交并结束录制，抛出异常时也会结束。`CancelDrawing` 放弃未提交帧，可重复调用。`NeedsPresentationRetry` 表示需要再次尝试呈现。 |
| 查看结果 | 呈现成功后，在帧外调用 `ReadPixels` 读回紧密排列、左上角为原点的非预乘 sRGB RGBA8。物理像素区域必须非空且位于 `Canvas::GetPixelSize()` 内。`GetStats` 返回累计值，绘制统计按窗口计，上传统计按共享设备计；两次读数之差即为区间增量。 |

### 几何、裁剪与颜色

绘图接口使用逻辑点。原点在左上角，x 向右、y 向下。库统一应用一次 `GetDisplayScale`，调用方传入原始逻辑坐标。纹理源矩形、纹理更新、画布读回使用物理像素。`Window::GetPixelSize` 是窗口帧缓冲尺寸，`Canvas::GetPixelSize` 是实际画布尺寸。`MakeColor` 接收非预乘的 sRGB 浮点分量和线性透明度，通常取 [0, 1]。内部在线性预乘空间混合。

| 操作 | 行为 |
| --- | --- |
| `DrawRect`、`DrawRoundedRect`、`DrawRoundedOutline` | 边框向内绘制。四个角的半径从左上角开始按顺时针传入。 |
| `DrawCircle`、`DrawCircleOutline`、`DrawTriangle`、`DrawLine`、`DrawShadow` | 圆的位置表示圆心。线段端点为圆形。三点共线时三角形没有覆盖面积。阴影扩散量使用逻辑点。 |
| `PushTransform`、`PopTransform`、`ResetTransform`、`GetTransform` | 局部矩阵右乘。`Translation * Scale` 先缩放再平移。旋转单位为度。重置会清空变换栈。 |
| `SetScissor`、`PushScissor`、`PopScissor`、`ClearScissor` | 裁剪坐标相对绘制目标，独立于变换。Set 在重绘区内替换裁剪区，Push 保存并取交集，Clear 恢复重绘区且保留栈内记录。 |
| `ClearRect` | 将指定矩形在重绘区内的部分清成透明黑，忽略当前变换和用户裁剪。 |

坐标与变换后的边界必须有限且可表示。空栈弹出会抛出 `StateError`。`Point`、`Rect`、`Size`、`PixelSize`、`PixelRegion` 和 `Transform2D` 见 [types.hpp](../include/vk_window_lib/types.hpp)。矩形提供 `FromSize`、`GetTopLeft`、`GetRight`、`GetBottom`、`GetCenterX`、`GetCenterY`、`Contains`。构造和检查变换使用 `Translation`、`Scale`、`Rotation`、`IsIdentity`、`TryInvert`、`ToTransformed`。

### 文字准备与排版

在帧外调用 `CacheText`，传入 `DrawText` 将要使用的完整 UTF-8 字符串（含换行）和逻辑字号。排版可能选择连字或后备字体，只缓存字母表不足以覆盖所有排版结果。缓存归窗口所有，按整像素字号索引：`floor(字号 × 缩放比 + 0.5)` 必须在 1..16384 之间。空字符串也检查字号。切换屏幕后应重新准备。

`IsFontCached` 检查整段文字；`RemoveTextCache` 移除该字号共享的字形键，可能影响其他字符串。`Canvas::Font` 配置路径、预加载、图集尺寸、每字号页数和字号缓存数量。页数耗尽时会尝试仅用本次请求重建该字号；字号数量超限时淘汰最近最少准备的其他字号。准备失败会保留此前已发布的缓存。

`DrawText` 在录制前检查所有行。即使文字透明或位于裁剪区外，缺字也会抛出 `FontUsageError`。绘制不会补缓存。对齐矩形控制首行顶部和水平对齐，高度不触发裁剪或折行。换行符开始新行，基线间距为 `(ascent + descent + line_gap) × line_spacing`。帧外调用 `MeasureText` 获取单行逻辑度量，要求墨迹边界时需先准备字形。见 [drawing.hpp](../include/vk_window_lib/drawing.hpp)。

### 设备、图像与寿命

通过 `Window::GetGraphicsDevice` 取得共享设备句柄。将它传给另一个窗口的 `Options::device` 可明确共享纹理。每个窗口都有自己的交换链和字体缓存。设备选项为空时，优先复用当前运行时的可用设备。

`GraphicsDevice::CreateTexture` 接收紧密排列的 RGBA8 数据，长度为 `宽 × 高 × 4` 字节。`LoadTexture` 从文件解码。两者均可选择生成 mipmap。`Texture::Update` 替换物理像素区域，并重建已有的 mip 链。`DrawTexture` 接收逻辑目标矩形、可选的纹理像素源矩形、绕目标中心顺时针旋转的角度、采样方式和着色值。

复制 `Texture` 共享像素。`GetSize` 返回尺寸，`GetDevice` 返回所属设备。`Reset` 释放一个句柄，已提交的帧会保活所需资源。`IsValid` 检查句柄是否非空。复用前可用 `CanUse`、`IsSameDevice`、`IsUsable`、`GetStatus` 检查兼容性和状态。后台解码使用 `Texture::LoadTask::Start`。`IsReady` 查询进度，`TryTake` 在未完成时返回空，`Wait` 会阻塞。在主线程使用目标设备取走结果一次。[设备](../include/vk_window_lib/graphics_device.hpp) · [纹理](../include/vk_window_lib/texture.hpp)

### 事件与窗口

每轮调用一次 `Application::PollEvents`，再用 `Input::PollEvent` 取尽各窗口的事件。`RequestClose` 将关闭请求入队，由应用决定何时销毁该窗口。`IsQuitRequested` 查询应用级退出请求。`WaitEvents` 可以无限期休眠，也可以传入以秒计的正超时；等待不会发布输入快照。其他线程可调用 `Wake` 唤醒主循环。`Now` 返回秒数；`GetPrimaryWorkArea` 和 `GetPrimaryRefreshRate` 查询主屏幕。

`GetState` 返回键或鼠标按钮的持续按下、本轮按下和释放标志。`GetScrollDelta` 和 `GetTextInput` 也读取本轮快照。UTF-32 文本是借用视图，若需保留应在下次轮询前复制。处理点击时读取事件里的坐标；`GetMousePosition`、`GetMousePixelPosition` 和 `IsHovered` 返回实时状态。相邻的同类状态事件可能合并。`Options::event_queue_capacity` 默认 4096，可用 `GetDroppedEventCount` 监测溢出。队列满时通常淘汰队首，但会保护位于队首的关闭请求。

| 窗口操作 | 方法 |
| --- | --- |
| 逻辑点位置和尺寸 | `Move`、`GetPosition`、`Resize`、`GetSize`、`SetSizeLimits`、`GetSizeLimits` |
| 外观和交互策略 | `SetTitle`、`SetBackdrop`、`GetBackdrop`、`SetTitlebarRegion`、`GetTitlebarRegion`、`SetFloating`、`IsFloating`、`SetMousePassthrough`、`IsMousePassthrough`、`SetResizable`、`IsResizable` |
| 显示与激活 | `Show`、`Hide`、`Focus`、`RequestAttention`、`Minimize`、`Maximize`、`Restore`、`IsVisible`、`IsFocused`、`IsPresentable`、`IsMinimized`、`IsMaximized`、`IsFullscreen` |

`GetNativeHandle` 借用 NSWindow，有效期与窗口相同。`SetLiveResizeCallback` 在原生缩放过程中同步执行，返回前应提交或取消本次绘制。事件派发期间不支持递归轮询或销毁窗口。[窗口选项和操作](../include/vk_window_lib/window.hpp) · [事件与载荷](../include/vk_window_lib/input.hpp) · [应用](../include/vk_window_lib/application.hpp)

### 失败与恢复

参数、状态、线程、文字缺缓存和纹理设备不匹配等调用错误可捕获 `UsageError`。运行失败分别归入 `WindowError`、`FontError`、`ImageError` 或 `GraphicsError`。库异常均继承 `Error`，标准分配异常可能独立传播。`WindowError::GetCode` 在有 GLFW 错误码时保留该值，`VulkanError::GetResult` 返回 Vulkan 结果码。

设备丢失后停止提交，销毁受影响的窗口，并使用空设备选项创建新窗口。检查 `GetGeneration`，在新设备上重建纹理，并为每个窗口重新准备文字。`IsDrawingUsable` 查询窗口绘制后端的健康状态。[异常类型](../include/vk_window_lib/errors.hpp)
