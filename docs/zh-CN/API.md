# vk_window_lib API

[English](../en/API.md) · 中文 · [示例目录](examples/README.md)

[第一个窗口](#第一个窗口) · [需求索引](#需求索引) · [按目标修改示例](#按目标修改示例) · [构建与链接](../../README.zh-CN.md#安装与链接)

## 第一个窗口

这个示例让蓝色圆点跟随鼠标。保存为 `main.cpp`，按[安装与链接](../../README.zh-CN.md#安装与链接)中的步骤构建。

```cpp
#include <functional>
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application 负责所有窗口的事件循环。每个 Window 都有自己的输入对象 Input 和画布 Canvas。
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Run 在每轮回调前处理系统事件。回调返回 true 继续循环，返回 false 退出。
    app.Run([&] {
        // Input 提供事件队列和本轮输入状态的快照。
        vk_window_lib::Input& input = window.GetInput();

        // 每个 Event 描述一次输入或窗口变化。队列为空时，NextEvent 返回空的 optional，结束这层循环。
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // 从快照中读取鼠标位置。Point 的 x、y 与绘制坐标一样，都从窗口内容区左上角起算，单位为逻辑点。
        const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition();

        // draw 按引用捕获鼠标坐标 pointer，返回类型为 void。Render 提供的 Frame 只在这次回调中有效。
        // DrawCircle 在当前帧中记录绘制命令，以 pointer 为圆心，画一个半径为 10 个逻辑点的蓝色圆。
        const std::function<void(vk_window_lib::Frame&)> draw = [&pointer](vk_window_lib::Frame& frame) {
            frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
        };

        // GetCanvas 返回窗口持有的画布。Render 在开始绘制后调用 draw，回调结束后尝试提交整帧。
        // FrameResult 表示这次绘制的结果。窗口最小化时，Render 可能跳过 draw，直接返回 Retry。
        const vk_window_lib::FrameResult result = window.GetCanvas().Render(draw);

        // Submitted 表示提交成功，画面可能稍后才显示。此时等待下一个事件即可。
        if (result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

        // 否则最多等待 1/60 秒（约 16.67 毫秒）再重试。有事件时 WaitEvents 会提前返回。
        else app.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

## 需求索引

从[第一个窗口](#第一个窗口)开始，点击具体操作查看改法。

[应用与计时](#应用与计时) · [窗口与显示器](#窗口与显示器) · [输入与设备](#输入与设备) · [帧与绘制](#帧与绘制) · [字体与排版](#字体与排版) · [图像与图形资源](#图像与图形资源) · [着色器与特效](#着色器与特效) · [声音与音乐](#声音与音乐) · [构建与故障处理](#构建与故障处理)

### 应用与计时

- **对象与线程**　[独立创建应用或窗口，管理对象寿命](#对象寿命与线程)
- **事件循环**　[接入已有主循环](#运行事件循环) · [测量两次更新的时间间隔](#测量时间间隔) · [鼠标静止时持续播放动画](#鼠标静止时也让圆点动起来)

### 窗口与显示器

- **创建普通窗口**　[使用默认设置](#创建普通窗口) · [设置初始标题与尺寸](#设置初始标题与尺寸) · [窗口选项与默认值](#窗口选项与默认值)
- **创建特殊窗口**
  - **外观与交互**　[无边框窗口](#无边框窗口) · [自定义标题栏窗口](#自定义标题栏窗口) · [原生玻璃窗口](#原生玻璃窗口) · [透明覆盖层](#透明覆盖层)
  - **尺寸与位置**　[固定尺寸窗口](#固定尺寸窗口) · [第二台显示器上的窗口](#第二台显示器上的窗口)
  - **启动状态**　[最大化窗口](#最大化窗口) · [全屏窗口](#全屏窗口) · [隐藏窗口](#隐藏窗口)
- **调整窗口布局**　[位置、尺寸与缩放](#位置尺寸与缩放) · [尺寸限制与实时调整](#尺寸限制与实时调整) · [标题与拖动区域](#标题与拖动区域)
- **管理显示器**　[枚举显示器](#枚举显示器) · [选择显示器与切换全屏](#选择显示器与切换全屏)
- **控制窗口状态**　[显示与焦点](#显示与焦点) · [最小化、最大化与还原](#最小化最大化与还原)
- **管理窗口交互**　[置顶且不抢焦点](#置顶且不抢焦点) · [运行时切换置顶与点击穿透](#运行时切换置顶与点击穿透) · [让透明窗口接收鼠标输入](#让透明窗口接收鼠标输入)
- **设置窗口背景**　[窗口透明度与背景色](#窗口透明度与背景色) · [查询背景效果支持范围](#查询背景效果支持范围) · [设置原生背景效果](#设置原生背景效果)
- **调用原生接口**　[获取原生窗口句柄](#获取原生窗口句柄)
- **关闭与销毁**　[请求关闭窗口](#请求关闭窗口) · [销毁窗口](#销毁窗口)

### 输入与设备

- **事件队列**　[设置容量并统计丢弃事件](#读取事件队列) · [读取拖入的文件路径](#事件类型与字段)
- **键盘和鼠标**　[区分按下、按住与松开](#键盘与鼠标按键) · [按 Esc 退出，按住鼠标绘制](#按-esc-退出按住鼠标才绘制)
- **指针与滚轮**　[检测指针离开窗口](#读取输入快照) · [即时查询指针位置](#即时查询指针) · [用滚轮移动圆点](#指针与滚动) · [更换、隐藏或锁定光标](#设置光标形状与模式)
- **文字与剪贴板**　[读取输入的文字](#读取已提交文字) · [实现复制与粘贴](#读写剪贴板文字)
- **输入设备**　[查询输入能力](#查询输入能力) · [识别多点触控和手势](#跟踪触点与手势) · [读取手柄摇杆与按键](#手柄输入)

### 帧与绘制

- **帧提交**　[关闭垂直同步](#关闭垂直同步) · [提交完整帧](#用-render-提交一帧) · [清除指定区域或取消帧](#帧尺寸区域清除与取消) · [处理提交结果与重试](#处理帧返回值)
- **重绘与读回**　[设置背景色与重绘区域](#设置背景色或局部重绘) · [只重绘圆点移动的范围](#局部重绘) · [保存窗口截图](#读回窗口像素) · [查看绘制与呈现计数](#查询绘制与呈现计数)
- **坐标换算**　[区分逻辑区域与像素区域](#点矩形与像素坐标) · [将指针映射到局部坐标](#仿射变换) · [换算世界与屏幕坐标](#世界与屏幕坐标)
- **命中判断**　[判断图形相交](#判断图形相交) · [悬停时改变圆点颜色](#改变圆点颜色响应鼠标悬停)
- **图形与曲线**　[绘制基本图形与轮廓](#绘制图形与轮廓) · [绘制三角网格](#三角网格) · [绘制贝塞尔曲线](#绘制三次贝塞尔曲线) · [计算曲线上的点](#计算贝塞尔曲线上的点)
- **颜色与混合**　[定义颜色与使用调色板](#颜色与调色板) · [为单个图形设置混合模式](#混合模式)
- **变换与裁剪**　[保存与恢复局部变换](#变换栈) · [把圆环限制在面板内](#绘制圆环并限制显示区域) · [嵌套裁剪区域](#裁剪矩形)

### 字体与排版

- **字体设置**　[配置默认字体和图集](#配置默认字体) · [加载与共享字体](#加载与共享字体) · [选择字体与字号](#选择字体与字号)
- **字形与排版**　[缓存和移除字形](#缓存与移除字形) · [绘制 UTF-8 标签](#在圆点旁绘制-utf-8-文字) · [测量文字并垂直居中](#用-measuretext-测量文字) · [多行居中并调整行距](#绘制已缓存的文字)

### 图像与图形资源

- **图像处理**　[加载并显示图片](#加载图片并显示在圆点下方) · [从内存解码](#加载与解码图像) · [后台解码并上传](#后台解码图像) · [裁切、缩放并导出 PNG](#裁切缩放与保存-png)
- **设备共享**　[打开共享设备的预览窗口](#打开共享图形设备的预览窗口) · [更换窗口时保留设备](#取得与共享设备) · [检查资源归属与可读状态](#检查资源归属与采样条件) · [统计上传开销](#查询上传计数)
- **纹理更新**　[上传 RGBA8 像素并生成多级纹理](#创建与上传纹理) · [局部更新纹理](#更新纹理像素) · [保留只读纹理视图](#使用纹理视图)
- **纹理绘制**　[裁切、旋转和采样纹理](#纹理采样) · [绘制九宫格面板](#九宫格面板)
- **离屏纹理**　[缓存静态背景并导出 PNG](#缓存静态背景或导出-png) · [一次绘制，多次复用](#rendertexture-离屏绘制目标) · [读回纹理或视图的像素](#读回纹理与视图的像素)

### 着色器与特效

- **着色器设置**　[编译或加载着色器](#编译与加载着色器) · [选择入口格式](#选择着色器格式) · [传入参数和纹理](#设置参数与输入纹理)
- **着色器绘制**　[绘制 GLSL 渐变](#用-glsl-绘制渐变背景) · [混合两张纹理](#用着色器绘制) · [使用 raylib 或 Shadertoy 特效](#使用-raylib-或-shadertoy-特效) · [自定义顶点和片段处理](#编写原生画布着色器)

### 声音与音乐

- **音效与混音**　[点击时播放音效](#鼠标点击时播放音效) · [混合音乐与音效](#加载与混音)
- **播放控制**　[暂停、跳转与停止](#控制播放)

### 构建与故障处理

- **构建与版本**　[选择 macOS 的 Vulkan 链接方式](#平台依赖) · [检查最低版本](#查询库版本) · [在标题栏显示版本号](#在标题栏显示库版本)
- **异常处理**　[报告启动与绘制错误](#报告启动和绘制错误) · [处理无效参数](#识别库异常) · [图片加载失败时继续运行](#区分具体错误类型)
- **诊断与恢复**　[记录诊断与原生错误码](#读取诊断与原生错误码) · [设备丢失后重建资源](#设备丢失后恢复)

## 按目标修改示例

在主线程上，`Application` 和 `Window` 可以独立创建，二者共享底层运行环境。这里由 `main` 调用一次 `app.Run`。每轮 `Run` 先调用 `PumpEvents()`，再检查外层回调的返回值。返回 `true` 时进入下一轮，返回 `false` 时 `Run` 结束，控制权交回 `main`。内层的 `draw` 由 `Render` 调用，只负责记录绘制命令。

组合多个功能时，保留一个事件循环，把各处需要的变量合并到 `draw` 的捕获列表里。

需要跨帧复用的资源在 `app.Run` 前创建。每轮循环读取输入并更新状态。在 `draw` 内记录绘制命令，离开 `Render` 后检查 `FrameResult` 并等待事件。下文表格中的签名省略所属类型和 `vk_window_lib` 命名空间。

每个小节都从[第一个窗口](#第一个窗口)独立修改，另有说明时按指定示例操作。标为“构造窗口前”的片段需要把 `vk_window_lib::Window window;` 替换为下面的写法，并将选项插在两行之间。文件路径相对于程序工作目录。需要额外头文件时，将标准库头文件放在项目头文件之前。

```cpp
vk_window_lib::Window::Options options;
vk_window_lib::Window window(options);
```

## 应用与事件循环

### 鼠标静止时也让圆点动起来

圆点的半径随时间在 6 到 14 个逻辑点之间变化。在 `<functional>` 前加上 `#include <cmath>`。在声明 `pointer` 的下一行，根据应用时钟计算半径。

```cpp
const float radius = 10.0f + 4.0f * static_cast<float>(std::sin(vk_window_lib::Application::Now() * 3.0));
```

将捕获列表改为 `[&pointer, radius]`，把 `DrawCircle` 的半径 `10` 换成 `radius`。用下面这一行替换末尾包含两次 `WaitEvents` 的整个 `if` / `else` 分支，保留 `return true;`。

```cpp
app.WaitEvents(1.0 / 60.0);
```

即使没有输入，约 16.67 毫秒后循环也能再次运行。事件可提前唤醒循环，绘制本身也需要时间，因此这不会锁定 60 FPS。用实际时间计算半径，动画速度就不依赖重绘次数。[动态着色器示例](examples/gradient.md)

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

`Application` 管理事件循环，提供时钟、显示器与剪贴板接口，还会为所有窗口发布[手柄快照](#手柄输入)。

[application.hpp](../../include/vk_window_lib/application.hpp)

### 对象寿命与线程

**修改示例**　只查询显示器时，main 中只需创建应用。只做离屏绘制时，[隐藏窗口](#隐藏窗口)也能自行取得运行环境。

替换 main 的函数体

```cpp
vk_window_lib::Application app;
if (!app.GetPrimaryDisplay()) return 1;

return 0;
```

**接口与约束**

`Application` 和 `Window` 都在主线程上创建、使用和销毁，均不可复制或移动。工作线程也能调用 `Application::Wake`。原生回调触发关闭请求时，请等事件分发返回后再销毁窗口。

| 对象关系 | 说明 |
| --- | --- |
| `Application` / `Window` | 两者都持有共享原生运行环境。`Window` 可以独立取得该环境。`Application::PumpEvents()` 处理所有已注册窗口的事件并发布输入快照。最后一个持有者释放后，运行环境关闭。 |
| `Window` → `Canvas`, `Input` | 窗口拥有这两个对象，`GetCanvas()` 和 `GetInput()` 返回的引用随窗口销毁而失效。每个窗口分别持有事件队列、绘制目标和默认字体的字形缓存。 |
| `Canvas::Render` → `Frame&` | 回调在一次录制期间借用该帧，所属窗口和画布的寿命覆盖整个回调。 |
| `Window` → `GraphicsDevice` → GPU 资源 | 上传纹理、渲染纹理、采样视图、着色器和字体句柄都持有创建设备，可通过 `GetDevice()` 取得。将设备传入另一窗口的选项，即可跨窗口复用这些资源。 |

| `Application` 成员 | 说明 |
| --- | --- |
| `Application()` | 在主线程取得运行环境，必要时初始化。 |
| `~Application()` | 释放运行环境引用。在其他线程或原生事件分发期间销毁会终止进程。 |

### 运行事件循环

**修改示例**　已有主循环时，用这段循环替换整个 Run 调用。所有窗口每轮共用一次事件分发。后台线程发布数据后可调用 `vk_window_lib::Application::Wake();` 唤醒等待中的主线程。

替换整个 app.Run 调用

```cpp
while (true)
{
    app.PumpEvents();
    vk_window_lib::Input& input = window.GetInput();
    while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
    {
        if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return 0;
    }

    const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition();
    const vk_window_lib::FrameResult result = window.GetCanvas().Render([pointer](vk_window_lib::Frame& frame) {
        frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
    });

    if (result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

    else app.WaitEvents(1.0 / 60.0);
}
```

**接口与约束**

`Application::Run` 每轮先调用 `PumpEvents()`。自写主循环时，每轮自行调用一次 `PumpEvents()`。关闭最后一个窗口不会自动结束 `Run`，要退出循环需让回调返回 `false`。

| `Application` 成员 | 说明 |
| --- | --- |
| `void Run(const std::function<bool()>& frame)` | 每次 `PumpEvents()` 返回后，在主线程调用循环回调。由回调决定何时返回 false 结束循环。空回调会抛出 `ArgumentError`。所有窗口共用一次循环回调。绘制、跳过重绘或提交另一个窗口后，仍可读取同一份输入快照，直到下一次 `PumpEvents()`。 |
| `void PumpEvents()` | 轮询原生事件、采样手柄、发布各窗口快照并同步绘制尺寸。回调失败时，仍会尝试为所有窗口发布快照，再抛出首个异常。在原生事件分发或 `Render` 回调期间调用会抛出 `StateError`。 |
| `void WaitEvents() const` | 阻塞等待原生事件。在事件分发之外调用，之后由 `PumpEvents()` 发布快照。 |
| `void WaitEvents(double seconds) const` | 最多等待 `seconds` 秒，收到原生事件或唤醒通知可提前返回。超时值必须是有限正数，否则抛出 `ArgumentError`。随后用 `PumpEvents()` 发布输入。 |
| `static void Wake() noexcept` | 静态方法，向仍在运行的事件循环发送唤醒事件，可从工作线程调用且不抛异常。 |

在绘制回调之间分发或等待事件。在 `Render` 回调内进行这两项操作都会抛出 `StateError`，即使刚调用过 `frame.Cancel()`。等待期间原生事件可以进入队列，随后再分发一次才会发布下一份输入快照。

### 测量时间间隔

**修改示例**　测量两轮更新之间的时间，包含等待时间。用经过的秒数计算位移。持续动画还需采用本章动画示例的限时等待。

补充头文件 `<string>`

`app.Run` 前

```cpp
double previous = vk_window_lib::Application::Now();
```

读完事件后、声明 pointer 前

```cpp
const double now = vk_window_lib::Application::Now();
const double elapsed = now - previous;
previous = now;
window.SetTitle(std::to_string(elapsed) + " s");
```

**接口与约束**

计算两帧之间的秒数时，用本帧的 `Application::Now()` 读数减去上一帧的读数。

| `Application` 成员 | 说明 |
| --- | --- |
| `static double Now()` | 在运行环境已初始化时读取 GLFW 时钟，单位为秒。两次读数之差为经过的时间。初始化前调用会抛出 `WindowError`。 |

### 读写剪贴板文字

**修改示例**　用 Ctrl+C 或 Command+C 复制标签，用 Ctrl+V 或 Command+V 将剪贴板文字粘贴到标题栏。忽略系统按键重复。

补充头文件 `<string>`

while 内，检查关闭请求后

```cpp
if (event->type == vk_window_lib::Input::Event::Type::KeyPress && !event->repeat && (event->control || event->super))
{
    if (event->key == vk_window_lib::Input::Key::C) app.SetClipboardText("Pointer");

    if (event->key == vk_window_lib::Input::Key::V)
    {
        const std::optional<std::string> text = app.GetClipboardText();

        if (text) window.SetTitle(*text);
    }
}
```

**接口与约束**

处理粘贴命令时，在主线程通过 `Application` 读取剪贴板。空字符串表示剪贴板提供的文字长度为零。剪贴板没有文字时则得到空可选值。

| `Application` 成员 | 说明 |
| --- | --- |
| `std::optional<std::string> GetClipboardText() const` | 剪贴板有文字时返回一份独立的 UTF-8 字符串。 |
| `void SetClipboardText(std::string_view text) const` | 将 UTF-8 文字写入系统剪贴板。编码无效或包含 NUL 时抛出 `ArgumentError`。 |

原生剪贴板操作失败时抛出 `WindowError`。

## 窗口管理

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

[`GetCanvas()`](#帧提交与重绘) · [`GetInput()`](#输入) · [`GetDevice()`](#取得与共享设备) · [window.hpp](../../include/vk_window_lib/window.hpp)

### 创建普通窗口

在 `main` 中声明 `vk_window_lib::Window window;` 即可按默认设置打开窗口。需要自定义标题或尺寸时，先填写 `Window::Options`，再将它传给构造函数。

#### 设置初始标题与尺寸

**创建 960 × 540 的窗口。** 用下面的代码替换 `vk_window_lib::Window window;`。其他初始选项也要写在构造窗口之前。

```cpp
vk_window_lib::Window::Options options;
options.title = "Pointer preview";
options.width = 960;
options.height = 540;
vk_window_lib::Window window(options);
```

**接口与约束**

每个窗口拥有自己的画布和输入对象，借用的引用只在窗口存活期间有效。多个窗口可以共享图形设备。

| `Window` 成员 | 说明 |
| --- | --- |
| `Window()` | 使用默认 `Options` 创建窗口。 |
| `explicit Window(const Options& options)` | 验证选项并创建原生窗口和绘制资源。无效选项抛出 `UsageError` 的派生异常。 |
| `Canvas& GetCanvas() noexcept`<br>`const Canvas& GetCanvas() const noexcept` | 借用窗口的绘制接口。const 重载返回 `const Canvas&`。 |
| `Input& GetInput() noexcept`<br>`const Input& GetInput() const noexcept` | 借用窗口的输入接口。const 重载返回 `const Input&`。 |
| `GraphicsDevice GetDevice() const` | 返回共享的图形设备句柄。该设备管理此窗口使用的 GPU 资源。 |
| `void* GetNativeHandle() const` | 以 `void*` 返回借用的原生句柄，macOS 为 `NSWindow*`，Windows 为 `HWND`，其有效期受窗口生命周期限制。 |
| `Color GetDefaultBackground() const` | 返回下一帧未指定背景色时将使用的窗口清屏色。 |

下文的“空闲”指该窗口的 `Render` 回调已经返回，调用 `Cancel()` 后仍需等回调结束。“窗口模式”指未处于全屏状态。违反这两项调用条件会抛出 `StateError`。

#### 窗口选项与默认值

在 `Window::Options` 中填写需要修改的字段，再传给窗口构造函数。其余字段沿用下表中的默认值。

| `Window::Options` 字段与默认值 | 说明 |
| --- | --- |
| `int width = 800`, `int height = 450` | 初始内容区尺寸，以逻辑点计。两者都须为正数且满足 `size_limits`。 |
| `std::string title = "VK Window Lib Demo"` | 初始系统标题，不得包含 NUL。 |
| `std::optional<Point> position = std::nullopt` | 可选的内容区左上角屏幕逻辑坐标。设置时分量须有限且可用整数表示，并向零截断。空值由系统决定位置。 |
| `SizeLimits size_limits{}` | 交互式和程序化调整尺寸时的限制。 |
| `bool resizable = true` | 允许从窗口边缘拖动调整尺寸。 |
| `bool allow_fullscreen = true` | 允许通过程序及支持该操作的系统窗口按钮进入全屏。 |
| `bool mouse_passthrough = false` | 启用后，指针输入传给下方窗口。 |
| `bool visible = true` | 资源和样式就绪后显示窗口。 |
| `bool focus_on_show = true` | 构造时显示窗口是否请求激活。若设置 `visible = false`，之后由 `Show()` 或 `ShowWithoutActivating()` 决定是否请求激活。 |
| `bool floating = false` | 启用后，窗口位于普通窗口上方。 |
| `bool maximized = false` | 启用后以最大化状态启动，要求 `resizable` 为 true。 |
| `bool decorated = true` | 启用系统标题栏与边框。 |
| `bool title_visible = true` | 控制有装饰窗口的标题文字是否可见。隐藏文字仍会保留系统标题。 |
| `bool titlebar_transparent = false` | 使有系统装饰的窗口使用透明的标题栏背景。 |
| `bool window_controls_visible = true` | 在有系统装饰的窗口中显示系统窗口按钮。 |
| `bool full_size_content = false` | 将内容延伸到标题栏。要求 `decorated = true`。 |
| `Rect titlebar_region{}` | 自定义标题栏的初始命中区域，使用内容区坐标。坐标及边界须有限。任一边长为零时禁用，为负时抛出 `ArgumentError`。 |
| `bool shadow = true` | 启用系统窗口外阴影。 |
| `bool transparent = false` | 允许透过帧缓冲中的透明像素看到内容区后方。 |
| `Backdrop backdrop{}` | 初始原生背景配置，默认材质为 `None`。使用其他材质须显式设置 `transparent = true`，否则构造函数抛出 `ArgumentError`。 |
| `bool vsync = true` | DirectComposition 在启用时使用 DXGI 同步间隔 1，关闭时使用 0。Vulkan 窗口表面在启用时使用 FIFO，关闭时优先使用即时呈现，必要时回退到 FIFO。 |
| `Canvas::Font font{}` | 指定窗口默认字体。路径留空时使用系统界面字体。 |
| `GraphicsDevice device{}` | 传入其他窗口的设备即可共享资源。空句柄表示自动选择。显式传入不可用设备时抛出 `DeviceUnavailableError`。 |
| `std::size_t event_queue_capacity = 4096` | 此窗口可保存的待处理事件上限，须为正数，默认容纳 4096 条。 |

有关 `Window::Options::font` 的字段和默认值，请参阅[配置默认字体](#配置默认字体)。

### 创建特殊窗口

以下九种改法分别从[第一个窗口](#第一个窗口)开始。除覆盖层和隐藏窗口外，直接用对应代码替换 `vk_window_lib::Window window;`。

#### 无边框窗口

移除标题栏、系统按钮和阴影，保留鼠标和键盘输入。

```cpp
vk_window_lib::Window::Options options;
options.decorated = false;
options.shadow = false;
vk_window_lib::Window window(options);
```

在 `GetInput()` 之后、`while` 之前加上 Esc 关闭操作。

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::Escape).pressed) window.RequestClose();
```

#### 自定义标题栏窗口

保留系统按钮，让画面延伸至标题栏。从左侧第 100 个逻辑点开始，留出 400 × 32 的拖动区域。窗口大小变化时可[更新拖动区域](#标题与拖动区域)。

```cpp
vk_window_lib::Window::Options options;
options.full_size_content = true;
options.title_visible = false;
options.titlebar_transparent = true;
options.titlebar_region = {100, 0, 400, 32};
vk_window_lib::Window window(options);
```

#### 原生玻璃窗口

启用透明背景并请求系统玻璃材质。保留默认透明清屏色，避免遮住材质。实际效果取决于[平台支持](#查询背景效果支持范围)。

```cpp
vk_window_lib::Window::Options options;
options.transparent = true;
#if defined(_WIN32)
options.backdrop.material = vk_window_lib::Window::Backdrop::Material::Acrylic;
#elif defined(__APPLE__)
options.backdrop.material = vk_window_lib::Window::Backdrop::Material::LiquidGlass;
#endif
vk_window_lib::Window window(options);
```

#### 透明覆盖层

保留主窗口，在 `app.Run` 前加上第二个窗口。它在普通窗口上方显示一个固定的蓝点，点击传给下方窗口。关闭主窗口即可一同退出。

```cpp
vk_window_lib::Window::Options options;
options.decorated = false;
options.shadow = false;
options.transparent = true;
options.floating = true;
options.focus_on_show = false;
options.mouse_passthrough = true;
vk_window_lib::Window overlay(options);
```

在原有 `Render(draw)` 之后、等待事件之前绘制覆盖层。若任一窗口需要重试，限时等待后再画。

```cpp
const vk_window_lib::FrameResult overlay_result = overlay.GetCanvas().Render([](vk_window_lib::Frame& frame) {
    frame.DrawCircle({80, 60}, 10, vk_window_lib::color_blue);
});
```

将原有的 `if` / `else` 等待分支替换为以下代码，保留 `return true;`。

```cpp
if (result == vk_window_lib::FrameResult::Submitted && overlay_result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

else app.WaitEvents(1.0 / 60.0);
```

#### 固定尺寸窗口

将内容区固定为 640 × 360 个逻辑点。禁止拖动边缘和进入全屏，并将最小、最大尺寸设为一致。若只需禁止用户拖动边缘，设置 `options.resizable = false;` 即可。

```cpp
vk_window_lib::Window::Options options;
options.width = 640;
options.height = 360;
options.resizable = false;
options.allow_fullscreen = false;
options.size_limits.minimum = vk_window_lib::Window::SizeLimits::Extent{640, 360};
options.size_limits.maximum = vk_window_lib::Window::SizeLimits::Extent{640, 360};
vk_window_lib::Window window(options);
```

#### 第二台显示器上的窗口

先隐藏窗口，移到第二块屏幕的可用区域中央后再显示，保持窗口模式。只有一块屏幕时直接显示。

```cpp
vk_window_lib::Window window(vk_window_lib::Window::Options{.visible = false});

if (app.GetDisplays().size() > 1) window.SetDisplay(1);

window.Show();
```

#### 最大化窗口

保留默认的 `resizable = true`，启动时最大化。用户可以通过系统按钮还原窗口。

```cpp
vk_window_lib::Window::Options options;
options.maximized = true;
vk_window_lib::Window window(options);
```

#### 全屏窗口

构造后先选屏，再进入全屏。没有第二块屏幕时使用当前屏幕。需要随时退出全屏时，加入 [F11 切换](#选择显示器与切换全屏)。

```cpp
vk_window_lib::Window window;

if (app.GetDisplays().size() > 1) window.SetDisplay(1);

window.SetFullscreen(true);
```

#### 隐藏窗口

替换整个 `main` 函数体。窗口只提供设备和画布，圆点画到离屏纹理上。[导出 PNG](examples/readback.md) 后程序直接退出，工作目录中已有的 `layer.png` 会被覆盖。

```cpp
vk_window_lib::Window window(vk_window_lib::Window::Options{.visible = false});
vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
const float side = 256.0f / window.GetDisplayScale();
const vk_window_lib::FrameResult painted = window.GetCanvas().Render(layer, [side](vk_window_lib::Frame& frame) {
    frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_blue);
});

if (painted != vk_window_lib::FrameResult::Submitted) return 1;

layer.ReadPixels().SavePng("layer.png");
return 0;
```

### 位置、尺寸与缩放

**修改示例**　按逻辑点移动窗口并调整内容区，随后同时读取实际位置、逻辑尺寸、帧缓冲像素尺寸和缩放比例。

补充头文件 `<cstdio>`

`app.Run` 前

```cpp
window.Move(80, 60);
window.Resize(960, 540);
const vk_window_lib::Point origin = window.GetPosition();
const vk_window_lib::Size size = window.GetSize();
const vk_window_lib::PixelSize pixels = window.GetFramebufferSize();
std::printf("%.0f,%.0f  %.0fx%.0f  %dx%d  %.2fx\n", origin.x, origin.y, size.width, size.height,
            pixels.width, pixels.height, window.GetDisplayScale());
```

**接口与约束**

`Move` 设置内容区左上角在屏幕上的位置，`Resize` 按逻辑点设置内容区宽高。要取得物理像素尺寸，调用 `GetFramebufferSize()`。

| `Window` 成员 | 说明 |
| --- | --- |
| `void Move(int x, int y)` | 在窗口模式下将内容区左上角移动到指定的整数屏幕逻辑坐标。 |
| `void Move(Point position)` | 使用整数范围内的有限屏幕逻辑坐标移动窗口，与 `Options::position` 一样向零截断。 |
| `Point GetPosition() const` | 返回内容区左上角的屏幕逻辑坐标。 |
| `void Resize(int width, int height)` | 在画布空闲且处于窗口模式时设置内容区逻辑尺寸。两个参数都须为正并满足当前限制。 |
| `void Resize(Size size)` | 将整数范围内的有限逻辑尺寸向零截断，再按同一规则检查结果为正数且符合尺寸限制。 |
| `Size GetSize() const` | 返回当前内容区逻辑尺寸。 |
| `PixelSize GetFramebufferSize() const` | 返回原生帧缓冲的物理像素尺寸。 |
| `float GetDisplayScale() const` | 返回当前将逻辑点转换成物理像素的原生缩放比。 |

在 Windows 上，客户区的缩放比为当前窗口 DPI 除以 96。例如，150% 缩放下的 800 个逻辑点对应 1200 个帧缓冲像素。整个虚拟桌面的屏幕坐标统一使用主显示器的缩放比，使 `Move`、`GetPosition` 和窗口移动通知采用连续的坐标系。Win32 窗口最大化后仍处于窗口模式，调用 `SetFullscreen(true)` 可进入全屏。

### 尺寸限制与实时调整

**修改示例**　拖动窗口边缘时同步更新画面，即使主循环正在等待也可绘制。暂时无法提交时由下一轮正常绘制重试。不再需要回调时调用 `window.SetLiveResizeCallback({});`。

补充头文件 `<string>`

`app.Run` 前

```cpp
window.SetResizable(true);
window.SetSizeLimits({.minimum = {vk_window_lib::Window::SizeLimits::Extent{480, 270}}, .maximum = {{1600, 900}}});
const vk_window_lib::Window::SizeLimits limits = window.GetSizeLimits();

if (limits.minimum) window.SetTitle("Minimum width " + std::to_string(limits.minimum->width));

window.SetLiveResizeCallback([&window] {
    const vk_window_lib::Point point = window.GetInput().QueryMousePositionNow();
    const vk_window_lib::FrameResult resized = window.GetCanvas().Render([point](vk_window_lib::Frame& frame) {
        frame.DrawCircle(point, 10, vk_window_lib::color_blue);
    });

    if (resized != vk_window_lib::FrameResult::Submitted) vk_window_lib::Application::Wake();
});
```

**接口与约束**

用 `SetSizeLimits` 限制内容区尺寸。需要在用户拖动窗口边缘时同步重绘，可用 `SetLiveResizeCallback` 注册回调。

| `Window` 成员 | 说明 |
| --- | --- |
| `void SetResizable(bool enabled)` | 在画布空闲且处于窗口模式时，设置能否拖动边缘调整尺寸。禁用时先还原已最大化的窗口。 |
| `bool IsResizable() const` | 返回是否可以拖动边缘调整窗口尺寸。 |
| `void SetSizeLimits(const SizeLimits& limits)` | 在画布空闲时验证并应用 `SizeLimits`。窗口模式下同时将当前尺寸约束到新范围内。 |
| `SizeLimits GetSizeLimits() const` | 返回当前配置的逻辑尺寸限制。 |
| `void SetLiveResizeCallback(std::function<void()> callback)` | 设置原生窗口交互式调整尺寸时同步执行的回调。传空函数可清除。在回调内用 `canvas.Render(draw)` 按新尺寸绘制。离开调整尺寸回调的异常由 `Application::PumpEvents()` 报告。替换正在运行的回调会影响后续事件。 |

| `Window::SizeLimits` 字段 | 说明 |
| --- | --- |
| `std::optional<Extent> minimum` | 可选的最小内容区尺寸，宽和高以整数逻辑点为单位。 |
| `std::optional<Extent> maximum` | 可选的最大内容区尺寸，单位相同。 |

| `Window::SizeLimits::Extent` 成员 | 说明 |
| --- | --- |
| `constexpr Extent(int w, int h) noexcept` | 把 `w`、`h` 分别存入 `int width` 和 `int height`。窗口在应用尺寸限制时校验数值。 |

每个可选的 `Window::SizeLimits::Extent` 都同时给出以逻辑点计的正整数宽和高。若同时设置上下限，最大宽和高须分别大于等于对应的最小值。无效限制抛出 `ArgumentError`。

传入空的尺寸限制可同时清除上下限。

示例 · [限制窗口尺寸](examples/size-limits.md)

### 标题与拖动区域

**修改示例**　从[自定义标题栏窗口](#自定义标题栏窗口)开始。每次调整大小时，在左右两侧各预留 100 个逻辑点，把中间区域设为可拖动。若要隐藏系统按钮，构造前设置 `options.window_controls_visible = false;` 并提供其他关闭方式。

补充头文件 `<algorithm>`

while 内，检查关闭请求后

```cpp
if (event->type == vk_window_lib::Input::Event::Type::Resized)
{
    vk_window_lib::Rect drag = window.GetTitlebarRegion();
    drag.w = std::max(0.0f, event->size.width - 200);
    window.SetTitlebarRegion(drag);
}
```

**接口与约束**

自绘标题栏时，把内容区中可拖动的矩形传给 `SetTitlebarRegion`。系统会处理这个区域内的窗口拖动和标题栏双击。

布局变化后需重新设置命中区域。

| `Window` 成员 | 说明 |
| --- | --- |
| `void SetTitle(std::string_view title)` | 复制并设置系统标题。包含 NUL 时抛出 `ArgumentError`。 |
| `void SetTitlebarRegion(Rect region)` | 设置自定义标题栏命中区，使用内容区逻辑坐标，用于原生拖动与标题栏双击操作。任一边长为零时禁用。边长为负或边界不是有限数时抛出 `ArgumentError`。 |
| `Rect GetTitlebarRegion() const` | 返回当前自定义标题栏命中区域。 |

### 枚举显示器

**修改示例**　用当前显示器名称作为窗口标题。显示器配置变化后重新取得列表。

补充头文件 `<cstddef>`、`<vector>`

`app.Run` 前

```cpp
const std::vector<vk_window_lib::Application::Display> displays = app.GetDisplays();
const std::size_t index = window.GetDisplayIndex();

if (index < displays.size()) window.SetTitle(displays[index].name);
```

**接口与约束**

要把窗口移到指定显示器，将该显示器在 `GetDisplays()` 返回列表中的索引传给 `Window::SetDisplay`。

| `Application` 成员 | 说明 |
| --- | --- |
| `std::optional<Application::Display> GetPrimaryDisplay() const` | 返回列表首项。没有显示器时返回 `std::nullopt`。原生查询失败时抛出 `WindowError`。 |
| `std::vector<Application::Display> GetDisplays() const` | 按主显示器在前的顺序返回独立的显示器列表。显示器接入或断开后，先刷新列表再使用索引。 |

| `Application::Display` 字段与默认值 | 说明 |
| --- | --- |
| `std::string name` | 显示器的 UTF-8 名称。 |
| `Rect bounds` | 整个显示器在桌面逻辑坐标系内的矩形。 |
| `Rect work_area` | 同一坐标系内的可用桌面区域。`Window::SetDisplay` 在此区域内居中窗口。 |
| `Point scale` | 水平、垂直方向的内容缩放比。 |
| `std::optional<int> refresh_rate{}` | 当前刷新率，单位为赫兹。未知时为空。 |

### 选择显示器与切换全屏

**修改示例**　按 F11 在当前屏幕切换全屏。要在另一块屏幕上切换全屏，请先按[第二台显示器上的窗口](#第二台显示器上的窗口)配置。macOS 上需等切换动画结束后再操作。

读完事件后、声明 pointer 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F11).pressed) window.SetFullscreen(!window.IsFullscreen());
```

**接口与约束**

运行时只能在窗口模式下调用 `SetDisplay`。若已全屏，先退出全屏，等切换完成再移到目标屏幕。接入或断开显示器后，重新取得列表。

| `Window` 成员 | 说明 |
| --- | --- |
| `std::size_t GetDisplayIndex() const` | 返回与窗口内容区重叠面积最大的显示器索引。面积相同时取列表中靠前的一项。窗口完全位于所有显示器之外时取主显示器。列表为空时抛出 `WindowError`。 |
| `void SetDisplay(std::size_t index)` | 在画布空闲且处于窗口模式时，将窗口居中到所选显示器的可用区域。最小化的窗口会恢复，最大化的窗口会保留最大化状态。索引越界抛出 `ArgumentError`。 |
| `void SetFullscreen(bool enabled)` | 在画布空闲时，让窗口在当前显示器上全屏或回到窗口模式。`Options::allow_fullscreen` 为 false 时请求进入全屏会抛出 `StateError`。 |
| `bool IsFullscreen() const` | 查询窗口是否处于系统全屏模式。 |

Windows 使用当前显示模式，退出全屏时恢复窗口原先的位置和状态。macOS 通过系统动画切换到全屏空间。继续分发事件并用 `IsFullscreen()` 确认切换结果，再发起下一次切换、移动窗口或调整尺寸。

### 显示与焦点

**修改示例**　显示主窗口时不主动激活。主窗口取得焦点后，按 F4 显示或隐藏另一个面板，按 F5 将焦点交给可见的面板。关闭面板时只隐藏它，方便下次复用。

构造窗口前，设置 [`options` 的字段](#按目标修改示例)

```cpp
options.visible = false;
```

`app.Run` 前

```cpp
window.ShowWithoutActivating();

if (window.IsVisible() && !window.IsFocused()) window.RequestAttention();

vk_window_lib::Window::Options panelOptions;
panelOptions.visible = false;
vk_window_lib::Window panel(panelOptions);
```

读完事件后、声明 pointer 前

```cpp
const vk_window_lib::Input::Snapshot& keys = input.GetSnapshot();
if (keys.GetState(vk_window_lib::Input::Key::F4).pressed)
{
    if (panel.IsVisible()) panel.Hide();

    else panel.Show();
}

if (panel.IsVisible() && keys.GetState(vk_window_lib::Input::Key::F5).pressed) panel.Focus();

while (const std::optional<vk_window_lib::Input::Event> panelEvent = panel.GetInput().NextEvent())
{
    if (panelEvent->type == vk_window_lib::Input::Event::Type::CloseRequested) panel.Hide();
}
```

**接口与约束**

显示一个工具窗口但不想抢走键盘焦点时，可以调用 `ShowWithoutActivating()`。之后需要让这个窗口接收键盘输入，再调用 `Focus()`。

| `Window` 成员 | 说明 |
| --- | --- |
| `void Show()` | 在画布空闲时显示窗口并请求焦点。最小化窗口会先恢复。 |
| `void ShowWithoutActivating()` | 画布空闲时显示窗口，不请求焦点。若窗口已最小化，此调用不会主动还原窗口。 |
| `void Hide()` | 在画布空闲时隐藏窗口。 |
| `bool IsVisible() const` | 返回窗口是否已显示。 |
| `void Focus()` | 为可见窗口请求焦点。窗口隐藏时抛出 `StateError`。 |
| `bool IsFocused() const` | 返回窗口是否具有键盘焦点。 |
| `void RequestAttention()` | 向系统请求一次注意力提示。 |

### 最小化、最大化与还原

**修改示例**　按 F6 最小化，按 F7 在最大化和普通尺寸间切换。最小化后可通过系统界面或另一窗口还原。

读完事件后、声明 pointer 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F6).pressed) window.Minimize();

if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F7).pressed && !window.IsFullscreen())
{
    if (window.IsMaximized() || window.IsMinimized()) window.Restore();

    else if (window.IsResizable()) window.Maximize();
}
```

**接口与约束**

等绘制回调返回后再最小化、最大化或还原窗口。最大化还要求窗口处于窗口模式并允许调整尺寸。

| `Window` 成员 | 说明 |
| --- | --- |
| `void Minimize()` | 在画布空闲时最小化窗口。 |
| `bool IsMinimized() const` | 返回窗口是否最小化。 |
| `void Maximize()` | 在画布空闲、允许调整尺寸且未全屏时最大化窗口。条件不满足时抛出 `StateError`。 |
| `bool IsMaximized() const` | 返回窗口是否最大化。 |
| `void Restore()` | 在画布空闲时将窗口从最小化或最大化状态恢复。处于普通状态的隐藏窗口会保持隐藏。 |

### 窗口层级与鼠标穿透

#### 置顶且不抢焦点

在 `app.Run` 前创建面板。`floating` 让它保持置顶，`focus_on_show = false` 让焦点留在主窗口。

```cpp
vk_window_lib::Window::Options panelOptions;
panelOptions.title = "Overlay";
panelOptions.floating = true;
panelOptions.focus_on_show = false;
panelOptions.width = 240;
panelOptions.height = 120;
vk_window_lib::Window panel(panelOptions);
```

#### 运行时切换置顶与点击穿透

先创建上面的[置顶面板](#窗口层级与鼠标穿透)。在主窗口中按 F8 切换主窗口置顶，按 F10 切换面板的点击穿透。读完主窗口事件后，在声明 `pointer` 前插入以下代码。

```cpp
const vk_window_lib::Input::Snapshot& keys = input.GetSnapshot();

if (keys.GetState(vk_window_lib::Input::Key::F8).pressed) window.SetFloating(!window.IsFloating());

if (keys.GetState(vk_window_lib::Input::Key::F10).pressed) panel.SetMousePassthrough(!panel.IsMousePassthrough());

while (const std::optional<vk_window_lib::Input::Event> panelEvent = panel.GetInput().NextEvent())
{
    if (panelEvent->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
}
```

**接口与约束**

需要从启动时就让点击穿透时，参见[透明覆盖层](#透明覆盖层)。

| `Window` 成员 | 说明 |
| --- | --- |
| `void SetFloating(bool enabled)` | 在普通和浮动窗口层级间切换。 |
| `bool IsFloating() const` | 返回窗口是否位于浮动层级。 |
| `void SetMousePassthrough(bool enabled)` | 设置指针输入是否传给下方窗口。 |
| `bool IsMousePassthrough() const` | 返回指针输入是否穿透窗口。 |

### 让透明窗口接收鼠标输入

从[无边框窗口](#无边框窗口)开始，在构造窗口前加上 `options.transparent = true;`，保留默认的 `mouse_passthrough = false` 和 Esc 关闭操作。这样圆点仍能跟随鼠标，点击由当前窗口接收。需要让点击传给下方窗口时，改用[透明覆盖层](#透明覆盖层)。

### 窗口透明度与背景色

**修改示例**　启用透明窗口，保持原生材质关闭。以下请求使用窗口的默认背景。要显式指定透明清屏色，把 request.background 设为 `vk_window_lib::color_transparent`。覆盖整个窗口的不透明矩形会遮住桌面。

构造窗口前，设置 [`options` 的字段](#按目标修改示例)

```cpp
options.transparent = true;
```

替换 result 声明

```cpp
vk_window_lib::WindowFrameOptions request;
request.background = window.GetDefaultBackground();
const vk_window_lib::FrameResult result = window.GetCanvas().Render(request, draw);
```

**接口与约束**

首帧呈现前，普通窗口显示原生系统背景色。设置 `transparent = true` 时，原生背景为透明。

Windows 标题栏和默认背景跟随应用颜色模式。深色模式使用 `#202020`，浅色模式、高对比度或无法读取设置时使用 `COLOR_WINDOW`。主题变化会请求重绘。单帧显式指定的背景色优先。

要创建纯透明叠加窗口，设置 `transparent = true`，背景材质保留默认值 `None`。在 Windows 上，Vulkan 绘制画布，通过 `VK_KHR_external_memory_win32` 和 `VK_KHR_win32_keyed_mutex` 与同一显卡上的 Direct3D 11 共享 GPU 纹理。DirectComposition 按预乘 alpha 将 DXGI 交换链中的画面与桌面合成。即使 Vulkan 窗口表面只报告 `OPAQUE`，也可以使用这条路径。

如果创建窗口时无法使用原生合成，库会回退到 Vulkan 窗口表面。此时透明窗口要求表面支持 `PRE_MULTIPLIED` 或 `INHERIT`。缺少透明呈现能力时，会在创建窗口或获取绘制帧时抛出 `SurfaceError`。

### 查询背景效果支持范围

**修改示例**　从[原生玻璃窗口](#原生玻璃窗口)开始，只设置当前后端支持的参数。使用 Sidebar 等 AppKit 材质时，对 within_window、state 和 emphasized 做同样的检查。

`app.Run` 前

```cpp
const vk_window_lib::Window::BackdropSupport support = window.GetBackdropSupport();
vk_window_lib::Window::Backdrop backdrop = window.GetBackdrop();

if (support.corner_radius) backdrop.corner_radius = 16;

if (support.clear_glass) backdrop.clear_glass = true;

if (support.tint) backdrop.tint = vk_window_lib::color_blue_100;

if (support.interactive) backdrop.interactive = true;

window.SetBackdrop(backdrop);
```

**接口与约束**

`Window::BackdropSupport::effect` 表示选中的原生实现。各布尔值表示能否应用 `Backdrop` 中的同名字段，即使该字段当前设为假也可能受支持。辅助功能或电源设置可能使效果不可见。

| `Window` 成员 | 说明 |
| --- | --- |
| `BackdropSupport GetBackdropSupport() const` | 返回所选原生效果 `effect`，以及其余七个背景参数各自的支持标志。 |

| `Window::BackdropSupport::Effect` | 支持的字段（其余标志均为假） |
| --- | --- |
| `None` | 默认值。无材质，各项均不支持。 |
| `VisualEffect` | AppKit 支持 `within_window`、`state`、`emphasized`、`corner_radius`。 |
| `LiquidGlass` | 支持 `corner_radius`、`clear_glass`、`tint`。`interactive` 需要 macOS 27 或更高版本及相应 SDK。 |
| `Mica`, `MicaAlt`, `Acrylic` | 均由 Windows DWM 控制，七个支持标志均为假。 |

Windows 11 build 22621 及更新版本支持 `Mica`、`MicaAlt` 和 `Acrylic`。DWM 管理激活状态、遮罩形状、色调和交互。无法应用背景时抛出 `WindowError` 并保留之前的请求。

### 设置原生背景效果

**修改示例**　按 F9 开关原生材质。窗口的透明能力需要在构造前开启。

构造窗口前，设置 [`options` 的字段](#按目标修改示例)

```cpp
options.transparent = true;
```

读完事件后、声明 pointer 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F9).pressed)
{
    vk_window_lib::Window::Backdrop backdrop = window.GetBackdrop();

    using Material = vk_window_lib::Window::Backdrop::Material;
#if defined(_WIN32)
    constexpr auto material = Material::Acrylic;
#elif defined(__APPLE__)
    constexpr auto material = Material::LiquidGlass;
#endif
    backdrop.material = backdrop.material == Material::None ? material : Material::None;

    window.SetBackdrop(backdrop);
}
```

**接口与约束**

创建窗口时设置 `transparent = true`，内容后方才能显示原生材质。初始效果由 `Window::Options::backdrop` 指定，窗口创建后可调用以下接口修改。

| `Window` 成员 | 说明 |
| --- | --- |
| `void SetBackdrop(const Backdrop& options)` | 在画布空闲时更换效果。字段无效抛出 `ArgumentError`。在创建时未开启透明的窗口上启用材质抛出 `StateError`。原生调用失败时保留原请求。 |
| `Backdrop GetBackdrop() const` | 返回当前请求的背景配置。 |

| `Window::Backdrop` 字段与默认值 | 说明 |
| --- | --- |
| `Material material = Material::None` | 选择原生效果。 |
| `bool within_window = false` | 对 AppKit 视觉效果材质，true 在窗口内合成，false 在窗口背后合成。 |
| `State state = State::FollowsWindowActiveState` | 选择 AppKit 视觉效果材质的激活外观。 |
| `bool emphasized = false` | 为 AppKit 视觉效果材质启用强调外观。 |
| `float corner_radius = 0.0f` | 以逻辑点计的有限非负遮罩半径。零表示保持直角。原生效果最多应用 1024 个逻辑点，`GetBackdrop()` 返回请求的半径。 |
| `bool clear_glass = false` | 在支持 Liquid Glass 时使用更清透的样式。 |
| `std::optional<Color> tint = std::nullopt` | 可选的 Liquid Glass 着色，使用分量有限的 `Color`。 |
| `bool interactive = false` | 用支持该接口的 SDK 构建后，在 macOS 27 及更新版本上启用 Liquid Glass 交互反馈。 |

`Material` 只公开当前目标平台的材质。两个平台都可以用 `None` 关闭效果。

| 平台 | `Window::Backdrop::Material` | 说明 |
| --- | --- | --- |
| Windows | `Mica`, `MicaAlt`, `Acrylic` | 分别使用云母、替代云母和桌面亚克力。 |
| macOS | `LiquidGlass` | 在 macOS 上，用支持该接口的 SDK 构建后，26 及更新版本使用 `NSGlassEffectView`。其他 macOS 配置使用 `UnderWindowBackground`。 |
| macOS | `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | 分别使用系统标题栏、选区、菜单、弹出框和侧栏材质。 |
| macOS | `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | 分别使用系统页眉或页脚、附属面板、窗口背景和 HUD 材质。 |
| macOS | `FullScreenUI`, `ToolTip`, `ContentBackground` | 分别使用系统全屏界面、工具提示和内容区材质。 |
| macOS | `UnderWindowBackground`, `UnderPageBackground` | 分别使用系统窗口背景下方和文档页面下方的材质。 |
| 通用 | `Count` | 枚举范围标记，传入时抛出 `ArgumentError`。 |

| `Window::Backdrop::State` | 说明 |
| --- | --- |
| `FollowsWindowActiveState` | 跟随窗口激活状态。 |
| `Active` | 强制使用激活外观。 |
| `Inactive` | 强制使用未激活外观。 |
| `Count` | 枚举范围标记，传入时抛出 `ArgumentError`。 |

### 获取原生窗口句柄

**修改示例**　接入原生平台接口时，在窗口构造后借用句柄。不要自行释放，也不要在窗口销毁后继续使用。

补充头文件 `<cstdio>`

`app.Run` 前

```cpp
void* nativeWindow = window.GetNativeHandle();
std::printf("Native window %p\n", nativeWindow);
```

### 请求关闭窗口

**修改示例**　让 Esc 与系统关闭按钮共用关闭处理逻辑。在读取队列之前发出请求，本轮循环即可取出。

取得 input 后、进入 while 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::Escape).pressed) window.RequestClose();
```

**接口与约束**

在目标窗口的队列中处理 `CloseRequested`。关闭按钮只针对一个窗口，macOS 的“退出”（⌘Q）会向每个已打开的窗口请求关闭。由应用决定关闭哪些窗口以及是否结束循环。

| `Window` 成员 | 说明 |
| --- | --- |
| `void RequestClose()` | 请求关闭窗口并唤醒事件循环。若队尾已经是 `CloseRequested`，该事件代表这两次请求。调用方决定是否隐藏或销毁窗口。 |

### 销毁窗口

在[第一个窗口](#第一个窗口)中，回调收到 `CloseRequested` 后返回 `false`，使 `app.Run` 返回。随后 `main` 结束，局部变量 `window` 先于 `app` 析构。如果要保留窗口供下次使用，可以在处理关闭请求时调用 `window.Hide()` 并继续事件循环。

| `Window` 成员 | 说明 |
| --- | --- |
| `~Window()` | 先释放绘制资源，再销毁原生窗口。在自身绘制回调中、原生分发期间或其他线程销毁会终止进程。 |

## 输入

### 按 Esc 退出，按住鼠标才绘制

**按 Esc 退出。** 在 `while` 循环结束后、声明 `pointer` 之前插入以下代码。这样即使队列为空，也会检查按键状态。

```cpp
const vk_window_lib::Input::Snapshot& snapshot = input.GetSnapshot();

if (snapshot.GetState(vk_window_lib::Input::Key::Escape).pressed) return false;
```

**只在按住左键时绘制。** 保留上面的 `snapshot` 声明，将 `[&pointer]` 改为 `[&pointer, &snapshot]`，用下面的代码替换 `draw` 里的绘制语句。

```cpp
if (snapshot.GetState(vk_window_lib::Input::MouseButton::Left).down) frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
```

单次触发用 `.pressed`，持续按住用 `.down`。需要每次点击发生时的位置时，在 `while` 内处理 `MousePress`，读取 `event->position`。[完整示例](examples/pointer.md)

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

每个窗口都有事件队列和输入快照。处理点击、按键或关闭请求时，队列保留它们的先后顺序。要知道本轮循环中哪些键正按着，则可以直接查快照。

[application.hpp](../../include/vk_window_lib/application.hpp) · [input.hpp](../../include/vk_window_lib/input.hpp)

### 读取事件队列

**修改示例**　扩大事件队列并报告累计丢弃数量的变化。要复用事件对象，可声明 `vk_window_lib::Input::Event event;`，循环条件改为 `while (input.NextEvent(event))`，循环体改用点号访问字段。

补充头文件 `<cstddef>`、`<cstdio>`

构造窗口前，设置 [`options` 的字段](#按目标修改示例)

```cpp
options.event_queue_capacity = 8192;
```

`app.Run` 前

```cpp
std::size_t dropped = 0;
```

读完事件后、声明 pointer 前

```cpp
if (input.GetDroppedEventCount() != dropped)
{
    dropped = input.GetDroppedEventCount();
    std::printf("Dropped %zu events\n", dropped);
}
```

**接口与约束**

`Input` 从 `Window::GetInput()` 借用，不可复制或移动。原生回调会在 `Application::PumpEvents()`、`WaitEvents()` 或窗口操作期间将通知加入队列。`PumpEvents()` 为各窗口发布键盘、鼠标键、文字、指针相对位移和滚动快照。读取队列不消耗快照。

| `Input` 成员 | 说明 |
| --- | --- |
| `std::optional<Event> NextEvent()` | 取出并返回下一条事件，队列为空时返回空值。 |
| `bool NextEvent(Event& event)` | 取出下一条事件并写入输出参数。队列为空时返回 false，输出保持原值。 |
| `std::size_t GetDroppedEventCount() const noexcept` | 返回因容量不足而丢弃的事件总数。队满通常淘汰最旧事件。若队首为 `CloseRequested`，则丢弃新事件。 |

队列会先合并连续的同类事件，再检查容量。`PointerMove`、`Moved`、`Resized`、`FramebufferResized` 和 `ContentScaleChanged` 只保留最新值。连续的 `Refresh` 或连续的 `CloseRequested` 各保留一条。合并不增加丢弃计数。

### 事件类型与字段

**修改示例**　列出拖入窗口的所有文件路径。需要在本次事件之后保留路径时，复制对应字符串。位置、缩放、焦点和刷新变化按下表选择事件字段。

补充头文件 `<cstdio>`

while 内，检查关闭请求后

```cpp
if (event->type == vk_window_lib::Input::Event::Type::FilesDropped)
{
    for (const std::string& path : event->paths)
    {
        std::puts(path.c_str());
    }
}
```

**接口与约束**

`Input::Event::type` 决定应读取哪些字段。默认构造的 `Input::Event` 类型为 `None`。

| `Input::Event` 数据 | 字段与默认值 |
| --- | --- |
| 事件类型 | `Type type = Type::None` |
| 内容区与屏幕坐标 | `Point position{}`, `Point window_position{}` |
| 鼠标键与物理键 | `MouseButton button = MouseButton::None`, `Key key = Key::None` |
| 滚动量与单位标志 | `Point scroll{}`, `bool precise = false` |
| 修饰键与自动重复 | `bool shift = false`, `bool control = false`, `bool alt = false`, `bool super = false`, `bool repeat = false` |
| 已提交的 Unicode 码点 | `char32_t codepoint = 0` |
| 逻辑尺寸与帧缓冲尺寸 | `Size size{}`, `PixelSize pixel_size{}` |
| 逻辑点到像素的缩放比 | `Point content_scale{1, 1}` |
| 拖入的路径 | `std::vector<std::string> paths{}` |
| 触点与手势数据 | `TouchPoint touch{}`、`float gesture_delta = 0` |

| `Input::Event::Type` | 说明 |
| --- | --- |
| `PointerMove` | `position` 是事件发生时的内容区逻辑坐标。 |
| `MousePress`, `MouseRelease` | `button` 标识鼠标键，`position` 给出事件发生时的位置。`shift`、`control`、`alt` 和 `super` 记录该事件发生时的修饰键。Win32 将标题栏点击交给系统。在自定义标题栏完成原生拖动后，即使 AppKit 消耗了 `MouseRelease` 事件，快照仍可报告左键已释放。 |
| `Scroll` | `position` 给出事件位置。`scroll` 为原生方向增量。`precise` 为 true 时以逻辑点计，为 false 时以滚轮步数计。 |
| `KeyPress`, `KeyRelease` | `key` 是物理键，`position` 是处理该键盘事件时采样的指针位置，`shift`、`control`、`alt`、`super` 是修饰键标记。`repeat` 标识系统自动重复按键。 |
| `TextInput` | `codepoint` 保存一个已提交的 Unicode 码点。输入法预编辑文本不触发该事件。 |
| `FocusGained`, `FocusLost` | 窗口获得或失去键盘焦点。失焦会清除待发布的输入状态。 |
| `PointerEnter`, `PointerLeave` | 指针进入或离开内容区。 |
| `Refresh` | 收到重绘请求。 |
| `Minimized`, `Restored` | 窗口最小化或退出最小化状态。 |
| `Maximized`, `Unmaximized` | 窗口进入或退出最大化状态。 |
| `CloseRequested` | 系统或 `Window::RequestClose()` 请求关闭窗口。是否销毁由调用方决定。 |
| `Moved` | `window_position` 保存内容区左上角的屏幕逻辑坐标。 |
| `Resized` | `size` 保存内容区逻辑尺寸。 |
| `FramebufferResized` | `pixel_size` 保存物理帧缓冲尺寸。 |
| `ContentScaleChanged` | `content_scale` 保存逻辑点到物理像素的横向和纵向缩放比。 |
| `FilesDropped` | `paths` 拥有在窗口逻辑坐标 `position` 处放下的 UTF-8 路径。 |
| `TouchBegan`、`TouchMoved`、`TouchEnded`、`TouchCancelled` | `touch` 包含触点 ID、表面和位置。按 `touch.surface` 指定的坐标系读取位置。 |
| `Magnify`、`Rotate` | `gesture_delta` 保存相对缩放量或逆时针角度，`position` 给出锚点。 |

### 跟踪触点与手势

**修改示例**　按触控表面分别跟踪活动触点。将缩放和旋转手势应用到相机，绘制时接入后面的相机示例。

补充头文件 `<algorithm>`、`<cstdint>`、`<map>`、`<utility>`、`<vk_window_lib/scene2d.hpp>`

`app.Run` 前

```cpp
std::map<std::pair<vk_window_lib::Input::TouchSurface, std::uint64_t>, vk_window_lib::Point> contacts;
vk_window_lib::Camera2D camera;
```

while 内，检查关闭请求后

```cpp
switch (event->type)
{
case vk_window_lib::Input::Event::Type::TouchBegan:
case vk_window_lib::Input::Event::Type::TouchMoved:

    contacts[{event->touch.surface, event->touch.id}] = event->touch.position;
    break;

case vk_window_lib::Input::Event::Type::TouchEnded:
case vk_window_lib::Input::Event::Type::TouchCancelled:

    contacts.erase({event->touch.surface, event->touch.id});
    break;

case vk_window_lib::Input::Event::Type::Magnify:

    camera.zoom = std::clamp(camera.zoom * (1 + event->gesture_delta), 0.1f, 10.0f);
    break;

case vk_window_lib::Input::Event::Type::Rotate: camera.rotation_degrees -= event->gesture_delta; break;
default: break;
}
```

**接口与约束**

从 `TouchBegan` 到 `TouchEnded` 或 `TouchCancelled`，用 `(event.touch.surface, event.touch.id)` 跟踪同一个触点。窗口失焦会取消仍然活跃的触点。只生成指针或滚动事件的硬件，以及系统保留的手势，可能不产生触点事件。

`Input::TouchPoint` 含 `std::uint64_t id`（默认 0）、`TouchSurface surface`（默认 `Screen`）和 `Point position`（默认原点）。触点位置读 `event.touch.position`，手势锚点读 `event.position`。

| `Input::TouchSurface` | `event.touch.position` 的含义 |
| --- | --- |
| `Screen` | Windows 触摸屏上的位置，以窗口内容区左上角为原点，单位为逻辑点。 |
| `Trackpad` | 触控板上的间接触点位置，以触控板左上角为原点，两轴均归一化到 [0, 1]。 |

收到 `Magnify` 时，将当前缩放倍数乘以 `1 + event.gesture_delta`。要让 `Camera2D` 随手势旋转，从 `rotation_degrees` 中减去 `Rotate` 事件报告的逆时针角度增量。两种手势的锚点都在 `event.position` 中，以窗口逻辑点表示。Windows 触摸屏手势以两个活跃屏幕触点的中点为锚点。触控板手势以指针位置为锚点。

Windows 精确式触控板接口可用时，窗口会注册原生双指输入。手势识别器可报告精确滚动、缩放和旋转。触点位置需要设备提供边界，系统保留的手势可能不可用。原生处理不可用时，兼容滚轮消息（包括小数步数）仍计入 `wheel_steps`。

### 读取输入快照

**修改示例**　鼠标离开内容区时隐藏圆点。继续提交空白帧以擦掉之前的圆点。

读完事件后、声明 pointer 前

```cpp
const bool hovered = input.GetSnapshot().IsHovered();
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &hovered]`

```cpp
if (hovered) frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
```

**接口与约束**

在 `PumpEvents()` 返回后，从同一份快照读取本轮的按键状态、指针位置和已提交文字。

| `Input` 成员 | 说明 |
| --- | --- |
| `const Input::Snapshot& GetSnapshot() const` | 在主线程借用窗口最近发布的快照。首次分发前各项取默认值，下次分发会改写同一对象。按值复制可保留这一轮状态和文字。 |

### 键盘与鼠标按键

**修改示例**　按下时开始拖动，按住期间跟踪位置，松开时结束。快捷键则在事件队列中检查修饰键并忽略重复按键。

读完事件后、声明 pointer 前

```cpp
const vk_window_lib::ButtonState left = input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left);

if (left.pressed) window.SetTitle("Pressed");

if (left.down) window.SetTitle("Dragging");

if (left.released) window.SetTitle("Released");
```

**接口与约束**

快捷键读 `input.GetSnapshot().GetState(key).pressed`，连续移动读 `.down`。鼠标按键使用同一个 `GetState`。

| 类型 | 说明 |
| --- | --- |
| `Input::Key` | 按标准美式键盘布局命名的物理键位，涵盖 A–Z、`Zero` 至 `Nine`、F1–F12、导航、编辑、标点、锁定键、系统键、数字小键盘及区分左右的修饰键。用于快捷键和状态查询。字符输入用已提交文本。`Count` 是范围标记。 |
| `Input::MouseButton` | 标识有 `Left`、`Right`、`Middle`、`Button4`、`Button5`、`Button6`、`Button7`、`Button8`。平台支持情况用 `IsMouseButtonSupported` 查询。`Count` 仅标记范围。 |
| `ButtonState` | `down` 表示发布快照时是否按住。`pressed` 和 `released` 表示从上次发布后发生过按下或释放，两者可以在同一个快照中同时为真。三项默认均为 false。 |

`Key::None` 和 `MouseButton::None` 表示事件未携带相应字段。`GetState` 遇到 `None`、`Count` 或越界标识会抛出 `ArgumentError`。系统连发产生 `repeat = true` 的 `KeyPress`，不会再次置位 `pressed`。失焦会清除待发布的按键状态、按下和松开标记、位移、滚动与文字，已入队事件仍可读取。

| `Input::Snapshot` 成员 | 说明 |
| --- | --- |
| `ButtonState GetState(Input::Key key) const` | 读取物理键的按住状态及按下、释放标记。 |
| `ButtonState GetState(Input::MouseButton button) const` | 读取鼠标键的相同标记。 |

| 按键组 | 标识符 |
| --- | --- |
| 字母 | `A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `I`, `J`, `K`, `L`, `M`, `N`, `O`, `P`, `Q`, `R`, `S`, `T`, `U`, `V`, `W`, `X`, `Y`, `Z` |
| 数字 | `Zero`, `One`, `Two`, `Three`, `Four`, `Five`, `Six`, `Seven`, `Eight`, `Nine` |
| 功能键 | `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12` |
| 控制与导航 | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| 修饰键 | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| 锁定与系统键 | `CapsLock`、`ScrollLock`、`NumLock`、`PrintScreen`、`Pause`、`Menu` |
| 数字小键盘 | `Keypad0`、`Keypad1`、`Keypad2`、`Keypad3`、`Keypad4`、`Keypad5`、`Keypad6`、`Keypad7`、`Keypad8`、`Keypad9`、`KeypadDecimal`、`KeypadDivide`、`KeypadMultiply`、`KeypadSubtract`、`KeypadAdd`、`KeypadEnter`、`KeypadEqual` |
| 标点 | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

### 指针与滚动

**修改示例**　滚动时移动圆点。这里约定滚轮一步对应 32 个逻辑点。按像素取色时用 GetMousePixelPosition，相对移动用 GetMouseDelta。

补充头文件 `<cstdio>`

`app.Run` 前

```cpp
float scrollY = 0;
```

替换 pointer 声明

```cpp
const vk_window_lib::Input::Snapshot& snapshot = input.GetSnapshot();
const vk_window_lib::Point pixels = snapshot.GetMousePixelPosition();
const vk_window_lib::Point delta = snapshot.GetMouseDelta();
const vk_window_lib::Input::ScrollDelta scroll = snapshot.GetScrollDelta();
std::printf("Pixel %.1f %.1f, motion %.1f %.1f, scale %.2f\n", pixels.x, pixels.y, delta.x, delta.y, snapshot.GetDisplayScale());
scrollY += scroll.precise_points.y + 32.0f * scroll.wheel_steps.y;
const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition() + vk_window_lib::Point{0, scrollY};
```

**接口与约束**

点击命中用 `event.position`。每轮分发后的指针位置、悬停、显示缩放和增量都从同一次 `input.GetSnapshot()` 读取，指针位置以内容区左上角为原点，单位为逻辑点。[即时查询指针](#即时查询指针)

| `Input::Snapshot` 成员 | 说明 |
| --- | --- |
| `bool IsHovered() const noexcept` | 发布时指针是否位于内容区内。 |
| `Point GetMousePosition() const noexcept` | 发布时的指针逻辑坐标，可以位于内容区之外。 |
| `Point GetMousePixelPosition() const noexcept` | 用同次发布的显示缩放换算指针的物理像素坐标，可带小数。 |
| `float GetDisplayScale() const noexcept` | 与该指针位置一起采集的显示缩放比。 |
| `Point GetMouseDelta() const noexcept` | 返回最近一次 `PumpEvents()` 快照内累计的相对指针位移，单位为客户区逻辑点。 |
| `ScrollDelta GetScrollDelta() const noexcept` | 每次快照分别累计两个方向的 `precise_points`（精确滚动的逻辑点）和 `wheel_steps`（普通滚轮步数）。下一次快照从零开始累计。需要到达顺序时读取各条 `Scroll` 事件。 |

`Input::ScrollDelta` 的 `precise_points` 和 `wheel_steps` 均为 `Point`，分别累计两种单位的滚动量。按到达顺序读取单次增量时使用队列中的 `Scroll` 事件。

示例 · [在指针位置画圆](examples/pointer.md)

### 即时查询指针

**修改示例**　实时调整窗口尺寸时立即查询指针位置。普通事件处理仍用快照，保证位置与本轮输入一致。

替换 pointer 声明

```cpp
vk_window_lib::Point pointer{-100, -100};

if (input.QueryHoveredNow()) pointer = input.QueryMousePositionNow();
```

**接口与约束**

在主线程上，这两个调用直接读取系统当前的指针状态，原生窗口交互式调整尺寸的回调中也可以使用。[读取本轮事件分发的指针状态](#指针与滚动)

| `Input` 成员 | 说明 |
| --- | --- |
| `Point QueryMousePositionNow() const` | 读取指针当前位置，以内容区左上角为原点，单位为逻辑点。 |
| `bool QueryHoveredNow() const` | 查询此刻指针是否悬停在内容区。 |

### 设置光标形状与模式

**修改示例**　使用十字光标，按 F2 切换无限相对移动。只想隐藏光标时将 Locked 换成 Hidden。

`app.Run` 前

```cpp
window.GetInput().SetCursorShape(vk_window_lib::Input::CursorShape::Crosshair);
```

读完事件后、声明 pointer 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F2).pressed)
{
    if (input.GetCursorMode() == vk_window_lib::Input::CursorMode::Normal) input.SetCursorMode(vk_window_lib::Input::CursorMode::Locked);

    else input.SetCursorMode(vk_window_lib::Input::CursorMode::Normal);
}
```

**接口与约束**

调用 `SetCursorShape` 可在文字编辑区显示文本光标，或在分隔条上显示调整尺寸光标。需要不受窗口边界限制的相对移动时，将模式设为 `Locked`，然后在每轮循环读取 `input.GetSnapshot().GetMouseDelta()`。

| `Input` 成员 | 说明 |
| --- | --- |
| `void SetCursorShape(CursorShape shape)` | 选择标准系统光标。系统无法提供指定形状时抛出 `WindowError`。 |
| `void SetCursorMode(CursorMode mode)` | `Normal` 显示系统光标。`Hidden` 在窗口上方隐藏光标。`Locked` 在窗口获得焦点时隐藏并捕获光标。 |
| `CursorMode GetCursorMode() const` | 返回当前选定的模式。 |

`Input::CursorShape` 接受 `Arrow`、`Text`、`Crosshair`、`Hand`、`ResizeHorizontal`、`ResizeVertical`、`ResizeNWSE`、`ResizeNESW`、`ResizeAll` 和 `NotAllowed`。形状或模式无效时抛出 `ArgumentError`。

### 读取已提交文字

**修改示例**　每轮把新提交的文字追加到标题。要画进窗口，可把这个字符串交给文字缓存示例。

补充头文件 `<string>`、`<string_view>`

`app.Run` 前

```cpp
std::string typed;
```

读完事件后、声明 pointer 前

```cpp
const std::string_view committed = input.GetSnapshot().GetTextInput();
if (!committed.empty())
{
    typed.append(committed);
    window.SetTitle(typed);
}
```

**接口与约束**

每轮事件分发后只追加一次 `input.GetSnapshot().GetTextInput()`，例如在 `Application::Run` 回调里、绘制之前处理。一轮输入期间窗口可能跳过绘制，也可能绘制多次。

| `Input::Snapshot` 成员 | 说明 |
| --- | --- |
| `std::string_view GetTextInput() const noexcept` | 借用最近一次快照中已提交的 UTF-8 文本，包含重复输入。`size()` 以字节计。需要保留时，在下次 `PumpEvents()` 或窗口销毁前复制或追加到自己的字符串。单条 `TextInput` 事件仍携带一个 `char32_t` 码点。 |

在处理按键和点击的 `NextEvent()` 循环里，遇到 `Input::Event::Type::TextInput` 时读取 `event->codepoint`。同一份已提交的文字可以从事件或快照取得。向文本框追加时选取一个来源，即可避免重复插入。

### 查询输入能力

**修改示例**　显示可选输入设置前查询后端能力。硬件是否已连接还需另行判断。

补充头文件 `<cstdio>`

`app.Run` 前

```cpp
const vk_window_lib::Input& capabilities = window.GetInput();
std::printf("Raw motion %d, trackpad %d, button 4 %d\n", capabilities.IsRawMouseMotionSupported(),
            capabilities.IsTrackpadInputSupported(), capabilities.IsMouseButtonSupported(vk_window_lib::Input::MouseButton::Button4));
```

**接口与约束**

启用可选的输入方式前，先查询平台和窗口支持哪些功能。设备是否已连接需要另行判断。

| `Input` 成员 | 说明 |
| --- | --- |
| `bool IsRawMouseMotionSupported() const` | 查询锁定模式能否使用未经加速的指针移动，平台支持时库会自动启用。 |
| `bool IsMouseButtonSupported(MouseButton button) const` | 查询后端支持的鼠标键，与当前硬件无关。Windows 支持 `Left`、`Right`、`Middle`、`Button4`、`Button5`，macOS 支持全部八个键。无效标识抛出 `ArgumentError`。 |
| `bool IsTrackpadInputSupported() const` | 查询当前窗口是否成功安装原生触控板监听器。设备是否已连接需另行判断。 |

### 手柄输入

**修改示例**　用第一个已映射手柄的左摇杆移动圆点，按 A 退出。手柄状态变化可能不会唤醒窗口，因此要定时采样。

补充头文件 `<span>`

替换 pointer 声明

```cpp
vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition();
const std::span<const vk_window_lib::Application::GamepadSnapshot> pads = app.GetGamepadSnapshots();
if (!pads.empty())
{
    const vk_window_lib::Application::GamepadSnapshot& pad = pads.front();
    const vk_window_lib::Application::GamepadButton exitButton = vk_window_lib::Application::GamepadButton::A;

    if (pad.IsButtonMapped(exitButton) && pad.GetState(exitButton).pressed) return false;

    pointer.x = 200 + 150 * pad.GetAxis(vk_window_lib::Application::GamepadAxis::LeftX);
    pointer.y = 200 + 150 * pad.GetAxis(vk_window_lib::Application::GamepadAxis::LeftY);
}
```

替换两个等待分支，保留 return true

```cpp
app.WaitEvents(1.0 / 60.0);
```

**接口与约束**

`PumpEvents()` 每轮为所有窗口统一采样一次已映射手柄。采样失败时报告异常并保留上一次的列表。需要长期保存时，在下次分发或运行环境销毁前复制条目。

| `Application` 成员 | 说明 |
| --- | --- |
| `std::span<const Application::GamepadSnapshot> GetGamepadSnapshots() const` | 在主线程借用已发布的列表，直到下次分发或运行环境销毁。首次分发前或本轮未采集到已映射设备时返回空列表。 |

每个 `GamepadSnapshot` 保存槽位 `int id` 和映射名称 `std::string name`。按 `GamepadButton` 索引的 `buttons` 和 `mapped_buttons` 数组分别保存 `ButtonState` 与 `bool`。`axes` 按 `GamepadAxis` 保存各轴的 `float` 值。首次连接或重新占用槽位时只记录当前按住状态，按下、松开标记均为假。两次采样之间完成的短按可能被漏掉。

| `Application::GamepadSnapshot` 成员 | 说明 |
| --- | --- |
| `ButtonState GetState(GamepadButton button) const` | 读取与轴值同次采集的按住状态及两个边沿标记。 |
| `bool IsButtonMapped(GamepadButton button) const` | 查询当前映射是否提供该按键。Windows 内置 XInput 映射没有 Guide 键。 |
| `float GetAxis(GamepadAxis axis) const` | 返回 [−1, 1] 范围内的轴值。扳机完全松开时为 −1。 |

`Application::GamepadButton` 包含 `A`、`B`、`X`、`Y`、`LeftBumper`、`RightBumper`、`Back`、`Start`、`Guide`、`LeftThumb`、`RightThumb`、`DpadUp`、`DpadRight`、`DpadDown` 和 `DpadLeft`。`Application::GamepadAxis` 包含 `LeftX`、`LeftY`、`RightX`、`RightY`、`LeftTrigger` 和 `RightTrigger`。向对应查询传入 `Count` 或其他无效值会抛出 `ArgumentError`。

## 几何与颜色

### 改变圆点颜色，响应鼠标悬停

用下面的代码替换 `frame.DrawCircle(...);`。圆心进入矩形时，圆点变红。两者都使用逻辑点，无需换算显示缩放比例。

```cpp
const vk_window_lib::Rect area{40, 40, 240, 120};
vk_window_lib::Color dot = vk_window_lib::color_blue;

if (area.Contains(pointer)) dot = vk_window_lib::color_red;

frame.DrawRect(area, vk_window_lib::color_gray_100);
frame.DrawCircle(pointer, 10, dot);
```

需要缩放视图时，引入 `<vk_window_lib/scene2d.hpp>`。用同一个 `Camera2D` 实例调用 `frame.PushTransform(camera.GetTransform())` 和 `area.Contains(camera.ScreenToWorld(pointer))`。绘制固定在屏幕上的控件前调用 `frame.PopTransform()`。

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

点、矩形、颜色和变换都可以在打开窗口之前准备好。例如，布局时用一个矩形指定按钮的范围，处理输入时可以用同一个矩形判断点击是否命中。

[types.hpp](../../include/vk_window_lib/types.hpp) · [color_palette.hpp](../../include/vk_window_lib/color_palette.hpp) · [scene2d.hpp](../../include/vk_window_lib/scene2d.hpp)

### 点、矩形与像素坐标

**修改示例**　从矩形边界计算面板中心和角点。整数像素读回用 PixelRegion，允许小数的纹理裁切用 PixelRect。

替换 `draw` 的函数体，捕获列表改为 `[]`

```cpp
const vk_window_lib::Rect panel = vk_window_lib::Rect::FromSize(240, 120);
frame.DrawRect(panel, vk_window_lib::color_gray_100);
frame.DrawLine(panel.GetTopLeft(), {panel.GetRight(), panel.GetBottom()}, vk_window_lib::color_blue, 2);
frame.DrawCircle({panel.GetCenterX(), panel.GetCenterY()}, 6, vk_window_lib::color_red);
```

**接口与约束**

内容区的左上角为原点，X 向右、Y 向下。布局、文字和绘制几何使用逻辑点。窗口左上角使用屏幕逻辑坐标，坐标可以为负。

绘图表面按显示缩放比将逻辑点换算成物理像素。帧缓冲尺寸、纹理区域和像素读回均使用物理像素。

| 值类型 | 坐标与默认值 |
| --- | --- |
| `Point` | `float x` 和 `y`，单位由接收它的接口决定。 |
| `Size` | 以逻辑点计的 `float width` 和 `height`，均默认为零。 |
| `Rect` | 浮点矩形，`x`、`y` 表示左上角，`w`、`h` 表示宽和高。 |
| `PixelSize` | 以物理像素计的 `int width` 和 `height`，均默认为零。 |
| `PixelRegion` | 整数像素矩形，`x`、`y`、`width`、`height` 均默认为零。左、上边界包含在内，右、下边界排除在外。 |
| `PixelRect` | 纹理像素坐标中的浮点源矩形，字段为 `x`、`y`、`width` 和 `height`，可保留小数像素边界。 |

| `Point` 成员 | 说明 |
| --- | --- |
| `Point()` | 构造原点 `(0, 0)`。 |
| `Point(float x, float y)` | 使用给定值设置两个坐标。 |
| `Point operator+(Point o) const` | 返回逐分量相加的结果。 |

| `Rect` 成员 | 说明 |
| --- | --- |
| `Rect()` | 构造位于原点且尺寸为零的矩形。 |
| `Rect(float x, float y, float w, float h)` | 原样保存参数，包括负宽高。接受哪些宽高由各接口决定。 |
| `bool Contains(Point point) const`<br>`bool Contains(float px, float py) const` | 在矩形所用坐标系中，检查点是否位于 `[x, x + w) × [y, y + h)`。 |
| `Point GetTopLeft() const` | 返回 `Point{x, y}`。 |
| `float GetRight() const` | 返回 `x + w`。 |
| `float GetBottom() const` | 返回 `y + h`。 |
| `float GetCenterX() const` | 返回 `x + w / 2`。 |
| `float GetCenterY() const` | 返回 `y + h / 2`。 |
| `static Rect FromSize(float w, float h)` | 返回 `Rect{0, 0, w, h}`。 |

### 颜色与调色板

**修改示例**　集中定义可复用的颜色。MakeColor 接收非预乘 sRGB 分量和线性不透明度。

头文件之后、main 之前

```cpp
constexpr vk_window_lib::Color highlight = vk_window_lib::MakeColor(0.1f, 0.5f, 1.0f, 0.5f);
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
frame.DrawRect({10, 10, 240, 120}, vk_window_lib::color_amber_400);
frame.DrawCircle(pointer, 30, highlight);
```

**接口与约束**

命名颜色和 `MakeColor` 构造的颜色均可用于填充、轮廓和着色。

| 类型或函数 | 说明 |
| --- | --- |
| `Color` | `r`、`g`、`b` 为非预乘 sRGB 分量，`a` 为线性不透明度。归一化取值范围为 [0, 1]。四个分量默认均为 1（不透明白）。透明黑使用 `color_transparent`。 |
| `constexpr Color MakeColor(float r, float g, float b, float a)` | 用传入的四个分量构造 `Color`。字节颜色需先归一化。 |

| 符号 | 说明 |
| --- | --- |
| `color_black`, `color_white`, `color_transparent` | 编译期 `Color` 常量，分别为黑、白和透明黑。 |
| `color_red`, `color_green`, `color_blue`, `color_yellow`, `color_cyan`, `color_magenta` | 基础不透明 sRGB 颜色。 |

`color_primary` 对应 `color_blue_500`，`color_success` 对应 `color_green_500`，`color_warning` 对应 `color_amber_500`，`color_danger` 对应 `color_red_500`，`color_info` 对应 `color_sky_500`。下表列出所有不透明 sRGB 色阶，每个色系由浅至深。

| 色系 | 色阶 50–400 | 色阶 500–900 |
| --- | --- | --- |
| `blue` | `color_blue_50`, `color_blue_100`, `color_blue_200`, `color_blue_300`, `color_blue_400` | `color_blue_500`, `color_blue_600`, `color_blue_700`, `color_blue_800`, `color_blue_900` |
| `sky` | `color_sky_50`, `color_sky_100`, `color_sky_200`, `color_sky_300`, `color_sky_400` | `color_sky_500`, `color_sky_600`, `color_sky_700`, `color_sky_800`, `color_sky_900` |
| `green` | `color_green_50`, `color_green_100`, `color_green_200`, `color_green_300`, `color_green_400` | `color_green_500`, `color_green_600`, `color_green_700`, `color_green_800`, `color_green_900` |
| `amber` | `color_amber_50`, `color_amber_100`, `color_amber_200`, `color_amber_300`, `color_amber_400` | `color_amber_500`, `color_amber_600`, `color_amber_700`, `color_amber_800`, `color_amber_900` |
| `orange` | `color_orange_50`, `color_orange_100`, `color_orange_200`, `color_orange_300`, `color_orange_400` | `color_orange_500`, `color_orange_600`, `color_orange_700`, `color_orange_800`, `color_orange_900` |
| `red` | `color_red_50`, `color_red_100`, `color_red_200`, `color_red_300`, `color_red_400` | `color_red_500`, `color_red_600`, `color_red_700`, `color_red_800`, `color_red_900` |
| `pink` | `color_pink_50`, `color_pink_100`, `color_pink_200`, `color_pink_300`, `color_pink_400` | `color_pink_500`, `color_pink_600`, `color_pink_700`, `color_pink_800`, `color_pink_900` |
| `purple` | `color_purple_50`, `color_purple_100`, `color_purple_200`, `color_purple_300`, `color_purple_400` | `color_purple_500`, `color_purple_600`, `color_purple_700`, `color_purple_800`, `color_purple_900` |
| `brown` | `color_brown_50`, `color_brown_100`, `color_brown_200`, `color_brown_300`, `color_brown_400` | `color_brown_500`, `color_brown_600`, `color_brown_700`, `color_brown_800`, `color_brown_900` |
| `gray` | `color_gray_50`, `color_gray_100`, `color_gray_200`, `color_gray_300`, `color_gray_400` | `color_gray_500`, `color_gray_600`, `color_gray_700`, `color_gray_800`, `color_gray_900` |

示例 · [叠加半透明填充色](examples/color.md)

### 仿射变换

**修改示例**　旋转面板后把鼠标坐标变换回局部空间。矩阵不可逆时跳过命中判断。

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
const vk_window_lib::Transform2D pose = vk_window_lib::Transform2D::Translation(160, 120) *
                                        vk_window_lib::Transform2D::Rotation(25) * vk_window_lib::Transform2D::Scale(2, 1);
const vk_window_lib::Rect panel{-40, -25, 80, 50};
vk_window_lib::Transform2D inverse;
vk_window_lib::Color fill = vk_window_lib::color_blue;

vk_window_lib::Point local = pointer;

if (!pose.IsIdentity())
{
    if (!pose.TryInvert(inverse)) return;

    local = inverse.ToTransformed(pointer);
}

if (panel.Contains(local)) fill = vk_window_lib::color_red;

frame.PushTransform(pose);
frame.DrawRect(panel, fill);
frame.PopTransform();
```

**接口与约束**

`Transform2D` 默认为单位变换。`m00`、`m01`、`m10`、`m11` 构成线性矩阵，`tx`、`ty` 为平移。对列向量的作用为 `(m00*x + m01*y + tx, m10*x + m11*y + ty)`。

组合变换时，`translation * scale` 会先缩放点，再平移。已知从局部坐标到画布坐标的变换时，用它的逆变换就能把画布上的点映回局部坐标。

构造变换时参数须有限。映射或组合时，分量无效或结果超出有限浮点数范围会抛出 `ArgumentError`。

| `Transform2D` 成员 | 说明 |
| --- | --- |
| `static Transform2D Translation(float x, float y)` | 构造分别沿 X、Y 轴平移的矩阵。 |
| `static Transform2D Rotation(float degrees)` | 围绕原点旋转，单位为度。Y 向下时，正角度为顺时针。 |
| `static Transform2D Scale(float x, float y)` | 分别缩放两个轴。零值使矩阵不可逆，负值使对应轴翻转。 |
| `Point ToTransformed(Point point) const` | 对点应用变换。结果无法用有限浮点数表示时抛出 `ArgumentError`。 |
| `Transform2D operator*(const Transform2D& other) const` | 组合变换，先对点应用右操作数。乘积无法用有限浮点数表示时抛出 `ArgumentError`。 |
| `bool TryInvert(Transform2D& inverse) const noexcept` | 逆矩阵可表示为有限浮点数时，写入 `inverse` 并返回 true。失败时返回 false，保留原输出值。 |
| `bool IsIdentity() const noexcept` | 对六个分量逐一做精确比较。 |

### 世界与屏幕坐标

**修改示例**　创建一次相机，用世界坐标处理点击和绘制。若已接入手势示例，复用同一个 camera。

补充头文件 `<vk_window_lib/scene2d.hpp>`

`app.Run` 前

```cpp
vk_window_lib::Camera2D camera;
camera.offset = {240, 120};
camera.zoom = 2;
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &camera]`

```cpp
const vk_window_lib::Point world = camera.ScreenToWorld(pointer);
frame.PushTransform(camera.GetTransform());
frame.DrawCircle(world, 8, vk_window_lib::color_blue);
frame.PopTransform();
frame.DrawCircleOutline(camera.WorldToScreen(world), 20, vk_window_lib::color_red);
```

**接口与约束**

将想要观察的世界坐标设为 `Camera2D::target`，将它在画布上的位置设为 `offset`。两者默认为原点。`rotation_degrees` 默认为零，正角度表示顺时针旋转。`zoom` 默认为一，须为有限正数。

| `Camera2D` 成员 | 说明 |
| --- | --- |
| `Transform2D GetTransform() const` | 返回从世界坐标到画布坐标的变换。绘制场景前将它传给 `Frame::PushTransform`，绘制完成后调用 `PopTransform`。 |
| `Point WorldToScreen(Point world) const` | 将世界坐标转换为画布逻辑点。 |
| `Point ScreenToWorld(Point screen) const` | 将 `Input::Snapshot::GetMousePosition()` 等返回的画布位置转换为世界坐标。逆变换无法表示时抛出 `ArgumentError`。 |

### 判断图形相交

**修改示例**　移动圆碰到线段时变红。矩形需要有重叠面积时用 Overlaps，接触边界也算时用 Intersects。

补充头文件 `<vk_window_lib/scene2d.hpp>`

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
const vk_window_lib::Segment2D edge{{40, 80}, {300, 160}};
const vk_window_lib::Circle2D dot{pointer, 16};
vk_window_lib::Color fill = vk_window_lib::color_blue;

if (vk_window_lib::Intersects(dot, edge)) fill = vk_window_lib::color_red;

const vk_window_lib::Rect box{pointer.x - 16, pointer.y - 16, 32, 32};
const vk_window_lib::Rect zone{20, 20, 120, 48};

if (vk_window_lib::Overlaps(box, zone)) frame.DrawRect(zone, vk_window_lib::color_gray_100);

frame.DrawLine(edge.start, edge.end, vk_window_lib::color_black);
frame.DrawCircle(dot.center, dot.radius, fill);
```

**接口与约束**

参与判断的图形使用同一坐标系。`Circle2D` 用 `Point center` 和 `float radius` 表示圆，`Segment2D` 用 `Point start` 和 `end` 表示线段的两个端点。这些测试要求坐标与矩形各边均有限，圆半径和矩形宽高须非负。几何参数无效时抛出 `ArgumentError`。

`Rect::Contains` 直接比较左闭右开、上闭下开的边界。宽或高小于等于零时不包含任何点。半径为零的圆只包含圆心。

| 函数 | 说明 |
| --- | --- |
| `bool Circle2D::Contains(Point point) const` | 点位于圆内或圆周上时返回 true。 |
| `bool Overlaps(Rect a, Rect b)` | 两个轴上的重叠长度都须大于零。仅边或角接触时返回 false。 |
| `bool Intersects(Rect a, Rect b)` | 两个非空矩形发生边或角接触时也返回 true。空矩形返回 false。 |
| `bool Intersects(Circle2D a, Circle2D b)` | 两圆相切也算相交。 |
| `bool Intersects(Circle2D circle, Rect rect)` | 圆接触非空矩形的任意边或角都算相交。空矩形返回 false。 |
| `bool Intersects(Rect rect, Circle2D circle)` | 交换参数顺序，边界接触和空矩形的规则相同。 |
| `bool Intersects(Circle2D circle, Segment2D segment)` | 包含相切以及端点接触的情况。两个端点重合时按一个点判断。 |
| `bool Intersects(Segment2D segment, Circle2D circle)` | 交换参数顺序，仍只检测两端点之间的有限线段。 |

### 计算贝塞尔曲线上的点

**修改示例**　在曲线参数的中点放置标记。将 t 在 0 到 1 之间变化即可沿曲线移动标记。

补充头文件 `<vk_window_lib/scene2d.hpp>`

替换 `draw` 的函数体，捕获列表改为 `[]`

```cpp
const vk_window_lib::Point a{20, 160}, b{80, 20}, c{240, 20}, d{300, 160};
const float t = 0.5f;
frame.DrawCubicBezier(a, b, c, d, vk_window_lib::color_blue, 3);
frame.DrawCircle(vk_window_lib::CubicBezierPoint(a, b, c, d, t), 6, vk_window_lib::color_red);
```

**接口与约束**

用同一组端点和控制点，可沿曲线定位物体，也可以在帧内画出轨迹。[绘制贝塞尔曲线](#绘制三次贝塞尔曲线)

| 函数 | 说明 |
| --- | --- |
| `Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t)` | 求曲线上参数为 `t` 的点。零对应 `start`，一对应 `end`。参数超出 [0, 1] 时抛出 `ArgumentError`。 |

## 帧提交与重绘

### 关闭垂直同步

在[构造窗口前](#按目标修改示例)设置 `options.vsync = false;`。Vulkan 窗口表面仍可能回退到 FIFO。各后端的呈现方式见[窗口选项与默认值](#窗口选项与默认值)。

### 设置背景色或局部重绘

**使用白色背景。** 替换声明 `result` 的那一行，保留原来的绘制回调和等待逻辑。

```cpp
vk_window_lib::WindowFrameOptions request;
request.background = vk_window_lib::color_white;
const vk_window_lib::FrameResult result = window.GetCanvas().Render(request, draw);
```

**只更新圆点移动影响的区域。** 在 `app.Run` 外保存上次成功提交的圆心。首帧让 `request.region` 留空，之后用一个矩形覆盖新旧两个圆，并重绘矩形中的全部内容。只有收到 `Submitted` 才更新旧圆心。收到 `Retry` 时保留请求，收到 `NeedsFullRedraw` 时清空区域限制并重绘整窗。[完整的局部重绘循环](examples/partial-redraw.md)

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

从窗口借用画布，将绘制函数传给 `Render`。指定脏区可更新上一幅有效窗口画面中的一部分。

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### 用 `Render` 提交一帧

**修改示例**　用自定义清屏色提交完整帧。回调同步执行，最多一次。同一画布上不要嵌套调用 Render。

替换 result 声明

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
if (!canvas.IsDrawingUsable()) return false;

const vk_window_lib::FrameResult result = canvas.Render({.background = vk_window_lib::color_gray_100}, draw);
```

**接口与约束**

`Canvas` 从窗口借用，不可复制或移动。在主线程调用 `Render`。回调为空会抛出 `ArgumentError`。同一画布的回调尚未返回时再次开始绘制会抛出 `StateError`。四个重载都标有 `[[nodiscard]]`，清除重绘请求前应先检查返回值。

| `Canvas` 成员 | 说明 |
| --- | --- |
| `FrameResult Render(const std::function<void(Frame&)>& draw)` | 用 `Window::GetDefaultBackground()` 作为背景重绘整个窗口。 |
| `FrameResult Render(const WindowFrameOptions& options, const std::function<void(Frame&)>& draw)` | 指定窗口重绘区域和背景。回调仍使用整个窗口的坐标系。 |
| `FrameResult Render(const RenderTexture& target, const std::function<void(Frame&)>& draw)` | 将整个离屏目标清为透明黑后绘制。窗口隐藏或最小化时也能使用。 |
| `FrameResult Render(const RenderTexture& target, Color background, const std::function<void(Frame&)>& draw)` | 以指定背景重绘整个离屏目标。两种离屏调用正常返回时只会得到 `Submitted` 或 `Cancelled`。 |
| `bool IsDrawingUsable() const noexcept` | 检查共享设备与当前画布的帧调度器是否可用。即使返回真，窗口隐藏等情况仍可能让绘制返回 `Retry`。 |

| `WindowFrameOptions` 字段与默认值 | 说明 |
| --- | --- |
| `std::optional<Rect> region{}` | 留空表示全量重绘。只要传入矩形，就按局部重绘处理，即使它覆盖整个窗口。各边按最近像素取整并裁到画布内，区域外的像素保持不变。 |
| `std::optional<Color> background{}` | 先清空重绘区域，再绘制这个背景色。留空时使用窗口默认背景，透明窗口默认为透明。颜色分量须有限。 |

`Render` 同步调用 `draw`，最多一次。回调正常返回且帧仍有效时按顺序提交命令。异常离开回调时会取消该帧并继续抛出。绘制命令抛出 `UsageError` 时只回滚该命令，可在回调内捕获后继续绘制。其他录制错误可能取消整帧。

### 帧尺寸、区域清除与取消

**修改示例**　目标过小时取消当前帧。其余情况绘制完再清除一块区域。只有透明窗口才会透过清空的区域看到桌面。

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
const vk_window_lib::PixelSize size = frame.GetPixelSize();
if (size.width < 64 || size.height < 64)
{
    frame.Cancel();
    return;
}
frame.DrawCircle(pointer, 30, vk_window_lib::color_blue);
frame.ClearTargetRegion({20, 20, 80, 60});
```

替换两个等待分支，保留 return true

```cpp
if (result == vk_window_lib::FrameResult::Retry) app.WaitEvents(1.0 / 60.0);

else app.WaitEvents();
```

**接口与约束**

`Frame&` 是同步回调期间借用的引用，不可复制或移动，回调返回后即失效。每帧开始时变换为单位矩阵，裁剪区等于重绘区，混合模式为 `Canvas::BlendMode::Alpha`。

| `Frame` 成员 | 说明 |
| --- | --- |
| `PixelSize GetPixelSize() const` | 返回当前窗口或离屏目标的尺寸，单位为物理像素。 |
| `void Cancel()` | 立即丢弃录制。重复调用 `Cancel()` 无额外作用，其他帧操作此时会抛出 `StateError`。正常退出回调即可得到 `FrameResult::Cancelled`。 |
| `void ClearTargetRegion(Rect rect)` | 将给定矩形与重绘区的交集清为透明黑。矩形使用目标坐标，不受变换和用户裁剪影响。 |

`ClearTargetRegion` 使用逻辑点，忽略混合模式、变换和用户裁剪。任一边长为零时不清除像素。此处及 `WindowFrameOptions::region` 中，负边长或非有限边界均抛出 `ArgumentError`。

### 处理帧返回值

**修改示例**　整窗绘制成功、区域为空或主动取消后等待输入。暂时无法提交时稍后重试。局部更新还需在 NeedsFullRedraw 时清空区域限制。

替换两个等待分支，保留 return true

```cpp
switch (result)
{
case vk_window_lib::FrameResult::Retry:
case vk_window_lib::FrameResult::NeedsFullRedraw:

    app.WaitEvents(1.0 / 60.0);
    break;

case vk_window_lib::FrameResult::Submitted:
case vk_window_lib::FrameResult::Empty:
case vk_window_lib::FrameResult::Cancelled:

    app.WaitEvents();
    break;
}
```

**接口与约束**

在 `draw` 外处理输入和推进模拟，避免跳过或重试绘制时影响模拟速度。

| `FrameResult` | 含义与处理方式 |
| --- | --- |
| `Submitted` | 清除本次请求。提交已成功，GPU 执行和屏幕显示可稍后完成。 |
| `Empty` | 未调用回调。窗口重绘区域宽高有零值，或取整、裁剪后没有覆盖任何像素。 |
| `Retry` | 保留请求，稍后重试。窗口隐藏、最小化或呈现目标暂不可用时可跳过回调。在 Windows 上，DirectComposition 也可能在绘制后才报告窗口被遮挡。 |
| `NeedsFullRedraw` | 清空 `options.region`，重新绘制整个窗口。初建、尺寸或缩放变化、取消窗口帧或呈现失败后，底图可能失效，此时局部重绘会跳过回调。交换链也可能在回调执行后才过期。 |
| `Cancelled` | 本帧已丢弃。取消窗口帧会使局部重绘和读回所需的底图失效。取消离屏帧会保留上次提交的内容。 |

### 局部重绘

**修改示例**　重绘覆盖新旧圆点的矩形，四周多留一个逻辑点。尺寸变化或刷新时废弃旧坐标。只有成功提交才记住本次圆心。

补充头文件 `<algorithm>`

`app.Run` 前

```cpp
std::optional<vk_window_lib::Point> previous;
```

while 内，检查关闭请求后

```cpp
if (event->type == vk_window_lib::Input::Event::Type::Refresh || event->type == vk_window_lib::Input::Event::Type::Resized ||
    event->type == vk_window_lib::Input::Event::Type::ContentScaleChanged || event->type == vk_window_lib::Input::Event::Type::FramebufferResized ||
    event->type == vk_window_lib::Input::Event::Type::Restored)
{
    previous.reset();
}
```

替换 result 声明

```cpp
vk_window_lib::WindowFrameOptions request;
if (previous)
{
    const float x = std::min(previous->x, pointer.x) - 11;
    const float y = std::min(previous->y, pointer.y) - 11;
    request.region = vk_window_lib::Rect{x, y, std::max(previous->x, pointer.x) + 11 - x, std::max(previous->y, pointer.y) + 11 - y};
}
const vk_window_lib::FrameResult result = window.GetCanvas().Render(request, draw);

if (result == vk_window_lib::FrameResult::Submitted) previous = pointer;

else if (result == vk_window_lib::FrameResult::NeedsFullRedraw) previous.reset();
```

替换两个等待分支，保留 return true

```cpp
if (result == vk_window_lib::FrameResult::Retry || result == vk_window_lib::FrameResult::NeedsFullRedraw) app.WaitEvents(1.0 / 60.0);

else app.WaitEvents();
```

**接口与约束**

将 `WindowFrameOptions::region` 设为窗口内需要更新的矩形，单位为逻辑点。画布会先清空该区域，再把绘制限制在区域内。重画其中所有可见内容，包括移动对象原先遮住的背景。对象移动时，重绘区应覆盖新旧位置。

首帧将 `region` 留空，绘制整个窗口。收到 `Retry` 时保留原请求，收到 `NeedsFullRedraw` 时清空 `region` 并全量重绘。呈现阶段仍可能复制整张画布。

需要在另一帧复用绘制结果时，将内容画进 `RenderTexture`。[离屏绘制目标](#rendertexture-离屏绘制目标)

示例 · [局部重绘闪烁的光标](examples/partial-redraw.md)

### 读回窗口像素

**修改示例**　按 F5 保存一次已呈现的画布。也可给 ReadPixels 传入 GetCanvasSize() 范围内的 PixelRegion。已有同名 PNG 会被替换。

补充头文件 `<vk_window_lib/texture.hpp>`

Render 返回后、等待事件前

```cpp
if (result == vk_window_lib::FrameResult::Submitted && input.GetSnapshot().GetState(vk_window_lib::Input::Key::F5).pressed)
{
    vk_window_lib::Canvas& canvas = window.GetCanvas();
    const vk_window_lib::PixelSize size = canvas.GetCanvasSize();
    canvas.ReadPixels({0, 0, size.width, size.height}).SavePng("window.png");
}
```

**接口与约束**

窗口帧呈现后，等画布空闲即可读回像素。读回区域以 `Canvas::GetCanvasSize()` 为界，原生帧缓冲的 `Window::GetFramebufferSize()` 可能给出不同尺寸。

| `Canvas` 成员 | 说明 |
| --- | --- |
| `PixelSize GetCanvasSize() const` | 取得窗口画布的物理像素尺寸。绘制时用 `frame.GetPixelSize()` 查询当前目标的尺寸。 |
| `Image ReadPixels(PixelRegion region) const` | 在所属线程、画布空闲时，从最近有效窗口画面读取完全位于目标内的非空区域。返回的图像拥有尺寸及非预乘 sRGB RGBA8 像素。区域无效抛 `ArgumentError`，缺少有效帧或正在录制抛 `StateError`。 |
| `Image ReadPixels() const` | 读取整幅有效窗口画面，结果格式与前置条件相同。 |

### 查询绘制与呈现计数

**修改示例**　在提交前后分别读取计数器，区分实际绘制次数和呈现复制量。

补充头文件 `<iostream>`

替换 result 声明

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
const vk_window_lib::Canvas::Stats before = canvas.GetStats();
const vk_window_lib::FrameResult result = canvas.Render(draw);
const vk_window_lib::Canvas::Stats after = canvas.GetStats();
std::cout << after.recorded_draws - before.recorded_draws << " draws, "
          << after.presentation_copy_pixels - before.presentation_copy_pixels << " pixels\n";
```

**接口与约束**

每个窗口的计数从零开始。对同一画布的两次读数取差即可得到区间统计。

| `Canvas` 成员 | 说明 |
| --- | --- |
| `Stats GetStats() const` | 返回此窗口的累计绘制与呈现计数。 |

| `Canvas::Stats` 字段 | 说明 |
| --- | --- |
| `uint64_t recorded_draws = 0` | 窗口和离屏绘制在批处理后实际录制的命令数。 |
| `uint64_t presentation_copy_pixels = 0` | 为呈现而转换的画布像素数。每次录制转换时按整张画布计一次，使用 `WindowFrameOptions::region` 局部重绘时也一样。 |

离屏目标用 `layer.ReadPixels()` 读回，跨窗口共享的上传计数从设备取得。[纹理读回](#读回纹理与视图的像素) · [设备上传计数](#查询上传计数)

## 二维图形与绘制状态

### 绘制圆环并限制显示区域

用下列调用替换 `DrawCircle`。圆环半径为 16 个逻辑点，线宽为 2 个逻辑点。绘制其他控件之前恢复裁剪范围。

```cpp
frame.PushScissor({20, 20, 300, 180});
frame.DrawCircleOutline(pointer, 16, vk_window_lib::color_blue, 2);
frame.PopScissor();
```

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

在绘制回调中用 `Frame` 绘制图形、设置混合模式、变换坐标或裁剪画面。其他绘制命令见[字体与文字](#字体与文字) · [纹理与离屏绘制](#纹理与离屏绘制) · [`Shader` 管线与 GLSL](#shader-管线与-glsl)。

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [scene2d.hpp](../../include/vk_window_lib/scene2d.hpp)

### 绘制图形与轮廓

**修改示例**　组合边框、独立圆角、三角形、线段与圆形标记。

替换 `draw` 的函数体，捕获列表改为 `[]`

```cpp
const vk_window_lib::Canvas::Border border{vk_window_lib::color_blue, 2};
const vk_window_lib::Canvas::CornerRadii corners{16, 16, 4, 4};
frame.DrawRoundedRect({20, 20, 220, 140}, corners, vk_window_lib::color_gray_100, border);
frame.DrawRoundedOutline({40, 40, 64, 64}, 8, vk_window_lib::color_blue, 2);
frame.DrawTriangle({60, 54}, {88, 72}, {60, 90}, vk_window_lib::color_blue);
frame.DrawLine({40, 130}, {220, 130}, vk_window_lib::color_black, 2);
frame.DrawCircle({130, 130}, 6, vk_window_lib::color_red);
frame.DrawCircleOutline({130, 130}, 10, vk_window_lib::color_red);
```

**接口与约束**

矩形可以填色、向内描边，也可以同时填色和描边。画圆角矩形时，传入一个半径即可让四角同样圆，也可以分别指定四个角。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawRect(Rect rect, Color fill, Canvas::Border border = {color_transparent, 0})` | 填充矩形。正数 `border.width` 表示向内绘制指定逻辑宽度的边框。 |
| `void DrawRoundedRect(Rect rect, float radius, Color fill, Canvas::Border border = {color_transparent, 0})` | 填充四角使用同一半径的圆角矩形，可选向内边框。 |
| `void DrawRoundedRect(Rect rect, Canvas::CornerRadii radii, Color fill, Canvas::Border border = {color_transparent, 0})` | 接受 `CornerRadii`，四角可分别指定半径。 |
| `void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1)` | 只绘制统一圆角半径的内侧轮廓，宽度默认一个逻辑点。 |
| `void DrawRoundedOutline(Rect rect, Canvas::CornerRadii radii, Color color, float thickness = 1)` | 绘制内侧轮廓，四角半径可分别指定。 |
| `void DrawCircle(Point center, float radius, Color color)` | 绘制实心圆，圆心和半径保留逻辑亚像素精度。 |
| `void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1)` | 向内绘制圆形描边。零宽度跳过绘制，宽度达到半径时填满圆。 |
| `void DrawLine(Point from, Point to, Color color, float thickness = 1)` | 绘制圆端线段。`thickness` 是线条总宽度。两端重合时绘制圆点。 |
| `void DrawTriangle(Point a, Point b, Point c, Color color)` | 绘制抗锯齿实心三角形。顶点共线时无覆盖。 |

`Canvas::CornerRadii` 顺时针保存 `top_left`、`top_right`、`bottom_right` 和 `bottom_left`，均以逻辑点计，默认均为零。几何参数和变换后的坐标须有限且可表示。

`Canvas::Border` 包含 `color`（默认 `color_transparent`）和以逻辑点计的向内宽度 `width`（默认 1）。省略边框只绘制填充，传入 `{.color = outline}` 会绘制一个逻辑点宽的边框。

当合成变换为单位矩阵时，矩形和圆角轮廓的各条边对齐到最近的物理像素。其他变换保留亚像素坐标。矩形的填充延伸至外缘，半透明内边框叠加在填充之上，全透明内边框会完整露出填充。

像素对齐后、应用帧变换前，每个圆角半径和边框宽度最多取矩形短边的一半。

| 参数（其他参数有效） | 零 | 负值 |
| --- | --- | --- |
| `DrawRect`、`DrawRoundedRect`、`DrawRoundedOutline` 的宽或高 | 跳过绘制 | 抛出 `ArgumentError` |
| 矩形边框宽度 / 圆角半径 | 省略边框 / 使用直角 | 抛出 `ArgumentError` |
| 线段宽度 | 跳过绘制 | 抛出 `ArgumentError` |
| 圆半径 / 圆形描边宽度 | 跳过绘制 | 抛出 `ArgumentError` |

### 绘制三次贝塞尔曲线

**修改示例**　用鼠标控制第一个控制点。最后一个参数限制最大细分段数。

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
frame.DrawCubicBezier({20, 180}, pointer, {280, 20}, {360, 180}, vk_window_lib::color_blue, 4, 128);
```

**接口与约束**

绘制三次贝塞尔曲线时，以逻辑点给出两个端点与两个控制点。也可以在同一条曲线上求点，用作沿路径移动时的位置。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness = 1, int segments = 32)` | 绘制圆头曲线，连接和自交处只叠加一次笔画不透明度。粗细为零时跳过。粗细为负或 `segments < 1` 抛出 `ArgumentError`。按弦误差 1/64 像素估算所需分段数，上限取 `segments` 与 2048 中较小值。上限过低时实际误差可能更大。 |

一条曲线的所有线段属于同一次绘制，任一段的参数错误都会回滚整条曲线。

要取得同一条曲线上某个位置的坐标，调用 `CubicBezierPoint`。[曲线求值](#计算贝塞尔曲线上的点)

### 三角网格

**修改示例**　用四个共享顶点绘制两个三角形。需要贴图时捕获准备好的 TextureView 对象 view，作为第三个参数传入。顶点设为白色可保留纹理原色。

补充头文件 `<cstdint>`

替换 `draw` 的函数体，捕获列表改为 `[]`

```cpp
const vk_window_lib::Canvas::Vertex2D vertices[]{
    {{20, 20}, {0, 0}, vk_window_lib::color_red}, {{180, 20}, {1, 0}, vk_window_lib::color_green},
    {{180, 140}, {1, 1}, vk_window_lib::color_blue}, {{20, 140}, {0, 1}, vk_window_lib::color_white}};
const std::uint32_t indices[]{0, 1, 2, 0, 2, 3};
frame.DrawMesh2D(vertices, indices);
```

**接口与约束**

绘制带顶点色或自定义纹理坐标的图形时，可以提交三角形网格。每个 `Canvas::Vertex2D` 包含逻辑点位置 `position`、归一化纹理坐标 `uv` 和默认白色的非预乘 sRGB 颜色 `color`。顶点颜色在线性空间中插值。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices = {}, const std::optional<TextureView>& texture = std::nullopt)` | 按当前变换和裁剪绘制三角形。每三个索引指定三个顶点，索引为空时依次使用连续顶点。绘制时复制几何数据并保留可选纹理，采样使用线性过滤和边缘钳制。省略纹理时使用白色。 |

用于组装三角形的元素数须为三的倍数，顶点数和索引数须分别能用 `int` 表示，每个索引都须指向已有顶点，违反要求时抛出 `ArgumentError`。传入的纹理须可在画布设备上采样。

### 混合模式

**修改示例**　只对第二个圆启用加法混合。换成 Multiply 可观察正片叠底效果。

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
const vk_window_lib::Canvas::BlendMode saved = frame.GetBlendMode();
frame.DrawCircle({100, 100}, 60, vk_window_lib::color_red);
frame.SetBlendMode(vk_window_lib::Canvas::BlendMode::Additive);
frame.DrawCircle(pointer, 60, vk_window_lib::color_blue);
frame.SetBlendMode(saved);
```

**接口与约束**

如果只想改变一个图形的混合效果，先用 `GetBlendMode()` 保存当前模式，绘制后再恢复。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void SetBlendMode(Canvas::BlendMode mode)` | 为活动帧中后续的绘制选择混合模式。无效模式抛出 `ArgumentError`。 |
| `Canvas::BlendMode GetBlendMode() const` | 返回活动帧的混合模式。每帧开始时为 `BlendMode::Alpha`。 |

| `Canvas::BlendMode` | 在线性颜色空间中的效果 |
| --- | --- |
| `Alpha` | 使用预乘 alpha 将源颜色覆盖到目标上。 |
| `Additive` | 将预乘颜色与 alpha 分别相加，结果上限为一。 |
| `Multiply` | 设非预乘线性源色为 `S`、源不透明度为 `a`、目标中保存的颜色为 `D`。逐通道写入 `D × (1 − a + a × S)`，目标 alpha 保持不变。 |

### 变换栈

**修改示例**　将局部原点移到指针位置。ResetTransform 重置当前层，PopTransform 恢复保存的父层。

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
frame.PushTransform(vk_window_lib::Transform2D::Translation(pointer.x, pointer.y));
frame.DrawRect({-20, -10, 40, 20}, vk_window_lib::color_blue);
const vk_window_lib::Point center = frame.GetTransform().ToTransformed({0, 0});
frame.ResetTransform();
frame.DrawCircle(center, 4, vk_window_lib::color_white);
frame.PopTransform();
```

**接口与约束**

变换决定后续图形画在哪里，裁剪矩形始终用绘制目标的逻辑坐标。比如绘制滚动列表时，可以固定列表的裁剪区域，只平移里面的各行。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | 保存当前变换，再将传入变换右乘到当前矩阵上。平移量使用逻辑点。 |
| `Transform2D GetTransform() const` | 返回当前变换，每帧初始为单位变换。 |
| `void PopTransform()` | 恢复最近保存的变换，空栈抛出 `StateError`。 |
| `void ResetTransform()` | 将当前变换恢复为单位矩阵。已保存的各层仍可用 `PopTransform` 恢复。 |

### 裁剪矩形

**修改示例**　让子区域受父区域限制，画完恢复父区域，最后清除用户裁剪。所有裁剪矩形都用目标坐标。

替换 `draw` 的函数体，捕获列表改为 `[&pointer]`

```cpp
frame.SetScissor({20, 20, 180, 120});
frame.PushScissor({60, 40, 180, 80});
frame.DrawCircle(pointer, 60, vk_window_lib::color_blue);
frame.PopScissor();
frame.DrawCircleOutline(pointer, 60, vk_window_lib::color_red);
frame.ClearScissor();
```

**接口与约束**

绘制嵌套面板时，进入子面板前调用 `PushScissor`，画完后调用 `PopScissor`。这样子面板的绘制范围不会超出父面板的裁剪区。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void SetScissor(Rect rect)` | 在本帧重绘区内替换当前裁剪。矩形使用目标逻辑坐标，不受当前变换影响。空裁剪区排除所有绘制。 |
| `void PushScissor(Rect rect)` | 保存当前裁剪区，并与传入的目标坐标矩形取交集。 |
| `void PopScissor()` | 恢复最近保存的裁剪区，空栈抛出 `StateError`。 |
| `void ClearScissor()` | 将当前裁剪区恢复成本帧重绘区，裁剪栈中保存的区域仍可恢复。 |

裁剪矩形与重绘区域采用相同的像素取整和裁切规则。任一边长为零时，普通绘制均被裁掉。负边长或非有限边界抛出 `ArgumentError`。`ClearTargetRegion` 忽略用户裁剪。

## 字体与文字

### 在圆点旁绘制 UTF-8 文字

在 `<optional>` 后加上 `#include <string_view>`。在循环内声明 `pointer` 之后、定义 `draw` 之前插入下列代码。每轮检查也能覆盖窗口移到不同缩放比例显示器的情况。

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
const vk_window_lib::TextFont font{.size = 18};
const std::string_view label = "Pointer";

if (!canvas.IsFontCached(label, font)) canvas.CacheText(label, font);
```

把捕获列表改为 `[&pointer, &font, &label]`，在 `draw` 内的 `DrawCircle` 后追加这一行。宽度 160 用于对齐，需要裁剪时另设裁剪矩形。

```cpp
frame.DrawText({pointer.x + 14, pointer.y - 9}, 160, label, vk_window_lib::color_blue, font);
```

改成[用户输入的文字](examples/text-input.md)时，把 `std::string` 放在 `Run` 外，每轮追加一次已提交的文字，再检查完整字符串。`DrawText` 不会替你缓存缺失字形。

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

文字绘制分两步。先在画布空闲时用 `CacheText` 准备字形，再在活动帧中用 `DrawText` 绘制。每个窗口为其默认字体维护独立的字形缓存。

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### 配置默认字体

**修改示例**　启动时加载默认字体并增大图集页。路径留空使用系统界面字体。提前加载字体后仍需调用 CacheText。

构造窗口前，设置 [`options` 的字段](#按目标修改示例)

```cpp
options.font.path = "ui.ttf";
options.font.atlas_size = 2048;
options.font.eager = true;
```

**接口与约束**

创建窗口前用 `Window::Options::font` 设置默认字体。路径留空时使用系统界面字体。

| `Canvas::Font` 字段与默认值 | 说明 |
| --- | --- |
| `std::string path` | 可选字体文件路径。空路径选择系统界面字体。显式指定的文件无法加载时，在加载字体时抛出 `FontLoadError`。路径中不得包含 NUL。 |
| `int atlas_size = 1024` | 单通道正方形图集页的边长，单位为像素，最小 16。 |
| `bool eager = false` | 设为 true 时在创建窗口时加载字体，否则首次需要时加载。 |

### 加载与共享字体

**修改示例**　在帧之间保留独立的字体缓存。同设备的预览窗口可以复用同一字体句柄，仍需按预览窗口的像素字号检查缓存。

`app.Run` 前

```cpp
const vk_window_lib::Canvas::FontFace face = window.GetCanvas().LoadFont("");
const vk_window_lib::TextFont font{.size = 20, .face = face};
```

读完事件后、声明 pointer 前

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();

if (!canvas.IsFontCached("Preview", font)) canvas.CacheText("Preview", font);
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &font]`

```cpp
frame.DrawText(pointer, 180, "Preview", vk_window_lib::color_blue, font);
```

**接口与约束**

需要独立缓存时，调用 `canvas.LoadFont(path)`，并在缓存、测量与绘制时通过 `TextFont` 传入返回的字体句柄。

| `Canvas` 成员 | 说明 |
| --- | --- |
| `FontFace LoadFont(std::string_view path, int atlas_size = 1024)` | 在画布空闲时加载字体，并为它建立独立的字形缓存。空路径选择系统界面字体。路径含 NUL 或图集页边长小于 16 像素时抛出 `FontConfigurationError`，字体无法加载时抛出 `FontLoadError`。 |

| `Canvas::FontFace` 成员 | 说明 |
| --- | --- |
| `FontFace(const FontFace&) noexcept` | 与原句柄共享字体及字形缓存。 |
| `FontFace& operator=(const FontFace&) noexcept` | 释放当前引用，改为共享传入的字体与缓存。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回创建设备。跨窗口复用字体前可用 `IsSameDevice` 检查设备归属。 |

复制 `FontFace` 会共享同一份缓存并持有图形设备，最后一个句柄释放时也会释放该缓存。同一设备上的其他画布可在像素字号匹配时复用这些字形。传入另一设备上的字体句柄会抛出 `DeviceMismatchError`。

### 选择字体与字号

**修改示例**　统一设置逻辑字号，缓存和绘制共用同一个 TextFont。

`app.Run` 前

```cpp
const vk_window_lib::TextFont font{.size = 28};
```

读完事件后、声明 pointer 前

```cpp
if (!window.GetCanvas().IsFontCached("Title", font)) window.GetCanvas().CacheText("Title", font);
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &font]`

```cpp
frame.DrawText(pointer, 200, "Title", vk_window_lib::color_blue, font);
```

**接口与约束**

缓存、测量和绘制同一段文字时，使用相同的 `TextFont` 设置。要使用已加载的字体，将字体句柄赋给 `face`。

| `TextFont` 字段与默认值 | 说明 |
| --- | --- |
| `float size = 16` | 逻辑点字号。须为有限正数，按当前缩放取整后须在 1 至 16384 像素之间，否则抛出 `FontConfigurationError`。 |
| `std::optional<Canvas::FontFace> face{}` | 留空时使用窗口字体。显式指定的字体须与画布属于同一设备。 |

缓存采用的像素字号为 `floor(font.size × display_scale + 0.5)`。即使文字为空也要校验字号。窗口缩放比改变后应重新检查缓存。

### 缓存与移除字形

**修改示例**　按当前缩放比例准备计数器数字。按 F3 移除这组字形并跳过本轮绘制。删除共用字形也会影响其他标签。

补充头文件 `<string_view>`

`app.Run` 前

```cpp
const vk_window_lib::TextFont font{.size = 22};
const std::string_view digits = "0123456789";
```

读完事件后、声明 pointer 前

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F3).pressed)
{
    canvas.RemoveTextCache(digits, font);
    return true;
}

if (!canvas.IsFontCached(digits, font)) canvas.CacheText(digits, font);
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &font]`

```cpp
frame.DrawText(pointer, 120, "100", vk_window_lib::color_blue, font);
```

**接口与约束**

按实际字号缓存整段文字。绘制需要相应的码点和排版后的字形，多行文本还需要换行标记。整段缓存也能涵盖连字、依上下文变化的字形和回退字体。新文字只用到已有的缓存键时，可以直接复用，示例程序的十进制计数器就是这样绘制的。

| `Canvas` 成员 | 说明 |
| --- | --- |
| `void CacheText(std::string_view text, const TextFont& font)` | 在画布空闲时准备整个 UTF-8 文本所需的码点字形、排版字形和亚像素相位。单页放不下一个字形位图或达到字体注册数量上限时抛出 `FontCapacityError`。准备失败时保留先前已发布的缓存。 |
| `bool IsFontCached(std::string_view text, const TextFont& font)` | 在画布空闲时检查整个文本所需的字形是否都已准备。字号与设备校验通过后，空文本返回 true。 |
| `void RemoveTextCache(std::string_view text, const TextFont& font)` | 在画布空闲时移除该像素字号对应的文本字形键。共享这些键的其他文本也会受影响。移除该字号的所有缓存键后释放其图集页。部分移除保留图集页原有的排布。 |

图集页按需分配。缓存其他文本或像素字号时，已有字形都会保留。移除某个像素字号的全部缓存键会释放该字号的图集页。默认字体的缓存归窗口所有。

`CacheText`、`IsFontCached`、`RemoveTextCache` 和 `DrawText` 均将 LF（`\n`）和 CRLF（`\r\n`）识别为一次换行，两者共用换行缓存键。单独的 `\r` 保留在行内。非法 UTF-8 解码为 `U+FFFD`，绘制该字符同样须显式准备字形。`MeasureText` 测量单行文字。

缓存时如果字体无法提供所需字形，会抛出 `GlyphUnavailableError`。若绘制时收到 `GlyphCacheMissError`，请取消本帧或让异常传出回调，再在画布空闲时缓存整段文字并重试。

### 用 `MeasureText` 测量文字

**修改示例**　让可见字形在鼠标位置垂直居中。每次测量一行，只需排版宽度时省略最后一个参数。

补充头文件 `<string_view>`

读完事件后、声明 pointer 前

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
const vk_window_lib::TextFont font{.size = 24};
const std::string_view label = "Center";

if (!canvas.IsFontCached(label, font)) canvas.CacheText(label, font);

const vk_window_lib::Canvas::TextMetrics metrics = canvas.MeasureText(label, font, true);
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &metrics, &font, &label]`

```cpp
const float y = pointer.y - metrics.ascent - (metrics.ink_top + metrics.ink_bottom) * 0.5f;
frame.DrawText({pointer.x - metrics.width * 0.5f, y}, metrics.width, label, vk_window_lib::color_blue, font);
```

**接口与约束**

测量文字在画布空闲时进行，绘制已准备的文字则在活动帧内进行。并排摆放标签时，可以用排版宽度计算下一个标签的起点。需要按字形实际可见的范围对齐时，先缓存字形，再用 `include_ink = true` 调用 `MeasureText`。

| `Canvas` 成员 | 说明 |
| --- | --- |
| `Canvas::TextMetrics MeasureText(std::string_view text, const TextFont& font, bool include_ink = false)` | 画布空闲时按单行测量。取得排版宽度和行度量无需缓存字形。传入 `include_ink = true` 时如缺少缓存会抛出 `GlyphCacheMissError`。多行标签请逐行测量。 |

| `Canvas::TextMetrics` 字段 | 说明 |
| --- | --- |
| `float width = 0.0f` | 一行文字的排版前进宽度，以逻辑点计。 |
| `float ascent = 0.0f` | 基线上方的上升量。 |
| `float descent = 0.0f` | 基线下方的下降量。 |
| `float line_gap = 0.0f` | 行与行之间附加的间隙。 |
| `float ink_top = 0.0f` | 可见字形墨迹上边界相对基线的偏移，向下为正。 |
| `float ink_bottom = 0.0f` | 同一坐标系下的墨迹下边界。不请求墨迹范围或该行无墨迹时，两项均为零。 |

墨迹相对基线的纵向范围是 `[ink_top, ink_bottom)`，高度为 `ink_bottom - ink_top`。

### 绘制已缓存的文字

**修改示例**　在宽 280 个逻辑点的区域内居中显示两行文字，增加行距。换行符与完整字符串一起缓存。

补充头文件 `<string_view>`

读完事件后、声明 pointer 前

```cpp
const std::string_view label = "First line\nSecond line";
const vk_window_lib::TextFont font{.size = 20};
vk_window_lib::Canvas& canvas = window.GetCanvas();

if (!canvas.IsFontCached(label, font)) canvas.CacheText(label, font);
```

替换 `draw` 的函数体，捕获列表改为 `[&font, &label]`

```cpp
frame.DrawText({20, 20}, 280, label, vk_window_lib::color_blue, font, vk_window_lib::Canvas::Align::Center, 1.25f);
```

**接口与约束**

将已准备的文字和 `TextFont` 传给 `frame.DrawText`。[缓存与移除字形](#缓存与移除字形) · [文字测量](#用-measuretext-测量文字)

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font, Canvas::Align align = Canvas::Align::Left, float line_spacing = 1)` | 即使被裁剪或完全透明，也会在录制前校验所有行。所需字形尚未缓存时抛出 `GlyphCacheMissError`。从 `top_left` 开始绘制，仅按显式换行符分行。`alignment_width` 按逻辑点决定水平对齐范围。超出范围的文字可用裁剪矩形截断。 |

`Canvas::Align` 分别决定每一行的水平位置。`Left` 左对齐，`Center` 居中，`Right` 右对齐。

首行基线位于 `top_left.y + ascent`，后续基线每行增加 `(ascent + descent + line_gap) × line_spacing`，逐行对齐到物理像素。对齐宽度为负或行距倍数非有限时抛出 `ArgumentError`。对齐枚举无效或有限的行距倍数小于等于零时抛出 `FontConfigurationError`。

示例 · [缓存并绘制输入文字](examples/text-input.md)

## CPU 图像

### 加载图片并显示在圆点下方

在 application 头文件后引入 `<vk_window_lib/texture.hpp>`，将 `photo.png` 放在程序的工作目录。创建窗口后、进入 `app.Run` 前插入以下代码。

```cpp
const vk_window_lib::Image image = vk_window_lib::Image::Load("photo.png");
const vk_window_lib::Texture texture = window.GetDevice().CreateTexture(image);
```

将捕获列表改为 `[&pointer, &texture]`。在 `DrawCircle` **之前**插入下面这行，让圆点显示在图片上方。目标矩形会将图片拉伸至 320 × 180 个逻辑点。

```cpp
frame.DrawTexture({20, 20, 320, 180}, texture);
```

大图可在循环外创建[后台加载任务](#后台解码图像)。绘制前调用 `TryTake()`，任务尚未完成时用带超时的等待，以便继续轮询。取得图像后在设备所属线程上传。

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

`Image` 在 CPU 内存中保存可编辑的像素。将像素上传到 `Texture` 后，就可以在多帧中复用同一张纹理。每次绘制时再指定它在画布上的位置、大小和采样方式。

[image.hpp](../../include/vk_window_lib/image.hpp)

### 加载与解码图像

**修改示例**　从内存解码图像。这里用 EncodePng 生成示例字节，实际使用时可以直接把已有的编码数据传给 Decode。

补充头文件 `<cstdint>`、`<vector>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::Image source{{1, 1}, {255, 128, 0, 255}};
const std::vector<std::uint8_t> encoded = source.EncodePng();
const vk_window_lib::Image decoded = vk_window_lib::Image::Decode(encoded);
const vk_window_lib::Texture texture = window.GetDevice().CreateTexture(decoded);
```

替换 `draw` 的函数体，捕获列表改为 `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 160}, texture);
```

**接口与约束**

上传纹理前，可以用 `Image` 在 CPU 内存中编辑像素。`PixelSize size{}` 给出物理像素宽高，`std::vector<std::uint8_t> rgba8` 持有从左上角开始、按行紧密排列的像素。每个像素依次存放非预乘 sRGB 红、绿、蓝和线性 alpha。复制图像会复制像素数据。这些操作无需窗口或图形设备。

| `Image` 成员 | 说明 |
| --- | --- |
| `static Image Load(std::string_view path)` | 打开文件，用平台解码器读取第一张图像并应用方向元数据。路径为空或含 NUL 时抛出 `ArgumentError`。 |
| `static LoadTask LoadAsync(std::string path)` | 接收路径副本，在后台线程调用 `Image::Load`。路径校验或解码失败时，在取结果时抛出异常。 |
| `static Image Decode(std::span<const std::uint8_t> encoded)` | 从内存中的编码字节读取第一张图像，方向处理与文件加载相同。输入为空时抛出 `ArgumentError`。返回值持有独立的像素数据。 |

### 后台解码图像

**修改示例**　让异步任务跨帧存活。非阻塞地查询，完成后只上传一次，再恢复事件驱动等待。按回车则主动等待完成，这会阻塞界面。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
vk_window_lib::Image::LoadTask task = vk_window_lib::Image::LoadAsync("photo.png");
vk_window_lib::Texture texture;
```

读完事件后、声明 pointer 前

```cpp
if (task.IsValid() && input.GetSnapshot().GetState(vk_window_lib::Input::Key::Enter).pressed)
{
    texture = window.GetDevice().CreateTexture(task.Wait());
}
else if (task.IsValid() && task.IsReady())
{
    const std::optional<vk_window_lib::Image> loaded = task.TryTake();

    if (loaded) texture = window.GetDevice().CreateTexture(*loaded);
}
```

替换 `draw` 的函数体，捕获列表改为 `[&texture]`

```cpp
if (texture.IsValid()) frame.DrawTexture({20, 20, 320, 180}, texture);
```

替换两个等待分支，保留 return true

```cpp
if (task.IsValid() || result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);

else app.WaitEvents();
```

**接口与约束**

`Image::LoadAsync` 返回的任务只能移动。结果只能取一次。在设备所属线程另行调用 `device.CreateTexture(image)` 上传，上传失败时仍可复用原图像。

| `Image::LoadTask` 成员 | 说明 |
| --- | --- |
| `LoadTask() noexcept` | 构造空任务。 |
| `LoadTask(LoadTask&& other) noexcept` | 隐式移动构造，转移 `other` 的任务所有权，使其变为空任务。 |
| `LoadTask& operator=(LoadTask&& other) noexcept` | 隐式移动赋值，转移 `other` 的任务所有权并替换当前任务。释放未完成的当前任务时可能阻塞。 |
| `~LoadTask()` | 隐式析构函数，释放任务。销毁未完成后台解码的最后一个持有者时，可能阻塞至解码结束。 |
| `bool IsValid() const noexcept` | 返回任务是否仍持有可取出的解码结果，尚在解码的任务也返回 true。 |
| `bool IsReady() const` | 解码结束时返回 true，包括解码失败的情况。任务为空或已取走结果时抛出 `StateError`。查询会立即返回，解码错误留到取结果时抛出。 |
| `Image Wait()` | 等待并取走解码结果。解码错误在这里抛出并消耗任务。空任务或已取走的任务抛 `StateError`。 |
| `std::optional<Image> TryTake()` | 仍在解码时返回 `nullopt`，就绪后与 `Wait()` 相同。 |

### 裁切、缩放与保存 PNG

**修改示例**　从左上角裁出最大正方形，缩放并导出缩略图。SavePng 会替换目标位置的同名文件。

补充头文件 `<algorithm>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::Image photo = vk_window_lib::Image::Load("photo.png");
const int side = std::min(photo.size.width, photo.size.height);
const vk_window_lib::Image thumbnail = photo.Crop({0, 0, side, side}).ResizeNearest({96, 96});
thumbnail.SavePng("thumbnail.png");
```

**接口与约束**

`Crop` 和 `ResizeNearest` 都会返回新图像。要在内存中取得 PNG 数据，用 `EncodePng`，要写入文件则用 `SavePng`。

| `Image` 成员 | 说明 |
| --- | --- |
| `Image Crop(PixelRegion region) const` | 将源图中的非空像素矩形复制到同尺寸的新图像中。区域为空或越界时抛出 `ArgumentError`。 |
| `Image ResizeNearest(PixelSize destination) const` | 按每个目标像素的中心取最近的源像素，返回指定尺寸的新图像。 |
| `std::vector<std::uint8_t> EncodePng() const` | 将像素编码为 PNG 并返回编码字节。 |
| `void SavePng(std::string_view path) const` | 在目标目录写入临时 PNG 文件，成功关闭临时文件后替换目标文件。路径为空或含 NUL 时抛出 `ArgumentError`。 |

裁切、缩放和编码都要求宽高为正且 `宽 × 高 × 4 ≤ INT_MAX`，像素缓冲恰有 `宽 × 高 × 4` 字节。尺寸无效或缓冲大小不匹配时抛出 `ImageFormatError`。文件或编解码操作失败时抛出 `ImageError` 或其派生异常。上传结果时直接调用 `device.CreateTexture(image)`。

## 图形设备

### 打开共享图形设备的预览窗口

在原窗口声明后插入以下代码。两个窗口各有自己的事件队列和画布。指定相同的设备后，它们可以共用纹理、着色器和显式加载的字体。

```cpp
vk_window_lib::Window::Options options;
options.title = "Preview";
options.device = window.GetDevice();
vk_window_lib::Window preview(options);
```

仍然只调用一次 `app.Run`。保留原来的 `result` 声明，用下面的代码替换其后的两个等待分支。两个窗口都使用主窗口的鼠标坐标，关闭任一窗口都会结束示例。[在窗口间共享纹理](examples/shared-device.md)

```cpp
while (const std::optional<vk_window_lib::Input::Event> event = preview.GetInput().NextEvent())
{
    if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
}

const vk_window_lib::FrameResult previewResult = preview.GetCanvas().Render(draw);

if (result == vk_window_lib::FrameResult::Submitted && previewResult == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

else app.WaitEvents(1.0 / 60.0);
```

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

纹理、着色器和字体句柄都属于创建它们的图形设备。多个窗口使用同一个 `GraphicsDevice` 时可以共享这些资源。

[graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### 取得与共享设备

**修改示例**　替换窗口时可以保留设备。句柄有效与设备可用要分开判断。记录设备代次，便于追踪资源归属。

补充头文件 `<iostream>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();

if (!device.IsValid()) return 1;

if (device.GetStatus() == vk_window_lib::GraphicsDevice::Status::Lost) return 2;

if (!device.IsUsable()) return 1;

std::cout << "Device " << device.GetGeneration() << '\n';
```

**接口与约束**

`GraphicsDevice` 是可复制、可移动的共享句柄，默认构造得到空句柄。窗口创建完成后，用 `GetDevice()` 按值取得该窗口的设备。有效句柄可以比窗口存活更久。

| `GraphicsDevice` 成员 | 说明 |
| --- | --- |
| `GraphicsDevice() noexcept` | 构造空句柄。 |
| `bool IsValid() const noexcept` | 检查句柄是否引用设备资源。设备丢失后，句柄仍可能有效。 |
| `bool IsUsable() const noexcept` | `GetStatus()` 为 `Ready` 时返回 true。 |
| `Status GetStatus() const noexcept` | 返回底层设备的当前状态。 |
| `std::uint64_t GetGeneration() const noexcept` | 返回设备代次标识，空句柄返回零。 |
| `bool IsSameDevice(const GraphicsDevice& other) const noexcept` | 检查两个句柄是否引用同一个设备。两个空句柄也返回 false。 |

| `GraphicsDevice::Status` | 说明 |
| --- | --- |
| `Unavailable` | 句柄为空，或设备资源当前无法提交工作。 |
| `Ready` | 设备、共享管线及上传上下文可用。 |
| `Lost` | Vulkan 报告设备丢失。须在新设备上重建受影响的窗口和 GPU 资源。 |

构造第二个窗口前可通过 `Window::Options::device` 指定共享设备。留空时由运行环境自动复用或创建设备。

示例 · [跨窗口共享纹理](examples/shared-device.md)

### 检查资源归属与采样条件

**修改示例**　采样可选资源前检查设备归属和可读状态。写入尚未结束时跳过该纹理。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
```

替换 `draw` 的函数体，捕获列表改为 `[&device, &texture]`

```cpp
if (device.IsSameDevice(texture.GetDevice()) && device.CanSample(texture))
{
    frame.DrawTexture({20, 20, 160, 80}, texture);
}
```

**接口与约束**

纹理、视图、已编译着色器及字体句柄都能用 `device.IsSameDevice(resource.GetDevice())` 检查设备归属。在所属线程用 `CanSample` 查询纹理此刻的可采样状态，实际录制采样时会再次校验。

网格、纹理、九宫格或着色器命令录制采样后，要等所有读取该资源的帧提交或取消，才能写入。此限制适用于其他窗口和同一资源的所有句柄。期间调用 `Texture::Update` 或向该目标离屏绘制会抛出 `StateError`。同一帧需要两个版本时请使用不同纹理。

| `GraphicsDevice` 成员 | 说明 |
| --- | --- |
| `bool CanSample(const TextureView& texture) const` | 当且仅当该设备可用、资源属于该设备、像素已经提交且没有活动写入者时返回 true。空句柄或不同设备返回 false。 |

### 查询上传计数

**修改示例**　测量一次上传前后的字节数、批次和等待时间。计数也包含共享设备的其他窗口。

补充头文件 `<iostream>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
const vk_window_lib::GraphicsDevice::UploadStats before = device.GetUploadStats();
vk_window_lib::Texture texture = device.CreateTexture(image);
const vk_window_lib::GraphicsDevice::UploadStats after = device.GetUploadStats();
std::cout << after.texture_upload_bytes - before.texture_upload_bytes << " bytes, "
          << after.upload_submissions - before.upload_submissions << " batches, "
          << after.upload_wait_ms - before.upload_wait_ms << " ms\n";
```

替换 `draw` 的函数体，捕获列表改为 `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 80}, texture);
```

**接口与约束**

引用同一设备的句柄读取同一组计数。对同一设备的两次读数取差，即可统计这段时间内该设备所有窗口、字形图集与纹理的上传工作。

| `GraphicsDevice` 成员 | 说明 |
| --- | --- |
| `UploadStats GetUploadStats() const` | 在设备所属线程读取累计上传计数。设备丢失后仍可读取，空句柄抛出 `StateError`。 |

| `GraphicsDevice::UploadStats` 字段 | 说明 |
| --- | --- |
| `std::uint64_t texture_upload_bytes = 0` | 写入上传暂存区的字节数，含对齐填充。 |
| `std::uint64_t upload_submissions = 0` | 已提交的上传批次数。 |
| `double upload_wait_ms = 0` | 等待上传栅栏的时间，单位为毫秒。 |

## 纹理与离屏绘制

### 缓存静态背景或导出 PNG

在 application 头文件后引入 `<vk_window_lib/texture.hpp>`。在 `app.Run` 前创建一张 256 × 256 像素的离屏纹理。绘制使用逻辑点，所以要把像素边长除以窗口缩放比例。

```cpp
vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
const float side = 256.0f / window.GetDisplayScale();
const vk_window_lib::FrameResult painted = window.GetCanvas().Render(layer, [side](vk_window_lib::Frame& frame) {
    frame.DrawRect({0, 0, side, side}, vk_window_lib::color_gray_100);
});

if (painted != vk_window_lib::FrameResult::Submitted) return 1;
```

将原来的捕获列表改成 `[&pointer, &layer]`，在 `DrawCircle` 前插入 `frame.DrawTexture({20, 20, 256, 256}, layer);`。如需导出一次，在上述提交检查之后、`Run` 之前加上 `layer.ReadPixels().SavePng("layer.png");`。文件只包含离屏图层。[复用缓存图层](examples/cached-layer.md) · [隐藏窗口导出图片](examples/readback.md)

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

用 `Texture` 存放上传的像素，用 `RenderTexture` 保存离屏绘制结果。两者都能通过 `TextureView` 采样。

[texture.hpp](../../include/vk_window_lib/texture.hpp) · [graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [drawing.hpp](../../include/vk_window_lib/drawing.hpp)

### 创建与上传纹理

**修改示例**　上传紧密排列的 RGBA8 字节并生成多级纹理。使用文件时可换成 `device.LoadTexture("photo.png", true)`。不指定 source_pixels 才允许采样其他层级。

补充头文件 `<cstdint>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const std::uint8_t rgba[]{255, 0, 0, 255, 0, 0, 255, 255};
const vk_window_lib::Texture texture = device.CreateTexture({2, 1}, rgba, true);
```

替换 `draw` 的函数体，捕获列表改为 `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 80}, texture);
```

**接口与约束**

内存中已有 RGBA 像素时，用 `CreateTexture` 上传。图像来自文件时，可以直接用 `LoadTexture`。创建或接收 `Texture` 值需包含 `<vk_window_lib/texture.hpp>`。上传在设备所属线程进行，纹理尺寸和更新区域都以物理像素计。

颜色纹理在 GPU 上使用预乘线性 RGBA16。纹理过滤和 mipmap 生成会按不透明度加权颜色，避免透明像素产生彩边。不计暂存区和其他 mip 层，GPU 基础层每像素占 8 字节，默认保留的原始 RGBA8 副本在 CPU 上每像素占 4 字节。

两个 `CreateTexture` 重载和 `LoadTexture` 都可以在 mipmap 参数之后传入 `GraphicsDevice::TextureReadback`。现有调用沿用 `Exact`。主要用于绘制的纹理可以用 `device.CreateTexture(image, false, GraphicsDevice::TextureReadback::Gpu)` 省去 CPU 副本。这个选择对后续更新和所有视图都生效，不影响过滤和 mipmap 生成。

设备的资源创建与加载函数须在所属线程调用（`ThreadError`），句柄须非空（`StateError`）且设备须可用（`DeviceUnavailableError`）。纹理尺寸或上传字节数无效时抛出 `TextureUsageError`。

| `GraphicsDevice` 成员 | 说明 |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | 上传从左上角开始、紧密排列的非预乘 sRGB RGBA8。尺寸须为正，字节数须等于 `width × height × 4`。`generate_mipmaps` 为 true 时生成 mipmap。须在可用设备的所属线程调用。 |
| `Texture CreateTexture(const Image& image, bool generate_mipmaps = false) const` | 上传图像的尺寸与 RGBA8 像素，参数校验与线程要求同上。 |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | 同步解码图像文件并上传。解码器读取第一张图像，应用方向元数据，并转为非预乘 sRGB RGBA8。须在可用设备的所属线程调用。 |
| `RenderTexture CreateRenderTexture(PixelSize size) const` | 在设备所属线程创建单级渲染目标。宽高须为正数且在设备支持的范围内。 |

### 更新纹理像素

**修改示例**　按空格替换左侧像素。在录制读取该纹理的绘制命令之前写入。

补充头文件 `<cstdint>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
```

读完事件后、声明 pointer 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::Space).pressed)
{
    const std::uint8_t green[]{0, 255, 0, 255};
    texture.Update({0, 0, 1, 1}, green);
}
```

替换 `draw` 的函数体，捕获列表改为 `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 80}, texture, {.filter = vk_window_lib::Canvas::Filter::Nearest});
```

**接口与约束**

`Texture` 是 GPU 像素及其创建设备的共享句柄。复制后共享像素和之后的更新。移动会转移句柄。`Reset()` 或析构会释放该句柄持有的引用，尚未完成的绘制可继续持有资源。

| `Texture` 成员 | 说明 |
| --- | --- |
| `Texture() noexcept` | 构造空句柄。 |
| `bool IsValid() const noexcept` | 检查句柄是否持有纹理资源。可通过 `GetDevice()` 取得其设备并查询设备状态。 |
| `explicit operator bool() const noexcept` | 等同于 `IsValid()`。 |
| `operator TextureView() const noexcept` | 隐式转换为同一资源的只读视图。视图可看到后续更新，原句柄调用 `Reset()` 后视图仍有效。 |
| `PixelSize GetSize() const` | 返回纹理像素尺寸。空句柄返回零尺寸。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回共享设备句柄。空纹理返回空设备。返回的句柄可在纹理销毁后继续使用。 |
| `void Update(PixelRegion region, std::span<const std::uint8_t> rgba8)` | 在设备所属线程用紧密排列的非预乘 sRGB RGBA8 覆盖非空区域，并重新生成已有的 mip 链。区域越界、为空或字节数不等于 `宽 × 高 × 4` 时抛出 `TextureUsageError`。空句柄或存在尚未提交的采样帧时抛出 `StateError`。已提交的绘制在队列中先于更新执行。 |
| `void Reset() noexcept` | 释放当前句柄对纹理和设备的引用，使其变为空句柄。 |

两个 `ReadPixels` 重载都遵循创建时选择的读回模式。[读回规则](#读回纹理与视图的像素)

### `RenderTexture` 离屏绘制目标

**修改示例**　用白色清空离屏目标，只画一次，再显示两份不同尺寸的图像。省略背景色时清为透明黑。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({128, 128});
const float side = 128.0f / window.GetDisplayScale();
const vk_window_lib::FrameResult painted = window.GetCanvas().Render(layer, vk_window_lib::color_white, [side](vk_window_lib::Frame& frame) {
    frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_blue);
});

if (painted != vk_window_lib::FrameResult::Submitted) return 1;
```

替换 `draw` 的函数体，捕获列表改为 `[&layer]`

```cpp
frame.DrawTexture({20, 20, 64, 64}, layer);
frame.DrawTexture({100, 20, 128, 128}, layer);
```

**接口与约束**

如果你想复用固定的网格或背景，可以先把它画进纹理，之后每一帧直接采样。需要给图层调色时，同一张纹理也可以作为着色器的输入。

| `RenderTexture` 成员 | 说明 |
| --- | --- |
| `RenderTexture() noexcept` | 构造空的目标句柄。用 `GraphicsDevice::CreateRenderTexture` 分配存储。 |
| `bool IsValid() const noexcept` | 检查是否持有目标。提交后用 `CanSample` 查询能否采样。 |
| `explicit operator bool() const noexcept` | 等价于 `IsValid()`。 |
| `operator TextureView() const noexcept` | 隐式转换为同一资源的只读视图。视图可看到后续更新，原句柄调用 `Reset()` 后视图仍有效。 |
| `PixelSize GetSize() const` | 返回目标物理像素尺寸，空句柄返回 `{0, 0}`。 |
| `GraphicsDevice GetDevice() const noexcept` | 返回创建设备，空目标返回空设备句柄。 |
| `void Reset() noexcept` | 释放当前引用。副本和视图继续持有共享目标。 |

用窗口的设备以物理像素为单位创建 `RenderTexture`。`canvas.Render(layer, draw)` 回调沿用该窗口的逻辑点缩放和字体缓存。每次离屏绘制默认清为透明背景，显式指定背景色用 `canvas.Render(layer, background, draw)`。

离屏调用返回 `Submitted` 或 `Cancelled`，失败时也可以抛出异常。提交成功会替换图层已有的像素。取消后，上一次已提交的图像重新可用。新目标需要先提交一次离屏帧才能采样或读回。从正在写入的目标采样、同时开启第二个写入者、写入尚未提交的帧正在采样的资源，均抛 `StateError`。跨设备使用抛 `DeviceMismatchError`。

提交后，可以在设备线程读回像素，也可以把图层传给另一条绘制命令。[纹理读回](#读回纹理与视图的像素) · [绘制纹理](#纹理采样)

示例 · [绘制离屏纹理](examples/render-texture.md) · [刷新窗口时复用缓存图层](examples/cached-layer.md)

### 使用纹理视图

**修改示例**　重置可写句柄后保留只读采样能力。视图持有资源引用，能看到通过其他句柄进行的更新。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
const vk_window_lib::TextureView view = texture;
texture.Reset();
```

替换 `draw` 的函数体，捕获列表改为 `[&device, &view]`

```cpp
if (view.IsValid() && device.CanSample(view)) frame.DrawTexture({20, 20, 160, 80}, view);
```

**接口与约束**

`TextureView` 持有上传纹理或离屏目标，可供纹理、网格和着色器绘制使用。已有视图能看到共享资源的后续变化。

| `TextureView` 成员 | 说明 |
| --- | --- |
| `TextureView() noexcept` | 创建空视图。可将 `Texture` 或 `RenderTexture` 赋给它以取得引用。 |
| `bool IsValid() const noexcept` | 检查是否持有资源。尚未首次提交的目标也能有有效视图。 |
| `PixelSize GetSize() const` | 返回基础层的像素尺寸。空视图返回 `{0, 0}`。 |
| `GraphicsDevice GetDevice() const noexcept` | 返回创建设备的共享句柄。空视图返回空设备。 |

### 纹理采样

**修改示例**　选择第二个纹素，顺时针旋转并使用最近邻放大。去掉 source_pixels 即可绘制整张图。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
```

替换 `draw` 的函数体，捕获列表改为 `[&texture]`

```cpp
vk_window_lib::Canvas::TextureOptions sampling;
sampling.source_pixels = vk_window_lib::PixelRect{1, 0, 1, 1};
sampling.rotation_degrees = 15;
sampling.filter = vk_window_lib::Canvas::Filter::Nearest;
sampling.tint = vk_window_lib::color_white;
frame.DrawTexture({60, 60, 120, 120}, texture, sampling);
```

**接口与约束**

在活动帧内，`DrawTexture(destination, texture)` 会把整张纹理画到目标矩形。目标矩形用逻辑点表示，纹理须属于当前窗口的设备。默认使用线性过滤，按纹理的原色绘制。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawTexture(Rect destination, const TextureView& texture, const Canvas::TextureOptions& options = {})` | 默认绘制整个源图。可传具名选项修改采样，例如 `{.filter = vk_window_lib::Canvas::Filter::Nearest}`。 |

绘制精灵图集时，用 `source_pixels` 按纹理像素选出其中一帧。放大像素画时，可以把过滤方式设为 `Canvas::Filter::Nearest`，让像素边缘保持清晰。

`DrawTexture` 和 `DrawNinePatch` 只要显式传入 `source_pixels`，即使覆盖整张图，也只采样第零级 mip。留空时才可使用 mip 链。裁切时采样范围从各边向内收半个纹素，某轴不足一个纹素宽时取其中点。

| `Canvas::TextureOptions` 字段 | 说明 |
| --- | --- |
| `std::optional<PixelRect> source_pixels{}` | 纹理像素中的浮点源区域，省略时取整张图像。源区域须完全位于纹理内，零尺寸跳过绘制，负尺寸抛 `ArgumentError`。 |
| `float rotation_degrees = 0.0f` | 绕目标矩形中心顺时针旋转的角度，默认为零。 |
| `Filter filter = Filter::Linear` | 默认为 `Canvas::Filter::Linear`。最近邻采样使用 `Canvas::Filter::Nearest`。其他枚举值抛出 `ArgumentError`。 |
| `Color tint = color_white` | 非预乘 sRGB 色调。绘制时先将 RGB 转为线性值再相乘，透明度单独相乘。 |

录制采样会持有纹理，在该帧提交或取消前禁止更新。[共享资源的读写限制](#检查资源归属与采样条件)

### 九宫格面板

**修改示例**　准备宽高至少为 25 像素的面板图片，四边各保留 12 像素，拉伸中心区域。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::Texture panel = window.GetDevice().LoadTexture("panel.png");
```

替换 `draw` 的函数体，捕获列表改为 `[&panel]`

```cpp
vk_window_lib::NinePatchOptions patch;
patch.insets = {12, 12, 12, 12};
frame.DrawNinePatch({20, 20, 320, 160}, panel, patch);
```

**接口与约束**

`NinePatchOptions` 默认使用整张纹理（`source_pixels = std::nullopt`）、零边距（`PatchInsets insets{}`）和白色调（`tint = color_white`）。空间足够时四角保持尺寸，四边沿单轴拉伸，中心沿两轴拉伸。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)` | 在活动帧中绘制九宫格。源矩形及其边距 `left`、`top`、`right`、`bottom` 都以纹理像素计。边距须非负，且各轴边距之和须能放进源矩形，源矩形须位于纹理内。在目标矩形上，各边宽度使用相同数值的逻辑点。空间不足时，该轴上两边的宽度等比缩小。 |

两种纹理绘制在源或目标任一边长为零时均会先校验再跳过绘制。负边长、源区域越界或边距无效抛出 `ArgumentError`。即使跳过绘制，纹理也须可采样。

### 读回纹理与视图的像素

**修改示例**　提交后读回中心 64 × 64 像素。省略矩形会读取整张图。也可通过 TextureView 执行相同操作。

补充头文件 `<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({128, 128});
const float side = 128.0f / window.GetDisplayScale();
const vk_window_lib::FrameResult painted = window.GetCanvas().Render(layer, vk_window_lib::color_white, [side](vk_window_lib::Frame& frame) {
    frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_blue);
});

if (painted != vk_window_lib::FrameResult::Submitted) return 1;
const vk_window_lib::TextureView view = layer;
const vk_window_lib::PixelSize size = view.GetSize();
view.ReadPixels({(size.width - 64) / 2, (size.height - 64) / 2, 64, 64}).SavePng("center.png");
```

**接口与约束**

在设备所属线程读回像素。`Exact` 模式的上传纹理从 CPU 副本返回最近上传或更新的 RGBA8 字节，包括完全透明像素的 RGB。画布、渲染纹理和 `Gpu` 模式的上传纹理读回时会等待 GPU 复制完成，并将预乘线性 RGBA16 转为非预乘 sRGB RGBA8。以 `Gpu` 模式上传时，完全透明像素的 RGB 会丢失，alpha 较小时 RGB 通道值可能有舍入误差。每次读回都返回独立的像素数据。

| `Texture` / `RenderTexture` / `TextureView` 成员 | 说明 |
| --- | --- |
| `Image ReadPixels() const` | 按物理像素读取完整的第零级 mip。只有 `Exact` 模式的上传纹理保证逐字节返回原始 RGBA8。 |
| `Image ReadPixels(PixelRegion region) const` | 读取第零级 mip 中的非空矩形，坐标原点为纹理左上角。返回图像的宽高与该区域相同。 |

像素区域无效时抛 `ArgumentError`，空句柄、活动写入者或缺少首次提交时抛 `StateError`，设备不可用时抛 `DeviceUnavailableError`。

示例 · [将离屏纹理保存为 PNG](examples/readback.md)

## `Shader` 管线与 GLSL

### 用 GLSL 绘制渐变背景

在 `app.Run` 前编译一次着色器，之后每帧都可复用。原生入口 `shade` 接收纹理坐标，返回非预乘的线性 RGBA。

```cpp
const vk_window_lib::Shader gradient = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        return vec4(uv.x, uv.y, 0.25, 1.0);
    }
)");
```

将捕获列表改为 `[&pointer, &gradient, &window]`，在 `DrawCircle` 之前插入以下两行。每次重绘都读取当前内容区尺寸，让渐变铺满窗口。

```cpp
const vk_window_lib::Size size = window.GetSize();
frame.DrawShader({0, 0, size.width, size.height}, gradient);
```

动态效果参考 [Shadertoy 时间和帧序号](examples/gradient.md)。图像滤镜参考[原生着色器参数](examples/grayscale.md)和[离屏图层](examples/layer-shader.md)。

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

用 `LoadShader` 加载一次文件，或将相同的源码字符串传给 `CreateShader`。复制得到的 `Shader` 句柄共享同一设备上的已编译管线。

[shader.hpp](../../include/vk_window_lib/shader.hpp) · [graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [drawing.hpp](../../include/vk_window_lib/drawing.hpp)

### 编译与加载着色器

**修改示例**　从 [raylib 示例](examples/load-shader.md) 取得 `auroras.fs`，在进入循环之前加载一次。传入特效参数前检查选中的入口格式。

`app.Run` 前

```cpp
const vk_window_lib::Shader effect = window.GetDevice().LoadShader("auroras.fs");

if (!effect.IsValid() || effect.GetFormat() != vk_window_lib::Shader::Format::Raylib) return 1;
```

替换 `draw` 的函数体，捕获列表改为 `[&effect]`

```cpp
frame.DrawShader({0, 0, 400, 240}, effect, vk_window_lib::Shader::Inputs{});
```

**接口与约束**

用 `CreateShader` 编译 GLSL 源码字符串，用 `LoadShader` 读取片元着色器文件。自定义顶点函数须通过 `CreateShader` 传入。

| `GraphicsDevice` 成员 | 说明 |
| --- | --- |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | 在设备所属线程编译以 `shade`、`main` 或 `mainImage` 为入口的 GLSL。省略顶点源码时使用标准顶点变换。 |
| `Shader CreateShader(std::string_view fragment, Shader::Format format, std::string_view vertex = {}) const` | 显式选择片元格式。入口不匹配时抛出 `ShaderError`。 |
| `Shader LoadShader(std::string_view path, Shader::Format format = Shader::Format::Auto) const` | 读取 UTF-8 片元着色器文件（可带 BOM）并调用 `CreateShader`。空路径或路径内含 NUL 时抛出 `ArgumentError`，读取或编译失败时抛出带路径的 `ShaderError`。 |

片元源码为空、GLSL 内含 NUL 或编译失败时抛出 `ShaderError`。未知格式枚举值抛出 `ArgumentError`。

### 选择着色器格式

**修改示例**　显式指定单遍 Shadertoy 入口。自动识别选 Auto，使用 shade 函数选 Native。

`app.Run` 前

```cpp
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(R"(
    void mainImage(out vec4 color, in vec2 coord)
    {
        color = vec4(coord / iResolution.xy, 0.5, 1.0);
    }
)", vk_window_lib::Shader::Format::Shadertoy);
```

替换 `draw` 的函数体，捕获列表改为 `[&effect]`

```cpp
frame.DrawShader({0, 0, 400, 240}, effect, vk_window_lib::Shader::Inputs{});
```

**接口与约束**

通过 `effect.GetFormat()` 查看选中的入口。也可用 `device.LoadShader(path, Shader::Format::Raylib)` 或 `device.CreateShader(source, Shader::Format::Shadertoy)` 显式指定。

| `Shader::Format` | 片元入口与颜色空间 |
| --- | --- |
| `Auto` | 按预处理后生效的函数定义识别，优先级依次是 `shade`、`main`、`mainImage`。 |
| `Native` | `vec4 shade(vec2 uv)` 返回非预乘线性 RGBA。显式指定时跳过自动识别。 |
| `Raylib` | `void main()` 将非预乘 sRGB 颜色写入 `finalColor`。 |
| `Shadertoy` | `void mainImage(out vec4 color, in vec2 coord)` 将非预乘 sRGB 颜色写入 `color`。 |

| `Shader` 成员 | 说明 |
| --- | --- |
| `Shader() noexcept` | 创建空着色器句柄。 |
| `bool IsValid() const noexcept` | 检查句柄是否持有已编译的管线。 |
| `Shader::Format GetFormat() const noexcept` | 返回实际使用的格式，空句柄返回 `Auto`。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回创建设备，空着色器返回空设备。 |

### 设置参数与输入纹理

**修改示例**　原生参数与导入的特效输入分开传递。C++ 的 `[0][0]` 对应 `canvas.params[0].x`。

`app.Run` 前

```cpp
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        return vec4(uv, canvas.params[0].x, 1.0);
    }
)");
```

替换 `draw` 的函数体，捕获列表改为 `[&effect]`

```cpp
vk_window_lib::Shader::Parameters parameters{};
parameters[0][0] = 0.75f;
frame.DrawShader({20, 20, 300, 160}, effect, parameters);
```

**接口与约束**

原生着色器用 `Shader::Parameters`，导入的特效用 `Shader::Inputs`。向特效传入非零原始参数，或向原生着色器传入鼠标位置、非零时间或帧号时，会抛出 `ArgumentError`。所有格式均可省略参数和源纹理。

`Shader::Parameters` 的类型是 `std::array<std::array<float, 4>, 4>`。省略参数块时各分量均为零。

| `Shader::Inputs` 字段与默认值 | 说明 |
| --- | --- |
| `float time = 0` | 调用方提供的秒数。绘制动画时逐帧更新。 |
| `std::optional<Point> mouse{}` | 相对目标矩形左上角的逻辑点坐标。矩形未变换时，用指针坐标减去矩形原点。省略时着色器收到零坐标。 |
| `std::int32_t frame = 0` | 由调用方指定帧序号。重复绘制不会自动递增。 |
| `std::span<const TextureView> sources{}` | 借用至多 `Shader::max_sources`（4）个视图，直至 `DrawShader` 录制完毕。多张纹理可用视图数组传入。 |

原生着色器也可使用 `Shader::Inputs{.sources = views}`，其他字段须保持默认值。

### 用着色器绘制

**修改示例**　在一次绘制中混合两张纹理。只需一张纹理时使用 sampleSource(uv)，并直接传入单个纹理。

补充头文件 `<span>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
const vk_window_lib::Texture second = device.CreateTexture(vk_window_lib::Image{{1, 1}, {0, 255, 0, 255}});
const vk_window_lib::Shader blend = device.CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        return mix(sampleSource(0, uv), sampleSource(1, uv), 0.5);
    }
)");
```

替换 `draw` 的函数体，捕获列表改为 `[&texture, &second, &blend]`

```cpp
const vk_window_lib::TextureView sources[]{texture, second};
frame.DrawShader({20, 20, 320, 160}, blend, std::span<const vk_window_lib::TextureView>{sources});
```

**接口与约束**

将已编译的 `Shader` 传给 `frame.DrawShader`，按需提供参数和源纹理。

| `Frame` 成员 | 说明 |
| --- | --- |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Parameters& parameters = {})` | 绘制无需源图像的程序化着色器。需要着色参数时直接用第三个参数传入。 |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Inputs& inputs)` | 给 `main` 或 `mainImage` 传入具名参数。绘制时复制参数值并持有 `inputs.sources` 中的纹理。 |
| `void DrawShader(Rect destination, const Shader& shader, const TextureView& source, const Shader::Parameters& parameters = {})` | 将一张纹理绑定到第零槽。原生着色器用 `sampleSource(uv)` 读取，raylib 用 `texture0`，Shadertoy 用 `iChannel0`。 |
| `void DrawShader(Rect destination, const Shader& shader, std::span<const TextureView> sources, const Shader::Parameters& parameters = {})` | 按传入顺序绑定源纹理，绘制与资源寿命规则同 `DrawShader`。所有源纹理均须可在画布设备上采样。数量超出 `Shader::max_sources`（四张）时抛出 `ArgumentError`。 |

所有重载的目标矩形均使用逻辑点，受当前变换与裁剪影响。空着色器抛出 `StateError`。着色器和各源纹理须与画布属于同一设备，否则抛出 `DeviceMismatchError`。源纹理须可采样。任一边长为零时校验后跳过绘制。负边长或源纹理超过四张时抛出 `ArgumentError`。 录制时复制参数，并保留着色器和采样资源供 GPU 执行。

示例 · [对离屏图层应用着色器](examples/layer-shader.md)

### 使用 raylib 或 Shadertoy 特效

**修改示例**　为导入的着色器添加动画。鼠标位置减去目标矩形的原点，帧序号只在提交成功后递增。

补充头文件 `<cstdint>`

`app.Run` 前

```cpp
const double start = vk_window_lib::Application::Now();
std::int32_t index = 0;
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(R"(
    void mainImage(out vec4 color, in vec2 coord)
    {
        float d = length(coord - iMouse.xy);
        color = vec4(coord / iResolution.xy, 0.5 + 0.5 * sin(iTime + d * 0.05), 1.0);
    }
)", vk_window_lib::Shader::Format::Shadertoy);
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &start, &index, &effect]`

```cpp
vk_window_lib::Shader::Inputs inputs;
inputs.time = static_cast<float>(vk_window_lib::Application::Now() - start);
inputs.frame = index;
inputs.mouse = vk_window_lib::Point{pointer.x - 20, pointer.y - 20};
frame.DrawShader({20, 20, 400, 240}, effect, inputs);
```

Render 返回后、等待事件前

```cpp
if (result == vk_window_lib::FrameResult::Submitted) ++index;
```

替换两个等待分支，保留 return true

```cpp
app.WaitEvents(1.0 / 60.0);
```

**接口与约束**

库会识别写入 `finalColor` 的 raylib 风格 `void main()` 和 Shadertoy 单遍着色器 `void mainImage(out vec4 color, in vec2 coord)`。可选的 `#version 330` 或 `#version 450` 声明可带 `core`。文件扩展名不限。

| 输入 | raylib | Shadertoy |
| --- | --- | --- |
| 画布变换前，绘制矩形的物理像素尺寸 | `vec2 resolution` | `vec3 iResolution`，Z 为 1 |
| 相对矩形左下角的像素坐标 | `gl_FragCoord.xy` | `mainImage` 第二个参数 |
| `Shader::Inputs::time`（秒）和整数帧号 `frame`，默认均为零 | `float time`、`int frame` | `float iTime`、`int iFrame` |
| `mouse` 传相对矩形左上角的逻辑坐标 `Point`，库自动转为左下角像素坐标。省略时为 (0, 0) | `vec2 mouse` | `iMouse.xy`，Z 和 W 为零 |
| `sources` 传最多四张 `TextureView` 组成的 span | `texture(texture0, fragTexCoord)` 读取第一张，UV 原点在左上角 | `texture(iChannel0, uv)` 至 `iChannel3`，UV 原点在左下角 |

这两种入口的纹理采样与输出均使用非预乘 sRGB。画布将输出限制在 [0, 1] 范围内，混合前将 RGB 转为线性值。`fragColor`、`colDiffuse` 和未绑定的纹理均为不透明白色。请逐个声明变量，调用双参数 `texture`。自定义 uniform、多遍渲染和其他采样操作需要手动适配。可选的 `vertex` 函数能读取 `canvas.time`、`canvas.frame`、`canvas.mouse`、`canvas.resolution` 和 `canvas.targetSize`。

示例 · [加载 raylib 片元着色器](examples/load-shader.md) · [绘制 Shadertoy 渐变动画](examples/gradient.md)

### 编写原生画布着色器

**修改示例**　第二段源码提供顶点函数，将右侧顶点向下偏移 16 个物理像素。

`app.Run` 前

```cpp
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(
    "vec4 shade(vec2 uv) { return vec4(uv, 0.4, 1.0); }",
    "vec2 vertex(vec2 position, vec2 uv) { return position + vec2(0.0, uv.x * 16.0); }");
```

替换 `draw` 的函数体，捕获列表改为 `[&effect]`

```cpp
frame.DrawShader({20, 20, 320, 160}, effect);
```

**接口与约束**

需要直接访问四组参数向量或使用线性颜色时，实现 `shade(vec2 uv)`。

| GLSL 接口 | 说明 |
| --- | --- |
| `vec4 shade(vec2 uv)` | 必需的片元函数。UV 从左上角 `(0, 0)` 延伸到右下角 `(1, 1)`。返回线性、非预乘 RGBA，画布在混合前预乘输出。 |
| `vec4 sampleSource(vec2 uv)` | 片元采样函数，返回线性过滤后的线性、非预乘 RGBA。可采样上传的纹理或已提交的渲染纹理。省略源纹理时采样为不透明白色。 |
| `vec4 sampleSource(int index, vec2 uv)` | 采样 `DrawShader` 绑定的指定纹理，槽位从零到三，未绑定的槽位返回不透明白色。`sampleSource(uv)` 读取槽位零。 |
| `vec2 vertex(vec2 position, vec2 uv)` | 可选的顶点函数。输入是经画布变换后的目标像素坐标，Y 向下。返回值使用同一坐标系。省略时沿用传入位置。 |
| `canvas.targetSize`、`canvas.params[0..3]` | 两个阶段均可读取目标的物理像素尺寸和四组 `vec4` 参数。C++ 的 `Shader::Parameters` 是 4 × 4 浮点数组，省略时各分量为零。 |

传入 GLSL 函数定义，可包含辅助函数。库提供 GLSL 450 版本声明、`main`、阶段输入输出、纹理绑定和推送常量块。支持的 SPIR-V 能力有 `Shader`、`Matrix`、`ImageQuery` 和 `DerivativeControl`。源码、接口出错或使用了不支持的能力时会抛出 `ShaderError`，消息会指出出错的阶段。

示例 · [用原生着色器参数控制灰度](examples/grayscale.md)

## 音频播放

### 鼠标点击时播放音效

在 application 头文件后引入 `<vk_window_lib/audio.hpp>`，将 `click.wav` 放在工作目录。在 `app.Run` 前打开音频设备并加载音效。

```cpp
vk_window_lib::AudioDevice audio = vk_window_lib::AudioDevice::OpenDefault();
vk_window_lib::Sound click = audio.LoadSound("click.wav");
```

在 `while` 循环内判断关闭请求后插入以下代码。同一个播放实例从头播放时，会中断上一次尚未结束的音效。

```cpp
if (event->type == vk_window_lib::Input::Event::Type::MousePress && event->button == vk_window_lib::Input::MouseButton::Left)
{
    click.Stop();
    click.Play();
}
```

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

`AudioDevice` 将声音混合后送到默认音频输出设备。音频播放独立于窗口事件循环。

[audio.hpp](../../include/vk_window_lib/audio.hpp)

### 加载与混音

**修改示例**　低音量流式播放音乐，点击时播放短音效。需要重叠播放时分别加载多个声音实例。

补充头文件 `<vk_window_lib/audio.hpp>`

`app.Run` 前

```cpp
vk_window_lib::AudioDevice audio = vk_window_lib::AudioDevice::OpenDefault();
vk_window_lib::Sound music = audio.OpenMusic("music.mp3");
vk_window_lib::Sound click = audio.LoadSound("click.wav");
audio.SetVolume(0.8f);
music.SetVolume(0.4f);
music.SetLooping(true);
music.Play();
```

读完事件后、声明 pointer 前

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left).pressed) click.Play();
```

**接口与约束**

需要重复播放短音效时调用 `LoadSound`。较长的音乐可以用 `OpenMusic` 打开，在播放过程中按需读取。两者均接受 WAV、FLAC 或 MP3 文件的 UTF-8 路径。

| `AudioDevice` 成员 | 说明 |
| --- | --- |
| `static AudioDevice OpenDefault()` | 打开默认音频输出设备。复制句柄会共享该设备及其混音器。 |
| `AudioDevice(const AudioDevice&) noexcept` | 共享输出设备与主音量。 |
| `AudioDevice& operator=(const AudioDevice&) noexcept` | 释放原引用，改为共享传入的混音器。 |
| `Sound LoadSound(std::string_view path) const` | 将整个文件解码到内存，返回可供播放的声音。 |
| `Sound OpenMusic(std::string_view path) const` | 打开流式音乐。播放期间须保持源文件可读。 |
| `void SetVolume(float volume)` | 设置混音器内所有声音的增益。零为静音，一为原音量。负数或非有限值抛出 `ArgumentError`。 |

`Sound` 保持设备存活。复制句柄会共享播放位置、音量和循环状态。同一音效需要重叠播放时，可分别加载两个声音。路径为空或含有 NUL 时抛出 `ArgumentError`。设备、文件或播放操作失败时抛出 `Error`。

### 控制播放

**修改示例**　空格暂停或继续，右方向键向前跳五秒，Home 停止并回到起点。

补充头文件 `<algorithm>`、`<vk_window_lib/audio.hpp>`

`app.Run` 前

```cpp
vk_window_lib::AudioDevice audio = vk_window_lib::AudioDevice::OpenDefault();
vk_window_lib::Sound music = audio.OpenMusic("music.mp3");
music.Play();
```

读完事件后、声明 pointer 前

```cpp
const vk_window_lib::Input::Snapshot& keys = input.GetSnapshot();
if (keys.GetState(vk_window_lib::Input::Key::Space).pressed)
{
    if (music.IsPlaying()) music.Pause();

    else music.Play();
}

if (keys.GetState(vk_window_lib::Input::Key::Right).pressed) music.Seek(std::min(music.GetPosition() + 5.0f, music.GetDuration()));

if (keys.GetState(vk_window_lib::Input::Key::Home).pressed) music.Stop();
```

**接口与约束**

调用 `Pause` 可保留播放位置，调用 `Stop` 则回到开头。复制得到的 `Sound` 句柄控制同一个播放实例。

| `Sound` 成员 | 说明 |
| --- | --- |
| `Sound(const Sound&) noexcept` | 共享播放位置、音量和循环状态。 |
| `Sound& operator=(const Sound&) noexcept` | 释放原引用，改为共享传入的声音实例。 |
| `void Play()` | 开始播放，或从暂停处继续。已经播完时从头播放。 |
| `void Pause()` | 在当前位置暂停。 |
| `void Stop()` | 停止播放并将位置移回开头。 |
| `void Seek(float seconds)` | 跳转到指定秒数。须为零到音轨时长之间的有限值，含两个端点。其他值抛出 `ArgumentError`。 |
| `void SetLooping(bool looping)` | 设置音轨到达末尾时是否循环。 |
| `void SetVolume(float volume)` | 设置此声音的增益。总增益与单个声音的增益都须为有限非负数。1 表示原始音量，无效值抛出 `ArgumentError`。 |
| `bool IsPlaying() const` | 查询声音当前是否正在播放。 |
| `float GetPosition() const` | 返回当前播放位置，单位为秒。 |
| `float GetDuration() const` | 返回音轨总时长，单位为秒，也是 `Seek` 接受的上限。 |

## 构建与版本

### 在标题栏显示库版本

在 window 头文件前引入 `<vk_window_lib/version.hpp>`。声明 `window` 后加上这一行，标题栏会显示构建应用时所用头文件的版本号。

```cpp
window.SetTitle(vk_window_lib::kVersionString);
```

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

在 C++20 项目中链接 CMake 目标 `vk_window_lib::vk_window_lib`。[构建与安装](../../README.zh-CN.md#安装与链接)

[version.hpp](../../include/vk_window_lib/version.hpp)

### 平台依赖

**修改示例**　macOS 上配置库时可选择 Vulkan 加载器。把选项改为 OFF 即可恢复直接链接 MoltenVK。两平台都能加 `-DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON` 构建桌面示例，加 `-DVK_WINDOW_LIB_WERROR=ON` 把项目警告视为错误。

仓库根目录

```sh
cmake --preset macos -DVK_WINDOW_LIB_USE_VULKAN_LOADER=ON
cmake --build --preset macos
```

**接口与约束**

macOS 默认直接链接 MoltenVK。配置时设置 `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` 可改用 Vulkan 加载器，此时运行环境须安装 MoltenVK ICD。Windows 使用 Vulkan 加载器及已安装的显卡驱动。[构建依赖](../../README.zh-CN.md#构建环境)

在 Windows 上，如需 `windows.h` 或 `windowsx.h`，请在库头文件之前包含。库会取消定义 `DrawText`、`IsMinimized` 和 `IsMaximized`，以免宏改写成员调用。若之后再引入这些宏，需再次取消定义。原生调用可用 `DrawTextW`、`DrawTextA`、`IsIconic` 和 `IsZoomed`。

### 查询库版本

**修改示例**　编译时要求版本至少为 1.3.0，对应的整数为 `1 × 10000 + 3 × 100 + 0 = 10300`。CMake 中可用 `find_package(vk_window_lib 1.3.0 EXACT CONFIG REQUIRED)` 指定精确版本。

补充头文件 `<vk_window_lib/version.hpp>`

头文件之后、main 之前

```cpp
static_assert(vk_window_lib::kVersion >= 10300, "Requires vk_window_lib 1.3.0 or later");
```

**接口与约束**

在“关于”窗口或日志里可以直接显示 `kVersionString`。编译时判断版本用整数 `kVersion`，写预处理条件则可用主、次、补丁版本宏。

| 标识符 | 含义 |
| --- | --- |
| `kVersionString` | 采用 `major.minor.patch` 格式的编译期 `std::string_view`。 |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | 编译期整数版本分量，可用于预处理条件。 |
| `kVersion` | 编译期 `std::uint32_t`，编码方式为 `major * 10000 + minor * 100 + patch`。 |

## 异常与恢复

### 报告启动和绘制错误

在 `<functional>` 前加入 `#include <cstdio>`，在 application 头文件后加入 `#include <vk_window_lib/errors.hpp>`。把 `try` 写在 `int main()` 与左花括号之间，在 `main` 最后的右花括号之后追加下列处理代码。

```cpp
catch (const vk_window_lib::VulkanError& error)
{
    std::fprintf(stderr, "Vulkan (%d): %s\n", static_cast<int>(error.GetResult()), error.what());
    return 1;
}
catch (const vk_window_lib::Error& error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
```

正常返回的 `FrameResult::Retry` 仍由事件循环处理。如果需要在设备丢失后继续运行，先按[恢复步骤](#设备丢失后恢复)重建所需资源，再提交绘制命令。

---

[需求索引](#需求索引) · [第一个窗口](#第一个窗口)

可用 `vk_window_lib::Error` 捕获库异常，再根据具体的派生类型判断能否继续使用相关资源。

[errors.hpp](../../include/vk_window_lib/errors.hpp)

### 识别库异常

**修改示例**　在调用处处理用户传入的无效设置，其他设备错误交给外层异常处理。

补充头文件 `<iostream>`、`<vk_window_lib/errors.hpp>`

`app.Run` 前

```cpp
try
{
    window.SetSizeLimits({.minimum = {{320, 200}}});
}
catch (const vk_window_lib::UsageError& error)
{
    std::cerr << error.what() << '\n';
    window.SetSizeLimits({});
}
```

**接口与约束**

库报告的异常可以用 `const vk_window_lib::Error&` 捕获，用 `what()` 读取消息。内存分配失败等标准异常也可能向上传播。表中箭头由异常指向它的直接基类。

| 异常类型与直接基类 | 说明 |
| --- | --- |
| `Error` → `std::runtime_error` | 库异常的共同基类。 |
| `UsageError` → `Error` | 调用未满足 API 对参数、状态、调用顺序或调用线程的前置条件。 |
| `ArgumentError` → `UsageError` | 通用参数错误，指参数值或参数组合无效，例如同时指定 `maximized = true` 和 `resizable = false`。 |
| `StateError` → `UsageError` | 当前对象或帧状态不允许执行此操作，例如对不可调整大小的窗口调用 `Maximize()`。 |
| `ThreadError` → `UsageError` | 调用须在相应窗口运行时或图形设备的所属线程执行。 |

在 `Window::Options` 中，`title` 含 NUL 会抛出 `ArgumentError`，`font.path` 含 NUL 会抛出 `FontConfigurationError`。后者派生自 [`FontUsageError`](#区分具体错误类型)。捕获 `const vk_window_lib::UsageError&` 可以同时处理这两种错误。

### 区分具体错误类型

**修改示例**　可选图片不存在或解码失败时仍然显示窗口。把更具体的异常放在前面捕获。

补充头文件 `<iostream>`、`<vk_window_lib/errors.hpp>`、`<vk_window_lib/texture.hpp>`

`app.Run` 前

```cpp
vk_window_lib::Texture icon;
try
{
    icon = window.GetDevice().LoadTexture("icon.png");
}
catch (const vk_window_lib::ImageOpenError& error)
{
    std::cerr << "Missing icon: " << error.what() << '\n';
}
catch (const vk_window_lib::ImageError& error)
{
    std::cerr << "Invalid icon: " << error.what() << '\n';
}
```

替换 `draw` 的函数体，捕获列表改为 `[&pointer, &icon]`

```cpp
if (icon.IsValid()) frame.DrawTexture({10, 10, 48, 48}, icon);

else frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
```

**接口与约束**

需要单独处理的派生异常应在基类之前捕获。表中箭头指向直接基类。

| 异常类型与直接基类 | 说明 |
| --- | --- |
| `FontUsageError` → `UsageError` | 字体配置无效或字形前置条件未满足。 |
| `FontConfigurationError` → `FontUsageError` | 字号、排版选项、对齐方式或图集配置无效。 |
| `GlyphCacheMissError` → `FontUsageError` | 绘制或测量墨迹前未缓存所需字形。 |
| `GlyphUnavailableError` → `FontUsageError` | 字体来源无法提供所需字形。 |
| `TextureUsageError` → `ArgumentError` | 纹理创建或上传的参数无效。 |
| `DeviceMismatchError` → `UsageError` | 纹理、着色器或字体句柄属于另一图形设备。 |
| `WindowError` → `Error` | 原生窗口操作失败。 |
| `GraphicsError` → `Error` | 渲染后端无法完成图形操作。 |
| `ShaderError` → `GraphicsError` | GLSL 编译或着色器接口验证失败。 |
| `DeviceUnavailableError` → `GraphicsError` | 设备或其配置无法执行所请求的操作。 |
| `SurfaceError` → `GraphicsError` | 原生 surface 或所需呈现能力不可用。 |
| `CompositionDeviceLostError` → `SurfaceError` | Windows 合成设备已移除、重置或挂起。`GetCode()` 返回 DXGI HRESULT。应重建受影响的窗口，共享 Vulkan 设备仍可能可用。 |
| `UploadError` → `GraphicsError` | 共享上传上下文在失败后无法继续。 |
| `GraphicsMemoryError` → `GraphicsError` | 无法分配兼容的图形内存。 |
| `FontError` → `Error` | 系统字体引擎或字形图集无法完成所请求的工作。 |
| `FontLoadError` → `FontError` | 无法加载字体或字体实例。 |
| `FontLayoutError` → `FontError` | 文字排版失败。 |
| `FontRasterizationError` → `FontError` | 字形位图生成失败。 |
| `FontCapacityError` → `FontError` | 字形位图超出单页尺寸，或字体来源无法再注册字体。 |
| `ImageError` → `Error` | 无法读取、解码、编码或保存图像。 |
| `ImageOpenError` → `ImageError` | 无法打开图像源或创建临时 PNG 输出文件。 |
| `ImageDecodeError` → `ImageError` | 图像解码或转换失败。 |
| `ImageFormatError` → `ImageError` | 图像尺寸超出支持范围，或 RGBA8 字节数与尺寸不符。 |
| `VulkanError` → `GraphicsError` | Vulkan 操作失败，保留原始结果码。 |
| `DeviceLostError` → `VulkanError` | Vulkan 报告图形设备丢失。该设备上的资源已无法提交工作。 |

### 读取诊断与原生错误码

**修改示例**　把以下分支放在本章通用 Error 捕获分支之前。保留原来的 VulkanError 分支读取 VkResult。两个 GetCode 分别对应不同的错误来源。

补充头文件 `<iostream>`

在本章异常示例的 catch (const vk_window_lib::Error& error) 前

```cpp
catch (const vk_window_lib::WindowError& error)
{
    std::cerr << "GLFW " << error.GetCode() << " " << error.what() << '\n';
    return 1;
}
catch (const vk_window_lib::CompositionDeviceLostError& error)
{
    std::cerr << "DXGI " << error.GetCode() << " " << error.what() << '\n';
    return 1;
}
```

**接口与约束**

记录日志时先取 `what()` 的诊断消息。排查原生调用失败时，还可用 `WindowError::GetCode()` 读取 GLFW 错误码，或用 `VulkanError::GetResult()` 读取 Vulkan 结果码。

| 接口 | 说明 |
| --- | --- |
| `const char* Error::what() const noexcept` | 返回诊断消息。有清理过程的补充信息时一并返回。 |
| `WindowError(const std::string& message, int code = 0)` | 构造带可选原始 GLFW 错误码的异常，错误码类型为 `int`。 |
| `int WindowError::GetCode() const noexcept` | 返回保存的 GLFW 错误码。零表示未提供 GLFW 结果。 |
| `CompositionDeviceLostError(const std::string& message, std::int32_t code)` | 保存 Windows 合成设备故障消息和 DXGI HRESULT。 |
| `std::int32_t CompositionDeviceLostError::GetCode() const noexcept` | 返回保存的 HRESULT。重建受影响窗口，单独检查共享 Vulkan 设备状态。 |
| `VulkanError(const std::string& message, std::int32_t result)` | 构造带原始 `VkResult` 的异常，结果码存为 `std::int32_t`。 |
| `std::int32_t VulkanError::GetResult() const noexcept` | 返回保存的 Vulkan 结果。`DeviceLostError` 通过继承提供同一访问函数。 |
| `DeviceLostError(const std::string& message, std::int32_t result)` | 使用传入的消息和 Vulkan 结果构造设备丢失异常。 |

除 `ShaderError` 外，只保存消息的异常类提供 `explicit T(const std::string& message)` 和 `explicit T(const char* message)`，其中 `T` 为异常类名。`ShaderError` 仅声明 `explicit ShaderError(const std::string& message)`。

### 设备丢失后恢复

**修改示例**　单窗口示例在设备丢失后重建一次窗口。Application 放在重试范围外。所有依赖设备的初始化都放入辅助函数。再次失败时交给外层处理。多窗口程序按下方规则恢复。

使用本章异常示例。将窗口声明到 app.Run 结束的代码放入局部 lambda，随后添加以下调用。 以 `const std::function<void()> runWindow = [&app] {` 开始，以 `};` 结束。

```cpp
try
{
    runWindow();
}
catch (const vk_window_lib::DeviceLostError&)
{
    runWindow();
}
```

**接口与约束**

遇到 `DeviceLostError` 后停止向该设备提交工作。销毁受影响的窗口，以空的 `Window::Options::device` 创建新窗口，重建纹理、离屏目标、着色器与字体句柄，再重新准备字形。若遇到 `CompositionDeviceLostError`，先检查 `GetDevice().GetStatus()`。若仍为 `Ready`，可重建受影响窗口，复用共享设备上的资源。
