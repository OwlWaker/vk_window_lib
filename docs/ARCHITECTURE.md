# Implementation map

English · [中文](#中文)

Follow a frame from the public API to its implementation. A rectangle passes through `Canvas::DrawRect`, rectangle recording, then `VulkanContext::SubmitFrame` when the caller presents. Text adds an earlier preparation step; pixel readback happens after presentation.

| Start here | Responsibility |
| --- | --- |
| [Event pump](../src/application.cpp) | The runtime registers windows, dispatches native events and publishes pending input for every window before reporting deferred errors. |
| [Window](../src/window.cpp) | Owns the GLFW window and its drawing and event state. Synchronizes native drawable size and scale before rendering. |
| [Input](../src/input.cpp) | Native callbacks enqueue value events and accumulate the next input snapshot. Live resize may call the application synchronously. |
| [Canvas](../src/canvas.cpp) | Converts logical points, validates frame state and records commands in order, capturing the current clip and transform. |
| [Text](../src/text.cpp) | Shapes and caches glyphs by pixel size. CoreText supplies glyphs; atlas uploads publish new entries only on success. |
| [Submission](../src/vulkan/context.cpp) | Acquires a swapchain image, executes the recorded commands and copies the linear canvas into the presentation image. Each window has frame slots and a swapchain. |
| [Shared images](../src/vulkan/resources.cpp) | The device group owns pipelines and upload resources. Submitted work retains sampled images until GPU completion. |

The [swapchain](../src/vulkan/swapchain.cpp) tracks whether a partial redraw can preserve previous contents. The [frame scheduler](../src/vulkan/frame.cpp) keeps batched geometry and sampled textures alive until the slot is recycled. The [upload context](../src/vulkan/upload.cpp) stages texture and atlas updates and tracks layout transitions. Public ownership and failure behavior are specified in the [API contracts](API.md).

## 中文

[English](#implementation-map) · 中文

从公开调用追踪到绘制实现：矩形经过 `Canvas::DrawRect` 和矩形命令录制，在调用方提交时进入 `VulkanContext::SubmitFrame`。文字在这条路径之前还有字形准备步骤；像素读回则发生在呈现之后。

| 源码入口 | 职责 |
| --- | --- |
| [事件循环](../src/application.cpp) | 运行时登记窗口、派发原生事件，先为所有窗口发布输入快照，再报告延迟异常。 |
| [窗口](../src/window.cpp) | 持有 GLFW 窗口及其绘制、事件状态，在绘制前同步原生可绘制尺寸与缩放。 |
| [输入](../src/input.cpp) | 原生回调写入事件队列并累积下一轮快照。实时缩放期间可同步调用应用回调。 |
| [画布](../src/canvas.cpp) | 换算逻辑点、检查帧状态并依次记录命令，将当前裁剪区和变换应用于图元。 |
| [文字](../src/text.cpp) | 按像素字号排版并缓存字形。CoreText 提供字形，图集上传成功后才发布新条目。 |
| [提交](../src/vulkan/context.cpp) | 获取交换链图像、执行录制的命令，将线性画布复制到呈现图像。窗口分别持有帧槽与交换链。 |
| [共享图像](../src/vulkan/resources.cpp) | 共享设备持有管线和上传资源。已提交的工作会保活采样图像，直至 GPU 完成。 |

[交换链](../src/vulkan/swapchain.cpp)记录局部重绘是否还能保留此前内容。[帧调度器](../src/vulkan/frame.cpp)保活批次几何数据和采样纹理，直至相应帧槽回收。[上传上下文](../src/vulkan/upload.cpp)暂存纹理、图集更新并跟踪图像布局转换。公开资源寿命与错误行为见[接口约定](API.md#中文)。
