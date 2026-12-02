# First window

English · [中文](#中文)

[Build and install the library](BUILDING.md) into `$HOME/vk-window-install`. In a separate directory, save the following as `main.cpp`. It draws a white window with a blue rounded rectangle and the word “Hello”.

### main.cpp

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    using namespace vk_window_lib;
    Application app;
    Window window({.width = 480, .height = 240, .title = "Canvas"});
    auto& canvas = window.GetCanvas();
    while (app.PollEvents())
    {
        while (auto event = window.GetInput().PollEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return 0;
        }

        canvas.CacheText("Hello", 24);
        if (canvas.Redraw({1, 1, 1, 1}))
        {
            canvas.DrawRoundedRect({24, 24, 200, 72}, 12, {0.12f, 0.32f, 0.54f, 1});
            canvas.DrawText({40, 42, 160, 44}, "Hello", {1, 1, 1, 1}, 24);
            canvas.Present();
        }

        if (canvas.NeedsPresentationRetry()) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
    }
}
```

### CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.25)
project(first_canvas LANGUAGES CXX)
find_package(vk_window_lib 0.3 CONFIG REQUIRED)
add_executable(first_canvas main.cpp)
target_link_libraries(first_canvas PRIVATE vk_window_lib::vk_window_lib)
```

From the directory containing those two files:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/vk-window-install"
cmake --build build
./build/first_canvas
```

### How the loop works

`PollEvents` publishes input for every window. The inner loop consumes this window’s events and exits on a close request. Prepare the whole string before starting the frame so the glyph cache matches the current display scale. A successful `Redraw` opens a frame; `Present` submits it. The program sleeps between native events, with a short timeout when presentation needs a retry.

For live resizing, see the [calculator’s callback](../examples/main.cpp). For partial repainting, texture sharing and error recovery, see the [API contracts](API.md).

## 中文

[English](#first-window) · 中文

先按[构建与安装](BUILDING.md#中文)把库装到 `$HOME/vk-window-install`。另建一个目录，把下面的程序保存为 `main.cpp`。运行后会出现白色窗口，其中有一个蓝色圆角矩形和白色的 “Hello” 字样。

### main.cpp

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    using namespace vk_window_lib;
    Application app;
    Window window({.width = 480, .height = 240, .title = "Canvas"});
    auto& canvas = window.GetCanvas();
    while (app.PollEvents())
    {
        while (auto event = window.GetInput().PollEvent())
        {
            if (event->type == Input::Event::Type::CloseRequested) return 0;
        }

        canvas.CacheText("Hello", 24);
        if (canvas.Redraw({1, 1, 1, 1}))
        {
            canvas.DrawRoundedRect({24, 24, 200, 72}, 12, {0.12f, 0.32f, 0.54f, 1});
            canvas.DrawText({40, 42, 160, 44}, "Hello", {1, 1, 1, 1}, 24);
            canvas.Present();
        }

        if (canvas.NeedsPresentationRetry()) app.WaitEvents(1.0 / 60.0);
        else app.WaitEvents();
    }
}
```

### CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.25)
project(first_canvas LANGUAGES CXX)
find_package(vk_window_lib 0.3 CONFIG REQUIRED)
add_executable(first_canvas main.cpp)
target_link_libraries(first_canvas PRIVATE vk_window_lib::vk_window_lib)
```

在这两个文件所在的目录运行：

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/vk-window-install"
cmake --build build
./build/first_canvas
```

### 窗口为何会重绘

`PollEvents` 发布所有窗口本轮的输入。内层循环取出当前窗口的事件，收到关闭请求就退出。先准备完整字符串，再开始绘制，可让字形缓存匹配当前屏幕缩放比例。`Redraw` 成功后开始一帧，`Present` 提交。程序在两次原生事件之间休眠；呈现需要重试时使用短超时唤醒。

拖动窗口边缘时的实时重绘可参考[计算器的回调](../examples/main.cpp)。局部重绘、纹理共享和错误恢复见[接口约定](API.md#中文)。
