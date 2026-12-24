# vk_window_lib API

English · [中文](../zh-CN/API.md) · [Examples](examples/README.md)

[Your first window](#your-first-window) · [Task index](#task-index) · [Adapt the example](#adapt-the-example) · [Build and link](../../README.md#install-and-link)

## Your first window

This example draws a blue dot that follows the pointer. Save this as `main.cpp` and follow [Install and link](../../README.md#install-and-link).

```cpp
#include <functional>
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    // Application runs the event loop for all windows. Each Window owns its own Input and Canvas.
    vk_window_lib::Application app;
    vk_window_lib::Window window;

    // Run pumps events before each call. Return true to continue or false to exit.
    app.Run([&] {
        // Input exposes both an ordered event queue and a snapshot of the latest state.
        vk_window_lib::Input& input = window.GetInput();

        // Each Event describes one input or window change. NextEvent returns an empty optional when the queue is empty.
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        // The snapshot gives the pointer position as a Point. Both input and drawing use logical points from the top left.
        const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition();

        // draw captures pointer by reference and returns void. The Frame supplied by Render is valid only during this call.
        // DrawCircle records a blue circle centered at pointer with a radius of 10 logical points.
        const std::function<void(vk_window_lib::Frame&)> draw = [&pointer](vk_window_lib::Frame& frame) {
            frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
        };

        // GetCanvas returns the window’s canvas. Render calls draw to record a full redraw, then tries to submit it.
        // FrameResult reports the outcome. A minimized window can return Retry without calling draw.
        const vk_window_lib::FrameResult result = window.GetCanvas().Render(draw);

        // Submitted means submission succeeded. The frame may appear later. Wait for the next event.
        if (result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

        // Otherwise, wait up to 1/60 s (about 16.67 ms) before retrying. An event can wake the app sooner.
        else app.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

## Task index

Start with [Your first window](#your-first-window). Select a task to see the changes.

[Application lifecycle and timing](#application-lifecycle-and-timing) · [Windows and displays](#windows-and-displays) · [User input](#user-input) · [Frames and drawing](#frames-and-drawing) · [Fonts and typography](#fonts-and-typography) · [Images and graphics resources](#images-and-graphics-resources) · [Shaders and effects](#shaders-and-effects) · [Sound and music](#sound-and-music) · [Build and troubleshooting](#build-and-troubleshooting)

### Application lifecycle and timing

- **Objects and threads** [Create the application or window independently and manage lifetimes](#ownership-and-threads)
- **Event loop** [Integrate an existing loop](#run-the-event-loop) · [Measure elapsed time](#measure-elapsed-time) · [Animate while the pointer is still](#animate-the-dot-while-the-mouse-is-still)

### Windows and displays

- **Create a standard window** [Use the defaults](#create-a-standard-window) · [Set the initial title and size](#set-the-initial-title-and-size) · [Window options and defaults](#window-options-and-defaults)
- **Create special-purpose windows**
  - **Appearance and input** [Borderless window](#borderless-window) · [Custom title bar](#custom-title-bar) · [Native glass window](#native-glass-window) · [Transparent overlay](#transparent-overlay)
  - **Size and placement** [Fixed-size window](#fixed-size-window) · [Window on a second display](#window-on-a-second-display)
  - **Initial state** [Maximized window](#maximized-window) · [Fullscreen window](#fullscreen-window) · [Hidden window](#hidden-window)
- **Adjust the layout** [Position, size and scale](#position-size-and-scale) · [Resize policy and live resize](#resize-policy-and-live-resize) · [Title and draggable area](#title-and-draggable-area)
- **Manage displays** [Enumerate displays](#enumerate-displays) · [Choose a display and enter fullscreen](#choose-a-display-and-enter-fullscreen)
- **Control window state** [Visibility and focus](#visibility-and-focus) · [Minimize, maximize and restore](#minimize-maximize-and-restore)
- **Manage interaction** [Float a panel without taking focus](#float-a-panel-without-taking-focus) · [Toggle stacking and click-through at runtime](#toggle-stacking-and-click-through-at-runtime) · [Keep a transparent window interactive](#keep-a-transparent-window-interactive)
- **Customize the background** [Transparency and background colors](#transparency-and-background-colors) · [Query backdrop support](#query-backdrop-support) · [Configure the native backdrop](#configure-the-native-backdrop)
- **Use native APIs** [Get the native window handle](#get-the-native-window-handle)
- **Close and clean up** [Request window closure](#request-window-closure) · [Destroy a window](#destroy-a-window)

### User input

- **Event queue** [Set capacity and count dropped events](#read-the-event-queue) · [Read dropped file paths](#event-types-and-fields)
- **Keys and buttons** [Detect press, hold and release](#keys-and-mouse-buttons) · [Quit with Escape and draw while pressed](#exit-with-escape-or-draw-while-pressed)
- **Pointer and scrolling** [Detect pointer exit](#read-the-input-snapshot) · [Query the live pointer](#query-the-live-pointer) · [Move the dot by scrolling](#pointer-and-scrolling) · [Change, hide or lock the cursor](#set-the-cursor-shape-and-mode)
- **Text and clipboard** [Read committed text](#read-committed-text) · [Copy and paste](#read-and-write-clipboard-text)
- **Input devices** [Check input support](#check-input-capabilities) · [Track touches and gestures](#track-touch-contacts-and-gestures) · [Read gamepad sticks and buttons](#gamepad-input)

### Frames and drawing

- **Frame submission** [Disable vertical sync](#disable-vertical-sync) · [Submit a full frame](#submit-a-frame-with-render) · [Clear a region or cancel a frame](#frame-size-clearing-and-cancellation) · [Handle frame results and retries](#handle-frame-results)
- **Redraw and readback** [Set the background and redraw region](#set-the-background-or-redraw-a-region) · [Redraw the dot’s old and new bounds](#partial-redraw) · [Save a screenshot](#read-window-pixels) · [Read draw and presentation counters](#read-draw-and-presentation-counters)
- **Coordinates** [Work with logical and pixel regions](#points-rectangles-and-pixels) · [Map the pointer to local space](#affine-transforms) · [Convert world and screen coordinates](#world-and-screen-coordinates)
- **Hit testing** [Test intersections](#test-intersections) · [Recolor the dot on hover](#change-the-dot-color-and-react-to-hovering)
- **Shapes and curves** [Draw shapes and outlines](#shapes-and-outlines) · [Draw a triangle mesh](#triangle-meshes) · [Draw a Bézier curve](#draw-cubic-bézier-curves) · [Evaluate a point on the curve](#evaluate-a-cubic-bézier-curve)
- **Color and blending** [Define colors and use the palette](#colors-and-palettes) · [Set blending for one shape](#blend-modes)
- **Transforms and clipping** [Save and restore local transforms](#transform-stack) · [Clip a ring to a panel](#draw-a-ring-and-clip-it-to-a-panel) · [Nest clip regions](#scissor-rectangles)

### Fonts and typography

- **Font setup** [Configure the default font and atlas](#configure-the-default-font) · [Load and share a font](#load-and-share-a-font) · [Select a face and size](#select-a-face-and-size)
- **Glyphs and layout** [Cache and remove glyphs](#cache-and-remove-glyphs) · [Draw a UTF-8 label](#draw-utf-8-text-beside-the-dot) · [Measure and center text vertically](#measure-text-with-measuretext) · [Center lines and adjust spacing](#draw-cached-text)

### Images and graphics resources

- **Images** [Display an image file](#load-a-file-and-show-it-under-the-dot) · [Decode from memory](#load-and-decode-images) · [Decode in the background and upload](#decode-images-in-the-background) · [Crop, resize and save a PNG](#crop-resize-and-save-png)
- **Shared devices** [Open a preview on the same device](#open-a-preview-on-the-same-gpu-device) · [Keep the device across window replacement](#obtain-and-share-a-device) · [Check ownership and sampling access](#check-ownership-and-sampling-access) · [Measure uploads](#read-upload-counters)
- **Texture updates** [Upload RGBA8 pixels and generate mipmaps](#create-and-upload-textures) · [Update a texture region](#update-texture-pixels) · [Keep a read-only view](#use-texture-views)
- **Texture drawing** [Crop, rotate and sample a texture](#texture-sampling) · [Draw a nine-patch panel](#nine-patch-panels)
- **Offscreen textures** [Cache a background and export a PNG](#cache-a-background-or-export-a-png) · [Render once and reuse the result](#rendertexture-offscreen-targets) · [Read pixels from textures or views](#read-pixels-from-textures-and-views)

### Shaders and effects

- **Shader setup** [Compile or load a shader](#compile-and-load-shaders) · [Choose an entry format](#select-a-shader-format) · [Pass parameters and textures](#set-parameters-and-texture-inputs)
- **Shader drawing** [Draw a GLSL gradient](#draw-a-glsl-gradient-behind-the-dot) · [Blend two textures](#draw-with-a-shader) · [Use raylib or Shadertoy effects](#use-a-raylib-or-shadertoy-effect) · [Customize vertex and fragment processing](#write-a-native-canvas-shader)

### Sound and music

- **Sounds and mixing** [Play a sound on click](#play-a-sound-on-a-click) · [Mix music and sound effects](#load-and-mix-sounds)
- **Playback controls** [Pause, seek and stop](#control-playback)

### Build and troubleshooting

- **Build and version** [Select Vulkan linkage on macOS](#platform-dependencies) · [Check the minimum version](#check-the-library-version) · [Show the version in the title bar](#show-the-library-version-in-the-title)
- **Exceptions** [Report startup and drawing errors](#report-startup-and-rendering-failures) · [Handle invalid arguments](#recognize-library-exceptions) · [Continue after an image fails to load](#identify-specific-failures)
- **Diagnostics and recovery** [Log diagnostics and native error codes](#read-diagnostics-and-native-codes) · [Rebuild resources after device loss](#recover-from-device-loss)

## Adapt the example

On the main thread, `Application` and `Window` can be created independently. They share the native runtime. Here `main` calls `app.Run` once. Each iteration calls `PumpEvents()` and checks the outer callback’s return value. Returning `true` starts another iteration. Returning `false` hands control back to `main`. The inner callback, `draw`, runs when `Render` needs to record commands.

When combining changes, keep a single event loop and combine the variables in the capture list of `draw`.

Create long-lived resources before `app.Run`. Read input and update state once per iteration. Record drawing commands inside `draw`. Check `FrameResult` and wait outside `Render`. In the tables below, signatures omit the enclosing type and the `vk_window_lib` namespace.

Each section starts from [Your first window](#your-first-window) unless it names a different starting point. For changes before window construction, replace `vk_window_lib::Window window;` with the two lines below and insert the options between them. Paths are relative to the program’s working directory. Place additional standard headers before project headers.

```cpp
vk_window_lib::Window::Options options;
vk_window_lib::Window window(options);
```

## Application and event loop

### Animate the dot while the mouse is still

Make the radius oscillate between 6 and 14 logical points. Add `#include <cmath>` above `<functional>`. After the line that declares `pointer`, compute a radius from the application clock.

```cpp
const float radius = 10.0f + 4.0f * static_cast<float>(std::sin(vk_window_lib::Application::Now() * 3.0));
```

Change the capture to `[&pointer, radius]` and replace `10` in `DrawCircle` with `radius`. Replace the entire final `if` / `else` wait block with the line below. Keep `return true;`.

```cpp
app.WaitEvents(1.0 / 60.0);
```

The timeout wakes the loop after roughly 16.67 ms even without input. Events can wake it earlier, and drawing also takes time. The clock keeps the animation speed independent of the number of redraws. [Animated shader](examples/gradient.md)

---

[Task index](#task-index) · [Your first window](#your-first-window)

Use `Application` for the event loop, clock, displays and clipboard. It also publishes [gamepad snapshots](#gamepad-input) for all windows.

[application.hpp](../../include/vk_window_lib/application.hpp)

### Ownership and threads

**Edit the example** · To query displays without opening a window, keep only the application in main. For an offscreen-only program, a [hidden window](#hidden-window) can acquire the runtime on its own.

Replace the body of main

```cpp
vk_window_lib::Application app;
if (!app.GetPrimaryDisplay()) return 1;

return 0;
```

**Reference**

Create, use and destroy `Application` and `Window` on the main thread. `Application::Wake` can also be called by a worker. Neither owner can be copied or moved. If a native callback requests closure, wait until dispatch returns to destroy the window.

| Relationship | Description |
| --- | --- |
| `Application` / `Window` | Each holds the shared native runtime. `Window` can acquire it independently. `Application::PumpEvents()` pumps events and publishes snapshots for all registered windows. The runtime shuts down after the last such owner releases it. |
| `Window` → `Canvas`, `Input` | The window owns both objects. References returned by `GetCanvas()` and `GetInput()` expire with that window. Each window has its own event queue, drawing target and default font cache. |
| `Canvas::Render` → `Frame&` | The callback borrows its frame for one recording. The owning window and canvas outlive the callback. |
| `Window` → `GraphicsDevice` → GPU resources | Uploaded textures, render textures, sampling views, shaders and font faces retain their device and expose it through `GetDevice()`. Pass the device in another window’s options to use its resources across both windows. |

| `Application` member | Behavior |
| --- | --- |
| `Application()` | Acquires the runtime on the main thread, initializing it if needed. |
| `~Application()` | Releases its runtime reference. Destruction on another thread or during native dispatch terminates the process. |

### Run the event loop

**Edit the example** · To integrate an existing main loop, replace the entire Run call with this loop. Pump once for all windows. A worker can call `vk_window_lib::Application::Wake();` after publishing data to wake a waiting loop.

Replace the entire app.Run call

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

**Reference**

`Application::Run` calls `PumpEvents()` before each iteration. For a custom loop, call `PumpEvents()` once per iteration yourself. Closing the last window does not end `Run` automatically. Return `false` from the loop callback to stop.

| `Application` member | Behavior |
| --- | --- |
| `void Run(const std::function<bool()>& frame)` | Runs a loop callback on the main thread after each `PumpEvents()` call. The callback decides when to stop by returning false. An empty callback raises `ArgumentError`. Use one callback for all windows. Drawing, skipping a redraw or presenting another window leaves the current input snapshot available until the next `PumpEvents()` call. |
| `void PumpEvents()` | Polls native events, samples gamepads, publishes window snapshots and synchronizes drawing sizes. If a callback failed, the pump attempts publication for all windows before rethrowing the first error. Calling during native dispatch or a `Render` callback raises `StateError`. |
| `void WaitEvents() const` | Blocks until native events arrive. Call outside dispatch. A subsequent `PumpEvents()` publishes the snapshot. |
| `void WaitEvents(double seconds) const` | Waits up to `seconds` or until a native event or wake-up arrives. A nonfinite or nonpositive timeout raises `ArgumentError`. Call `PumpEvents()` to publish input. |
| `static void Wake() noexcept` | Static, nonthrowing wake-up for a running event loop. May be called from a worker thread. |

Pump or wait between drawing callbacks. Calling either operation inside `Render` raises `StateError`, including after `frame.Cancel()`. Waiting can enqueue native events. Pump again to publish the next input snapshot.

### Measure elapsed time

**Edit the example** · Measure the interval between updates, including time spent waiting. Use elapsed seconds for motion. For continuous updates use the timed wait from the animation example.

Additional headers · `<string>`

Before `app.Run`

```cpp
double previous = vk_window_lib::Application::Now();
```

After the event loop, before declaring pointer

```cpp
const double now = vk_window_lib::Application::Now();
const double elapsed = now - previous;
previous = now;
window.SetTitle(std::to_string(elapsed) + " s");
```

**Reference**

For frame timing, subtract the previous value of `Application::Now()` from the current one.

| `Application` member | Behavior |
| --- | --- |
| `static double Now()` | Reads the GLFW clock in seconds while the runtime is initialized. Subtract two readings to measure an interval. Calling before initialization raises `WindowError`. |

### Read and write clipboard text

**Edit the example** · Use Ctrl+C or Command+C to copy a label. Paste it into the title with Ctrl+V or Command+V. Ignore key repeats.

Additional headers · `<string>`

Inside while, after the close check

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

**Reference**

For a paste command, read the clipboard through `Application` on the main thread. An empty string means text is available and contains zero characters. An empty optional means the clipboard has no text.

| `Application` member | Behavior |
| --- | --- |
| `std::optional<std::string> GetClipboardText() const` | Returns an owned copy of the clipboard’s UTF-8 text when available. |
| `void SetClipboardText(std::string_view text) const` | Writes UTF-8 text to the system clipboard. Invalid UTF-8 or an embedded NUL raises `ArgumentError`. |

Native clipboard failures raise `WindowError`.

## Window management

[Task index](#task-index) · [Your first window](#your-first-window)

[`GetCanvas()`](#frame-submission-and-redraw) · [`GetInput()`](#input) · [`GetDevice()`](#obtain-and-share-a-device) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Create a standard window

In `main`, declare `vk_window_lib::Window window;` to open a window with the defaults. To customize its title or size, fill in `Window::Options` before passing it to the constructor.

#### Set the initial title and size

**Start with a 960 × 540 window.** Replace `vk_window_lib::Window window;` with this block. Set any additional options before the constructor call.

```cpp
vk_window_lib::Window::Options options;
options.title = "Pointer preview";
options.width = 960;
options.height = 540;
vk_window_lib::Window window(options);
```

**Reference**

Each window owns its canvas and input object. Borrowed references expire when the window is destroyed. Multiple windows can share a graphics device.

| `Window` member | Behavior |
| --- | --- |
| `Window()` | Creates a window with default `Options`. |
| `explicit Window(const Options& options)` | Validates options and creates native and drawing resources. Invalid options raise `UsageError` subclasses. |
| `Canvas& GetCanvas() noexcept`<br>`const Canvas& GetCanvas() const noexcept` | Borrows the window’s drawing interface. The const overload returns `const Canvas&`. |
| `Input& GetInput() noexcept`<br>`const Input& GetInput() const noexcept` | Borrows the window’s input interface. The const overload returns `const Input&`. |
| `GraphicsDevice GetDevice() const` | Returns a shared handle to the graphics device that owns this window’s GPU resources. |
| `void* GetNativeHandle() const` | Returns a borrowed `NSWindow*` on macOS or `HWND` on Windows as `void*`. Its lifetime is bounded by this window. |
| `Color GetDefaultBackground() const` | Returns the clear color used by the next window frame without an explicit background. |

Operations marked idle require the window’s `Render` callback to have returned, even after `Cancel()`. Operations marked windowed require fullscreen to be off. Violating either condition raises `StateError`.

#### Window options and defaults

Set the fields you need in `Window::Options` and pass it to the constructor. The remaining fields keep the defaults below.

| `Window::Options` Field and default | Description |
| --- | --- |
| `int width = 800`, `int height = 450` | Initial content size in logical points. Both must be positive and within `size_limits`. |
| `std::string title = "VK Window Lib Demo"` | Initial system title. Embedded NUL is invalid. |
| `std::optional<Point> position = std::nullopt` | Optional screen logical top-left of the content area. When set, components must be finite and representable as integers and are truncated toward zero. When empty, the system chooses the position. |
| `SizeLimits size_limits{}` | Size constraints for interactive and programmatic resizing. |
| `bool resizable = true` | Enables resizing from the window edges. |
| `bool allow_fullscreen = true` | Allows programmatic fullscreen and the fullscreen action on supported system window buttons. |
| `bool mouse_passthrough = false` | When enabled, directs pointer input to windows below. |
| `bool visible = true` | Shows the window once resources and styling are ready. |
| `bool focus_on_show = true` | Requests activation when construction shows the window. With `visible = false`, choose the activation policy later with `Show()` or `ShowWithoutActivating()`. |
| `bool floating = false` | When enabled, places the window above ordinary windows. |
| `bool maximized = false` | Starts maximized when enabled. Requires `resizable`. |
| `bool decorated = true` | Enables the system title bar and borders. |
| `bool title_visible = true` | Controls visible caption text on decorated windows. Hiding it preserves the system title. |
| `bool titlebar_transparent = false` | Makes the system title bar background transparent on a decorated window. |
| `bool window_controls_visible = true` | Shows the native window buttons on decorated windows. |
| `bool full_size_content = false` | Extends content into the title bar. Requires `decorated = true`. |
| `Rect titlebar_region{}` | Initial custom title bar hit region in content coordinates. Coordinates and edges must be finite. A zero width or height disables it. A negative extent raises `ArgumentError`. |
| `bool shadow = true` | Enables the native outer window shadow. |
| `bool transparent = false` | Lets transparent framebuffer pixels reveal what is behind the content. |
| `Backdrop backdrop{}` | Initial native backdrop configuration. The default material is `None`. Any other material requires `transparent = true` or construction raises `ArgumentError`. |
| `bool vsync = true` | DirectComposition uses a DXGI sync interval of 1 when enabled and 0 when disabled. Vulkan window surfaces use FIFO when enabled and prefer immediate presentation when disabled, with FIFO as fallback. |
| `Canvas::Font font{}` | Selects the default font for this window. An empty path uses the system UI font. |
| `GraphicsDevice device{}` | Pass another window’s device to share resources. An empty handle requests automatic selection. An explicitly supplied unusable device raises `DeviceUnavailableError`. |
| `std::size_t event_queue_capacity = 4096` | Maximum number of pending events for this window. Must be positive. The default holds 4096 events. |

For `Window::Options::font`, see [Configure the default font](#configure-the-default-font).

### Create special-purpose windows

Each of the nine examples starts from [Your first window](#your-first-window). Replace `vk_window_lib::Window window;` with the corresponding block unless you are adding an overlay or rendering to a hidden window.

#### Borderless window

Remove the title bar, system buttons and shadow while keeping mouse and keyboard input.

```cpp
vk_window_lib::Window::Options options;
options.decorated = false;
options.shadow = false;
vk_window_lib::Window window(options);
```

Add an Escape shortcut after `GetInput()` and before the `while` loop.

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::Escape).pressed) window.RequestClose();
```

#### Custom title bar

Extend drawing behind the title bar and keep the system buttons. The drag region starts 100 logical points from the left and measures 400 × 32 points. [Update it on resize](#title-and-draggable-area).

```cpp
vk_window_lib::Window::Options options;
options.full_size_content = true;
options.title_visible = false;
options.titlebar_transparent = true;
options.titlebar_region = {100, 0, 400, 32};
vk_window_lib::Window window(options);
```

#### Native glass window

Enable transparency and request the system glass material. Keep the default transparent clear color so the backdrop remains visible. Appearance depends on [platform support](#query-backdrop-support).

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

#### Transparent overlay

Keep the main window and add a second window before `app.Run`. It displays a stationary blue dot above ordinary windows and passes clicks through. Closing the main window exits both.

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

Draw the overlay after the original `Render(draw)` call and before waiting for events. Use a timed wait if either window needs a retry.

```cpp
const vk_window_lib::FrameResult overlay_result = overlay.GetCanvas().Render([](vk_window_lib::Frame& frame) {
    frame.DrawCircle({80, 60}, 10, vk_window_lib::color_blue);
});
```

Replace the existing wait branches with the following lines and keep `return true;`.

```cpp
if (result == vk_window_lib::FrameResult::Submitted && overlay_result == vk_window_lib::FrameResult::Submitted) app.WaitEvents();

else app.WaitEvents(1.0 / 60.0);
```

#### Fixed-size window

Keep the content area at 640 × 360 logical points. Disable edge resizing and fullscreen and set matching minimum and maximum sizes. To disable only edge resizing, set just `options.resizable = false;`.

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

#### Window on a second display

Start hidden, center the window in the second display’s work area and show it in windowed mode. With one display, just show the window.

```cpp
vk_window_lib::Window window(vk_window_lib::Window::Options{.visible = false});

if (app.GetDisplays().size() > 1) window.SetDisplay(1);

window.Show();
```

#### Maximized window

Keep the default `resizable = true` so the window can start maximized and the user can restore it with the system controls.

```cpp
vk_window_lib::Window::Options options;
options.maximized = true;
vk_window_lib::Window window(options);
```

#### Fullscreen window

Select a display after construction, then enter fullscreen. With only one display, stay on the current screen. Add the [F11 toggle](#choose-a-display-and-enter-fullscreen) to leave fullscreen.

```cpp
vk_window_lib::Window window;

if (app.GetDisplays().size() > 1) window.SetDisplay(1);

window.SetFullscreen(true);
```

#### Hidden window

Replace the entire body of `main`. The window supplies a device and canvas. Draw the dot into an offscreen texture, [export a PNG](examples/readback.md) and exit. This replaces any existing `layer.png` in the working directory.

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

### Position, size and scale

**Edit the example** · Move and resize the content area in logical points. Inspect the actual position, logical size, physical framebuffer size and scale together.

Additional headers · `<cstdio>`

Before `app.Run`

```cpp
window.Move(80, 60);
window.Resize(960, 540);
const vk_window_lib::Point origin = window.GetPosition();
const vk_window_lib::Size size = window.GetSize();
const vk_window_lib::PixelSize pixels = window.GetFramebufferSize();
std::printf("%.0f,%.0f  %.0fx%.0f  %dx%d  %.2fx\n", origin.x, origin.y, size.width, size.height,
            pixels.width, pixels.height, window.GetDisplayScale());
```

**Reference**

`Move` positions the top left of the content area on the screen. `Resize` sets its width and height in logical points. Use `GetFramebufferSize()` when you need physical pixel dimensions.

| `Window` member | Behavior |
| --- | --- |
| `void Move(int x, int y)` | Moves the content area’s top left to integer screen logical coordinates in windowed mode. |
| `void Move(Point position)` | Moves to finite screen logical coordinates within the integer range, truncating toward zero as for `Options::position`. |
| `Point GetPosition() const` | Returns the content area’s top left in screen logical coordinates. |
| `void Resize(int width, int height)` | While idle and windowed, sets the logical content size. Both inputs must be positive and satisfy the current limits. |
| `void Resize(Size size)` | Truncates finite logical dimensions within the integer range toward zero, then applies the same positive-size and limit checks. |
| `Size GetSize() const` | Returns the current logical content size. |
| `PixelSize GetFramebufferSize() const` | Returns the native framebuffer dimensions in physical pixels. |
| `float GetDisplayScale() const` | Returns the current native scale from logical points to physical pixels. |

On Windows, client coordinates use the current window DPI divided by 96. For example, 800 logical points correspond to 1200 framebuffer pixels at 150%. Screen coordinates use the primary monitor scale across the virtual desktop so that `Move`, `GetPosition` and move notifications use one continuous coordinate system. A maximized Win32 window remains windowed. Call `SetFullscreen(true)` to enter fullscreen.

### Resize policy and live resize

**Edit the example** · Redraw during native resizing, including when the main loop is waiting. The next normal frame retries an unavailable draw. Clear the callback with `window.SetLiveResizeCallback({});` when it is no longer needed.

Additional headers · `<string>`

Before `app.Run`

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

**Reference**

Use `SetSizeLimits` to constrain the content area. To redraw while the user drags a window edge, register a live resize callback.

| `Window` member | Behavior |
| --- | --- |
| `void SetResizable(bool enabled)` | While idle and windowed, changes whether edges can be dragged to resize. Disabling restores a maximized window first. |
| `bool IsResizable() const` | Reports whether edge dragging can resize the window. |
| `void SetSizeLimits(const SizeLimits& limits)` | While idle, validates and applies `SizeLimits`. In windowed mode it also clamps the current size. |
| `SizeLimits GetSizeLimits() const` | Returns the currently configured logical bounds. |
| `void SetLiveResizeCallback(std::function<void()> callback)` | Sets a synchronous native interactive-resize callback. Pass an empty function to clear it. Call `canvas.Render(draw)` to paint at the new size. Exceptions escaping the resize callback are reported by `Application::PumpEvents()`. Replacing a running callback affects subsequent events. |

| `Window::SizeLimits` Field | Description |
| --- | --- |
| `std::optional<Extent> minimum` | Optional minimum content size, specified as a width and height in whole logical points. |
| `std::optional<Extent> maximum` | Optional maximum content size in the same units. |

| `Window::SizeLimits::Extent` member | Behavior |
| --- | --- |
| `constexpr Extent(int w, int h) noexcept` | Stores `w` in `int width` and `h` in `int height`. The window validates them when it accepts the limits. |

Each optional `Window::SizeLimits::Extent` specifies both width and height as positive integers in logical points. With both bounds set, each maximum must be at least its corresponding minimum. Invalid bounds raise `ArgumentError`.

Passing empty limits clears both bounds.

Example · [Constrain the window size](examples/size-limits.md)

### Title and draggable area

**Edit the example** · Start with the [custom title bar](#custom-title-bar). On resize, reserve 100 logical points on each side and make the middle draggable. To hide the native buttons, set `options.window_controls_visible = false;` before construction and provide another way to close the window.

Additional headers · `<algorithm>`

Inside while, after the close check

```cpp
if (event->type == vk_window_lib::Input::Event::Type::Resized)
{
    vk_window_lib::Rect drag = window.GetTitlebarRegion();
    drag.w = std::max(0.0f, event->size.width - 200);
    window.SetTitlebarRegion(drag);
}
```

**Reference**

For a custom title bar, pass the draggable part of the content area to `SetTitlebarRegion`. The system handles native dragging and title-bar double clicks inside that rectangle.

Update this rectangle when the layout changes.

| `Window` member | Behavior |
| --- | --- |
| `void SetTitle(std::string_view title)` | Copies the system title. Raises `ArgumentError` on embedded NUL. |
| `void SetTitlebarRegion(Rect region)` | Updates the custom title bar hit region in logical content coordinates for native dragging and title bar double-click actions. A zero extent disables it. Negative extents or nonfinite bounds raise `ArgumentError`. |
| `Rect GetTitlebarRegion() const` | Returns the current custom title bar hit region. |

### Enumerate displays

**Edit the example** · Give the window the name of its current monitor. Read a fresh list when the monitor configuration changes.

Additional headers · `<cstddef>`, `<vector>`

Before `app.Run`

```cpp
const std::vector<vk_window_lib::Application::Display> displays = app.GetDisplays();
const std::size_t index = window.GetDisplayIndex();

if (index < displays.size()) window.SetTitle(displays[index].name);
```

**Reference**

To move a window to a particular monitor, pass its index in `GetDisplays()` to `Window::SetDisplay`.

| `Application` member | Behavior |
| --- | --- |
| `std::optional<Application::Display> GetPrimaryDisplay() const` | Returns the first display or `std::nullopt` when the list is empty. Native query failures raise `WindowError`. |
| `std::vector<Application::Display> GetDisplays() const` | Returns an owned snapshot of connected displays, primary first. Refresh the list before using an index after a topology change. |

| `Application::Display` field and default | Behavior |
| --- | --- |
| `std::string name` | UTF-8 display name. |
| `Rect bounds` | Entire display in desktop logical coordinates. |
| `Rect work_area` | Usable desktop rectangle in the same coordinates. `Window::SetDisplay` centers the window here. |
| `Point scale` | Horizontal and vertical content scale factors. |
| `std::optional<int> refresh_rate{}` | Current refresh rate in hertz, empty if unknown. |

### Choose a display and enter fullscreen

**Edit the example** · Press F11 to toggle fullscreen on the current display. For another monitor, start with [Window on a second display](#window-on-a-second-display). On macOS, wait for the transition to finish before toggling again.

After the event loop, before declaring pointer

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F11).pressed) window.SetFullscreen(!window.IsFullscreen());
```

**Reference**

Call `SetDisplay` only in windowed mode. If already fullscreen, exit fullscreen and wait for the transition to finish before moving the window. Refresh the display list after connecting or disconnecting a monitor.

| `Window` member | Behavior |
| --- | --- |
| `std::size_t GetDisplayIndex() const` | Returns the index of the display with the largest overlap with the content area. Ties select the first match. A window outside all displays selects the primary display. An empty list raises `WindowError`. |
| `void SetDisplay(std::size_t index)` | While idle and windowed, centers the window in the selected work area. Restores a minimized window and preserves maximization. An out-of-range index raises `ArgumentError`. |
| `void SetFullscreen(bool enabled)` | While idle, enters fullscreen on the current display or returns to windowed mode. Requesting entry when `Options::allow_fullscreen` is false raises `StateError`. |
| `bool IsFullscreen() const` | Reports whether the window is in system fullscreen mode. |

Windows uses the current display mode and restores the window placement on exit. On macOS the system animates the transition to a fullscreen Space. Continue pumping events and check `IsFullscreen()` before requesting another transition or moving or resizing the window.

### Visibility and focus

**Edit the example** · Show the main window without activation. With the main window focused, F4 opens or hides a second panel and F5 focuses it. Closing the panel hides it for reuse.

Before window construction, set these [`options` fields](#adapt-the-example)

```cpp
options.visible = false;
```

Before `app.Run`

```cpp
window.ShowWithoutActivating();

if (window.IsVisible() && !window.IsFocused()) window.RequestAttention();

vk_window_lib::Window::Options panelOptions;
panelOptions.visible = false;
vk_window_lib::Window panel(panelOptions);
```

After the event loop, before declaring pointer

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

**Reference**

Call `ShowWithoutActivating()` to show a tool window without taking keyboard focus. A later `Focus()` can activate it while it is visible.

| `Window` member | Behavior |
| --- | --- |
| `void Show()` | Shows the idle window and requests focus, restoring it first if minimized. |
| `void ShowWithoutActivating()` | Shows the idle window without requesting focus. This call does not explicitly restore a minimized window. |
| `void Hide()` | While idle, hides the window. |
| `bool IsVisible() const` | Reports whether the window is shown. |
| `void Focus()` | Requests focus for a visible window. A hidden window raises `StateError`. |
| `bool IsFocused() const` | Reports whether the window has keyboard focus. |
| `void RequestAttention()` | Requests a one-time system attention prompt. |

### Minimize, maximize and restore

**Edit the example** · Use F6 to minimize and F7 to switch between maximized and normal size. Restore a minimized window from the system UI or another window.

After the event loop, before declaring pointer

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F6).pressed) window.Minimize();

if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F7).pressed && !window.IsFullscreen())
{
    if (window.IsMaximized() || window.IsMinimized()) window.Restore();

    else if (window.IsResizable()) window.Maximize();
}
```

**Reference**

Call `Minimize`, `Maximize` or `Restore` after the drawing callback returns. To maximize, the window must also be resizable and in windowed mode.

| `Window` member | Behavior |
| --- | --- |
| `void Minimize()` | While idle, minimizes the window. |
| `bool IsMinimized() const` | Reports whether the window is minimized. |
| `void Maximize()` | Maximizes an idle, resizable window in windowed mode. Otherwise raises `StateError`. |
| `bool IsMaximized() const` | Reports whether the window is maximized. |
| `void Restore()` | While idle, restores the window from minimized or maximized state. An ordinary hidden window stays hidden. |

### Window level and mouse passthrough

#### Float a panel without taking focus

Create the panel before `app.Run`. Set `floating` to keep it above ordinary windows and `focus_on_show = false` to leave focus with the main window.

```cpp
vk_window_lib::Window::Options panelOptions;
panelOptions.title = "Overlay";
panelOptions.floating = true;
panelOptions.focus_on_show = false;
panelOptions.width = 240;
panelOptions.height = 120;
vk_window_lib::Window panel(panelOptions);
```

#### Toggle stacking and click-through at runtime

Start with the [floating panel](#window-level-and-mouse-passthrough) above. In the main window, F8 toggles its stacking level and F10 toggles click-through on the panel. Insert this code after draining the main window’s event queue and before declaring `pointer`.

```cpp
const vk_window_lib::Input::Snapshot& keys = input.GetSnapshot();

if (keys.GetState(vk_window_lib::Input::Key::F8).pressed) window.SetFloating(!window.IsFloating());

if (keys.GetState(vk_window_lib::Input::Key::F10).pressed) panel.SetMousePassthrough(!panel.IsMousePassthrough());

while (const std::optional<vk_window_lib::Input::Event> panelEvent = panel.GetInput().NextEvent())
{
    if (panelEvent->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
}
```

**Reference**

For click-through from startup, see [Transparent overlay](#transparent-overlay).

| `Window` member | Behavior |
| --- | --- |
| `void SetFloating(bool enabled)` | Switches between normal and floating window levels. |
| `bool IsFloating() const` | Reports whether the window is at the floating level. |
| `void SetMousePassthrough(bool enabled)` | Chooses whether pointer input reaches the windows below. |
| `bool IsMousePassthrough() const` | Reports whether pointer input passes through the window. |

### Keep a transparent window interactive

Start with the [borderless window](#borderless-window). Add `options.transparent = true;` before construction and keep the default `mouse_passthrough = false` and the Escape shortcut. The dot still follows the pointer and the window receives clicks. To pass clicks to the window underneath, use the [transparent overlay](#transparent-overlay).

### Transparency and background colors

**Edit the example** · Use a transparent window and leave the native material disabled. This request uses the window default. Set request.background to `vk_window_lib::color_transparent` to force a clear background. An opaque full-window rectangle would hide the desktop.

Before window construction, set these [`options` fields](#adapt-the-example)

```cpp
options.transparent = true;
```

Replace the result declaration

```cpp
vk_window_lib::WindowFrameOptions request;
request.background = window.GetDefaultBackground();
const vk_window_lib::FrameResult result = window.GetCanvas().Render(request, draw);
```

**Reference**

An ordinary window shows its native background before the first frame. Setting `transparent = true` gives it a clear native background.

Windows follows the app color preference for the title bar and the default background. Dark mode uses `#202020`. Light mode, high contrast and unavailable settings use `COLOR_WINDOW`. Theme changes request a repaint. An explicit frame background takes precedence.

For a clear overlay, set `transparent = true` and leave the backdrop at its default, `None`. On Windows, Vulkan draws the canvas and shares a GPU texture with Direct3D 11 on the same adapter through `VK_KHR_external_memory_win32` and `VK_KHR_win32_keyed_mutex`. DirectComposition blends the premultiplied DXGI swapchain with the desktop. This path also works when the Vulkan window surface reports only `OPAQUE`.

If the native composition path is unavailable at startup, the library falls back to the Vulkan window surface. That surface must support `PRE_MULTIPLIED` or `INHERIT` for a transparent window. Missing transparent presentation support raises `SurfaceError` during window creation or frame acquisition.

### Query backdrop support

**Edit the example** · Start with the [native glass window](#native-glass-window). Apply only the settings exposed by the selected backend. For an AppKit material such as Sidebar, use the same check for within_window, state and emphasized.

Before `app.Run`

```cpp
const vk_window_lib::Window::BackdropSupport support = window.GetBackdropSupport();
vk_window_lib::Window::Backdrop backdrop = window.GetBackdrop();

if (support.corner_radius) backdrop.corner_radius = 16;

if (support.clear_glass) backdrop.clear_glass = true;

if (support.tint) backdrop.tint = vk_window_lib::color_blue_100;

if (support.interactive) backdrop.interactive = true;

window.SetBackdrop(backdrop);
```

**Reference**

`Window::BackdropSupport::effect` identifies the selected implementation. Each boolean reports whether it can apply the corresponding `Backdrop` field, even if the requested value is false. Accessibility or power settings can suppress the visible effect.

| `Window` member | Behavior |
| --- | --- |
| `BackdropSupport GetBackdropSupport() const` | Reports the selected native `effect` and a support flag for each of the seven other backdrop fields. |

| `Window::BackdropSupport::Effect` | Supported fields (all other flags are false) |
| --- | --- |
| `None` | Default. No material or supported fields. |
| `VisualEffect` | AppKit supports `within_window`, `state`, `emphasized` and `corner_radius`. |
| `LiquidGlass` | Supports `corner_radius`, `clear_glass` and `tint`. `interactive` requires macOS 27 or later and a supporting SDK. |
| `Mica`, `MicaAlt`, `Acrylic` | Windows DWM controls all three effects. All seven flags are false. |

Windows 11 build 22621 and later support `Mica`, `MicaAlt` and `Acrylic`. DWM controls activation, mask shape, tint and interaction. An unavailable DWM backdrop raises `WindowError` and preserves the previous request.

### Configure the native backdrop

**Edit the example** · Switch the native material on and off with F9. Transparency must be enabled at construction.

Before window construction, set these [`options` fields](#adapt-the-example)

```cpp
options.transparent = true;
```

After the event loop, before declaring pointer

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

**Reference**

At window construction, set `transparent = true` to allow a native material behind the content. `Window::Options::backdrop` sets the initial material. The methods below change it on an existing window.

| `Window` member | Behavior |
| --- | --- |
| `void SetBackdrop(const Backdrop& options)` | Replaces the effect while idle. Invalid fields raise `ArgumentError`. Enabling a material on an opaque window raises `StateError`. A native failure leaves the previous request intact. |
| `Backdrop GetBackdrop() const` | Returns the current requested backdrop configuration. |

| `Window::Backdrop` Field and default | Description |
| --- | --- |
| `Material material = Material::None` | Selects the native effect. |
| `bool within_window = false` | For AppKit visual-effect materials, enables compositing within the window when true and behind the window when false. |
| `State state = State::FollowsWindowActiveState` | Selects the activation appearance of AppKit visual-effect materials. |
| `bool emphasized = false` | Enables the emphasized appearance for AppKit visual-effect materials. |
| `float corner_radius = 0.0f` | Finite nonnegative masking radius in logical points. Zero leaves the bounds square. The native effect applies up to 1024 points. `GetBackdrop()` returns the requested radius. |
| `bool clear_glass = false` | Selects the clearer style for Liquid Glass when available. |
| `std::optional<Color> tint = std::nullopt` | Optional Liquid Glass tint as a `Color` with finite components. |
| `bool interactive = false` | Enables Liquid Glass interactive feedback on macOS 27 and later when built with a supporting SDK. |

`Material` exposes only the target platform’s materials. Use `None` on either platform to disable the effect.

| Platform | `Window::Backdrop::Material` | Description |
| --- | --- | --- |
| Windows | `Mica`, `MicaAlt`, `Acrylic` | Mica, Mica Alt and Desktop Acrylic, respectively. |
| macOS | `LiquidGlass` | On macOS, uses `NSGlassEffectView` on version 26 and later when built with a supporting SDK. Otherwise uses `UnderWindowBackground`. |
| macOS | `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | Native materials for title bars, selections, menus, popovers and sidebars, respectively. |
| macOS | `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | Native header/footer, sheet, window background and HUD materials. |
| macOS | `FullScreenUI`, `ToolTip`, `ContentBackground` | Native fullscreen UI, tooltip and content area materials. |
| macOS | `UnderWindowBackground`, `UnderPageBackground` | Native materials beneath a window background and document page, respectively. |
| Both | `Count` | Enum range sentinel. Passing it as a material raises `ArgumentError`. |

| `Window::Backdrop::State` | Description |
| --- | --- |
| `FollowsWindowActiveState` | Tracks the window’s activation state. |
| `Active` | Forces active appearance. |
| `Inactive` | Forces inactive appearance. |
| `Count` | Enum range sentinel. Passing it as a state raises `ArgumentError`. |

### Get the native window handle

**Edit the example** · For native interop, borrow the platform handle after constructing the window. Never free it or keep it beyond the window’s lifetime.

Additional headers · `<cstdio>`

Before `app.Run`

```cpp
void* nativeWindow = window.GetNativeHandle();
std::printf("Native window %p\n", nativeWindow);
```

### Request window closure

**Edit the example** · Route Escape through the same close handler as the system close button. Insert this before draining the queue so the loop can consume the request immediately.

After GetInput, before while

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::Escape).pressed) window.RequestClose();
```

**Reference**

Handle `CloseRequested` in the target window’s event loop. The close button targets one window. The macOS Quit command (⌘Q) requests closure of every open window. The application decides which windows to close and whether its loop should end.

| `Window` member | Behavior |
| --- | --- |
| `void RequestClose()` | Requests closure and wakes the event loop. If the queue already ends in `CloseRequested`, that event covers both requests. The caller decides whether to hide or destroy the window. |

### Destroy a window

In [Your first window](#your-first-window), the callback returns `false` on `CloseRequested`, so `app.Run` returns. When `main` ends, the local variable `window` is destroyed before `app`. To keep the window for reuse, call `window.Hide()` when handling the request and keep the event loop running.

| `Window` member | Behavior |
| --- | --- |
| `~Window()` | Releases drawing resources before the native window. Destruction during its drawing callback or native dispatch or on a different thread terminates the process. |

## Input

### Exit with Escape or draw while pressed

**Exit with Escape.** Insert this after the `while` block and before `pointer`. It runs even when the event queue was empty.

```cpp
const vk_window_lib::Input::Snapshot& snapshot = input.GetSnapshot();

if (snapshot.GetState(vk_window_lib::Input::Key::Escape).pressed) return false;
```

**Draw only while the left button is down.** Keep the snapshot declaration above. Change `[&pointer]` to `[&pointer, &snapshot]` and replace the line inside `draw`.

```cpp
if (snapshot.GetState(vk_window_lib::Input::MouseButton::Left).down) frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
```

Use `.pressed` for a new press and `.down` for a held button. For the exact location of each click, handle `MousePress` inside `while` and use `event->position`. [Complete example](examples/pointer.md)

---

[Task index](#task-index) · [Your first window](#your-first-window)

Each window has an event queue and an input snapshot. Read the queue when the order of clicks, keystrokes or close requests matters. Read the snapshot to find out which controls are held during the current iteration.

[application.hpp](../../include/vk_window_lib/application.hpp) · [input.hpp](../../include/vk_window_lib/input.hpp)

### Read the event queue

**Edit the example** · Raise the queue capacity and report changes to the cumulative drop count. To reuse an event buffer, replace the optional loop with `vk_window_lib::Input::Event event;` and `while (input.NextEvent(event))`, then access fields with a dot.

Additional headers · `<cstddef>`, `<cstdio>`

Before window construction, set these [`options` fields](#adapt-the-example)

```cpp
options.event_queue_capacity = 8192;
```

Before `app.Run`

```cpp
std::size_t dropped = 0;
```

After the event loop, before declaring pointer

```cpp
if (input.GetDroppedEventCount() != dropped)
{
    dropped = input.GetDroppedEventCount();
    std::printf("Dropped %zu events\n", dropped);
}
```

**Reference**

`Input` is the noncopyable, nonmovable interface borrowed from `Window::GetInput()`. Native callbacks enqueue notifications during `Application::PumpEvents()`, `WaitEvents()` or window operations. `PumpEvents()` publishes a separate snapshot of keys, buttons, text, relative pointer motion and scroll for each window. Draining the queue does not consume the snapshot.

| `Input` member | Behavior |
| --- | --- |
| `std::optional<Event> NextEvent()` | Removes and returns the next event, or returns empty. |
| `bool NextEvent(Event& event)` | Removes the next event into the output argument. Returns false and leaves it unchanged if the queue is empty. |
| `std::size_t GetDroppedEventCount() const noexcept` | Cumulative number of events lost to capacity limits. A full queue evicts the oldest event unless it is `CloseRequested`, in which case it drops the incoming event. |

Consecutive events of the same type coalesce before the capacity check. `PointerMove`, `Moved`, `Resized`, `FramebufferResized` and `ContentScaleChanged` keep the latest payload. Repeated `Refresh` or `CloseRequested` keeps one notification. Coalescing leaves the drop count unchanged.

### Event types and fields

**Edit the example** · List all paths dropped on the window. Copy any path you want to keep after the current event expires. For position, scale, focus and refresh changes, select the payload by type using the table below.

Additional headers · `<cstdio>`

Inside while, after the close check

```cpp
if (event->type == vk_window_lib::Input::Event::Type::FilesDropped)
{
    for (const std::string& path : event->paths)
    {
        std::puts(path.c_str());
    }
}
```

**Reference**

`Input::Event::type` selects the payload to read. A default-constructed `Input::Event` has type `None`.

| `Input::Event` Payload | Fields and defaults |
| --- | --- |
| Event kind | `Type type = Type::None` |
| Content and screen coordinates | `Point position{}`, `Point window_position{}` |
| Mouse button and physical key | `MouseButton button = MouseButton::None`, `Key key = Key::None` |
| Scroll delta and unit flag | `Point scroll{}`, `bool precise = false` |
| Modifiers and key repeat | `bool shift = false`, `bool control = false`, `bool alt = false`, `bool super = false`, `bool repeat = false` |
| Committed Unicode code point | `char32_t codepoint = 0` |
| Logical and framebuffer sizes | `Size size{}`, `PixelSize pixel_size{}` |
| Logical-to-pixel scale | `Point content_scale{1, 1}` |
| Dropped paths | `std::vector<std::string> paths{}` |
| Touch and gesture payloads | `TouchPoint touch{}`, `float gesture_delta = 0` |

| `Input::Event::Type` | Description |
| --- | --- |
| `PointerMove` | `position` is the pointer location in content-area logical coordinates at the event. |
| `MousePress`, `MouseRelease` | `button` identifies the button and `position` gives the location at the event. `shift`, `control`, `alt` and `super` record the modifiers at that event. Win32 routes caption clicks to the system. After a native drag in the custom title bar, the snapshot can report left-button release even if AppKit consumed the `MouseRelease` event. |
| `Scroll` | `position` gives the event location. `scroll` holds the native-direction delta. `precise` true means logical points, false means wheel steps. |
| `KeyPress`, `KeyRelease` | `key` identifies the physical key, `position` is the pointer location sampled when the key callback runs, and `shift`, `control`, `alt`, `super` hold the modifier flags. `repeat` marks a key press repeated by the system. |
| `TextInput` | `codepoint` holds one committed Unicode code point. IME pre-edit text does not emit this event. |
| `FocusGained`, `FocusLost` | The window gains or loses keyboard focus. Focus loss clears pending input state. |
| `PointerEnter`, `PointerLeave` | The pointer crosses the content area boundary. |
| `Refresh` | A redraw is requested. |
| `Minimized`, `Restored` | The window is minimized or leaves the minimized state. |
| `Maximized`, `Unmaximized` | The window enters or leaves the maximized state. |
| `CloseRequested` | The system or `Window::RequestClose()` requested closure. The caller decides whether to destroy the window. |
| `Moved` | `window_position` holds the content area’s top left in screen logical coordinates. |
| `Resized` | `size` holds the logical content size. |
| `FramebufferResized` | `pixel_size` holds the physical framebuffer dimensions. |
| `ContentScaleChanged` | `content_scale` holds horizontal and vertical logical-to-pixel scale factors. |
| `FilesDropped` | `paths` owns the UTF-8 paths dropped at `position` in window logical coordinates. |
| `TouchBegan`, `TouchMoved`, `TouchEnded`, `TouchCancelled` | `touch` contains the contact ID, surface and position. Read the position in the coordinate space selected by `touch.surface`. |
| `Magnify`, `Rotate` | `gesture_delta` holds relative zoom or counterclockwise degrees, with the anchor in `position`. |

### Track touch contacts and gestures

**Edit the example** · Track active contacts independently on each surface. Apply magnification and rotation to a camera, then use the camera drawing example below.

Additional headers · `<algorithm>`, `<cstdint>`, `<map>`, `<utility>`, `<vk_window_lib/scene2d.hpp>`

Before `app.Run`

```cpp
std::map<std::pair<vk_window_lib::Input::TouchSurface, std::uint64_t>, vk_window_lib::Point> contacts;
vk_window_lib::Camera2D camera;
```

Inside while, after the close check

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

**Reference**

Track a contact by the pair `(event.touch.surface, event.touch.id)` from `TouchBegan` through `TouchEnded` or `TouchCancelled`. Losing focus cancels the window’s active contacts. Hardware that produces only pointer or scroll events and gestures reserved by the OS may yield no touch events.

`Input::TouchPoint` holds a `std::uint64_t id` (default 0), `TouchSurface surface` (default `Screen`) and `Point position` (default origin). Read `event.touch.position` for a contact and `event.position` for a gesture anchor.

| `Input::TouchSurface` | Meaning of `event.touch.position` |
| --- | --- |
| `Screen` | Windows touchscreen position in logical points from the top left of the window’s content area. |
| `Trackpad` | Indirect touch position on the trackpad surface, normalized to [0, 1] on both axes from the top left. |

For `Magnify`, multiply the current zoom by `1 + event.gesture_delta`. To rotate a `Camera2D` with the gesture, subtract the `Rotate` event’s counterclockwise delta from `rotation_degrees`. Both gestures use `event.position` as the anchor in window logical points. Windows touchscreen gestures use the midpoint of two active screen contacts. Trackpad gestures use the pointer location.

When the Windows precision touchpad APIs are available, the window registers for native two-finger input. The recognizer can emit precise scrolling, magnification and rotation. Contact positions require device bounds. System-reserved gestures may be unavailable. Compatibility wheel messages, including fractional steps, stay in `wheel_steps` when native handling is unavailable.

### Read the input snapshot

**Edit the example** · Hide the dot when the pointer leaves the content area. Keep submitting a frame so the previous dot is erased.

After the event loop, before declaring pointer

```cpp
const bool hovered = input.GetSnapshot().IsHovered();
```

Replace the body of `draw` and set its capture list to `[&pointer, &hovered]`

```cpp
if (hovered) frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
```

**Reference**

After `PumpEvents()`, read the keyboard, pointer and committed text for this iteration from the same snapshot.

| `Input` member | Behavior |
| --- | --- |
| `const Input::Snapshot& GetSnapshot() const` | Borrows the window’s latest snapshot on the main thread. Before the first pump it contains defaults. The next pump overwrites the same object. Copy it to preserve a round, including its text. |

### Keys and mouse buttons

**Edit the example** · Use a single press to start a drag, down for continuous motion, and release to finish. Check modifiers and ignore key repeats in the event queue for shortcuts.

After the event loop, before declaring pointer

```cpp
const vk_window_lib::ButtonState left = input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left);

if (left.pressed) window.SetTitle("Pressed");

if (left.down) window.SetTitle("Dragging");

if (left.released) window.SetTitle("Released");
```

**Reference**

Use `input.GetSnapshot().GetState(key).pressed` for a shortcut or `.down` for continuous movement. The same call accepts a mouse button.

| Type | Description |
| --- | --- |
| `Input::Key` | Physical key positions named for the standard US keyboard layout, covering A–Z, `Zero` through `Nine`, F1–F12, navigation, editing, punctuation, lock and system keys, the numeric keypad and separate left/right modifier keys. Use them for shortcuts and state. Use committed text for characters. `Count` is a range sentinel. |
| `Input::MouseButton` | Identifiers are `Left`, `Right`, `Middle`, `Button4`, `Button5`, `Button6`, `Button7` and `Button8`. Check `IsMouseButtonSupported` for platform support. `Count` marks the end of the range. |
| `ButtonState` | `down` reports whether the control is held at publication. `pressed` and `released` report edges since the prior publication and can both be true in the same snapshot. All three default to false. |

`Key::None` and `MouseButton::None` indicate an absent event field. `GetState` throws `ArgumentError` for `None`, `Count` and out-of-range identifiers. Auto-repeat produces a `KeyPress` with `repeat = true` without another `pressed` edge. Focus loss clears pending buttons, edges, motion, scroll and text. It leaves queued events intact.

| `Input::Snapshot` member | Behavior |
| --- | --- |
| `ButtonState GetState(Input::Key key) const` | Reads the held state and edges of a physical key. |
| `ButtonState GetState(Input::MouseButton button) const` | Reads the same flags for a mouse button. |

| Key group | Identifiers |
| --- | --- |
| Letters | `A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `I`, `J`, `K`, `L`, `M`, `N`, `O`, `P`, `Q`, `R`, `S`, `T`, `U`, `V`, `W`, `X`, `Y`, `Z` |
| Digits | `Zero`, `One`, `Two`, `Three`, `Four`, `Five`, `Six`, `Seven`, `Eight`, `Nine` |
| Function keys | `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12` |
| Control and navigation | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| Modifiers | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| Locks and system keys | `CapsLock`, `ScrollLock`, `NumLock`, `PrintScreen`, `Pause`, `Menu` |
| Numeric keypad | `Keypad0`, `Keypad1`, `Keypad2`, `Keypad3`, `Keypad4`, `Keypad5`, `Keypad6`, `Keypad7`, `Keypad8`, `Keypad9`, `KeypadDecimal`, `KeypadDivide`, `KeypadMultiply`, `KeypadSubtract`, `KeypadAdd`, `KeypadEnter`, `KeypadEqual` |
| Punctuation | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

### Pointer and scrolling

**Edit the example** · Scroll the dot vertically. The example maps one wheel step to 32 logical points. Use GetMousePixelPosition for pixel picking and GetMouseDelta for relative motion.

Additional headers · `<cstdio>`

Before `app.Run`

```cpp
float scrollY = 0;
```

Replace the pointer declaration

```cpp
const vk_window_lib::Input::Snapshot& snapshot = input.GetSnapshot();
const vk_window_lib::Point pixels = snapshot.GetMousePixelPosition();
const vk_window_lib::Point delta = snapshot.GetMouseDelta();
const vk_window_lib::Input::ScrollDelta scroll = snapshot.GetScrollDelta();
std::printf("Pixel %.1f %.1f, motion %.1f %.1f, scale %.2f\n", pixels.x, pixels.y, delta.x, delta.y, snapshot.GetDisplayScale());
scrollY += scroll.precise_points.y + 32.0f * scroll.wheel_steps.y;
const vk_window_lib::Point pointer = input.GetSnapshot().GetMousePosition() + vk_window_lib::Point{0, scrollY};
```

**Reference**

Hit-test a click with `event.position`. For per-pump input, read the pointer, hover state, display scale and deltas from the same `input.GetSnapshot()`. Pointer positions use logical points from the content area’s top left. [Live pointer queries](#query-the-live-pointer)

| `Input::Snapshot` member | Behavior |
| --- | --- |
| `bool IsHovered() const noexcept` | Whether the pointer was over the content area at publication. |
| `Point GetMousePosition() const noexcept` | Pointer in logical points at publication, possibly outside the content area. |
| `Point GetMousePixelPosition() const noexcept` | Multiplies the sampled logical position by the display scale from the same publication. |
| `float GetDisplayScale() const noexcept` | Display scale captured with this position. |
| `Point GetMouseDelta() const noexcept` | Returns relative pointer motion accumulated for the latest `PumpEvents()` snapshot in client logical points. |
| `ScrollDelta GetScrollDelta() const noexcept` | Each snapshot accumulates both axes separately in `precise_points` (logical points) and `wheel_steps` (ordinary wheel steps). Both start at zero for the next snapshot. Individual `Scroll` events preserve arrival order. |

`Input::ScrollDelta` contains two `Point` totals, `precise_points` and `wheel_steps`. The queued `Scroll` events carry individual deltas in arrival order.

Example · [Draw at the pointer](examples/pointer.md)

### Query the live pointer

**Edit the example** · Use a live pointer query during interactive resize. Keep snapshot reads for normal event handling so positions match the same input round.

Replace the pointer declaration

```cpp
vk_window_lib::Point pointer{-100, -100};

if (input.QueryHoveredNow()) pointer = input.QueryMousePositionNow();
```

**Reference**

On the main thread, these calls query the native pointer immediately, including inside a live-resize callback. [Pointer state for the current event loop iteration](#pointer-and-scrolling)

| `Input` member | Behavior |
| --- | --- |
| `Point QueryMousePositionNow() const` | Reads the current pointer position in logical points relative to the content area’s top left. |
| `bool QueryHoveredNow() const` | Queries whether the pointer currently hovers over the content area. |

### Set the cursor shape and mode

**Edit the example** · Use a crosshair. Press F2 to toggle unbounded relative motion. Use Hidden instead of Locked to hide the cursor without locking it.

Before `app.Run`

```cpp
window.GetInput().SetCursorShape(vk_window_lib::Input::CursorShape::Crosshair);
```

After the event loop, before declaring pointer

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F2).pressed)
{
    if (input.GetCursorMode() == vk_window_lib::Input::CursorMode::Normal) input.SetCursorMode(vk_window_lib::Input::CursorMode::Locked);

    else input.SetCursorMode(vk_window_lib::Input::CursorMode::Normal);
}
```

**Reference**

Use `SetCursorShape` to show a text cursor over an editing area or a resize cursor over a divider. For unbounded relative movement, set the mode to `Locked` and read `input.GetSnapshot().GetMouseDelta()` each iteration.

| `Input` member | Behavior |
| --- | --- |
| `void SetCursorShape(CursorShape shape)` | Selects a standard system cursor. An unavailable shape raises `WindowError`. |
| `void SetCursorMode(CursorMode mode)` | `Normal` shows the system cursor. `Hidden` hides it over the window. `Locked` hides and captures it while the window has focus. |
| `CursorMode GetCursorMode() const` | Returns the selected mode. |

`Input::CursorShape` accepts `Arrow`, `Text`, `Crosshair`, `Hand`, `ResizeHorizontal`, `ResizeVertical`, `ResizeNWSE`, `ResizeNESW`, `ResizeAll` and `NotAllowed`. Invalid shape or mode values raise `ArgumentError`.

### Read committed text

**Edit the example** · Append committed text to the title once per pump. To draw it, use this string in the text caching recipe.

Additional headers · `<string>`, `<string_view>`

Before `app.Run`

```cpp
std::string typed;
```

After the event loop, before declaring pointer

```cpp
const std::string_view committed = input.GetSnapshot().GetTextInput();
if (!committed.empty())
{
    typed.append(committed);
    window.SetTitle(typed);
}
```

**Reference**

Append `input.GetSnapshot().GetTextInput()` once per event pump, for example in the `Application::Run` callback before drawing. A window can skip a draw or render more than once during one input round.

| `Input::Snapshot` member | Behavior |
| --- | --- |
| `std::string_view GetTextInput() const noexcept` | Borrows committed UTF-8 text from the last published snapshot, including repeated input. `size()` counts bytes. Copy or append the text before the next `PumpEvents()` or window destruction. Individual `TextInput` events carry one `char32_t` code point. |

In the `NextEvent()` loop that handles keys and clicks, read `event->codepoint` when `event->type` is `Input::Event::Type::TextInput`. A committed character can reach the application through either interface. Choose one source for appending text so that a character is inserted once.

### Check input capabilities

**Edit the example** · Check the backend before offering optional input controls. The result describes support, not whether a device is connected.

Additional headers · `<cstdio>`

Before `app.Run`

```cpp
const vk_window_lib::Input& capabilities = window.GetInput();
std::printf("Raw motion %d, trackpad %d, button 4 %d\n", capabilities.IsRawMouseMotionSupported(),
            capabilities.IsTrackpadInputSupported(), capabilities.IsMouseButtonSupported(vk_window_lib::Input::MouseButton::Button4));
```

**Reference**

Check which input features the platform and window support before enabling optional controls. These calls do not detect connected devices.

| `Input` member | Behavior |
| --- | --- |
| `bool IsRawMouseMotionSupported() const` | Reports whether locked mode can use unaccelerated motion. The library enables it automatically when available. |
| `bool IsMouseButtonSupported(MouseButton button) const` | Checks backend support, independent of connected hardware. Windows supports `Left`, `Right`, `Middle`, `Button4` and `Button5`. macOS accepts all eight. Invalid identifiers raise `ArgumentError`. |
| `bool IsTrackpadInputSupported() const` | Reports whether the native trackpad observer is installed for this window. Hardware presence is independent. |

### Gamepad input

**Edit the example** · Move the dot with the first mapped controller and exit on A. Poll periodically because gamepad changes alone may not wake a waiting window.

Additional headers · `<span>`

Replace the pointer declaration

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

Replace both wait branches, keep return true

```cpp
app.WaitEvents(1.0 / 60.0);
```

**Reference**

`PumpEvents()` samples mapped gamepads once per round across all windows. If sampling fails, it reports the error and retains the previous list. Copy entries before the next pump or runtime destruction.

| `Application` member | Behavior |
| --- | --- |
| `std::span<const Application::GamepadSnapshot> GetGamepadSnapshots() const` | Borrows the published list on the main thread until the next pump or runtime shutdown. It is empty before the first pump and when no mapped device was sampled. |

Each `GamepadSnapshot` stores a slot `int id` and mapping name `std::string name`. `buttons` and `mapped_buttons` are arrays of `ButtonState` and `bool` indexed by `GamepadButton`. `axes` stores a `float` per `GamepadAxis`. A newly connected device starts with its current held state and both edges clear, including when a slot is reused. A complete tap between samples can be missed.

| `Application::GamepadSnapshot` member | Behavior |
| --- | --- |
| `ButtonState GetState(GamepadButton button) const` | Reads the held state and edges from the same sample as the axes. |
| `bool IsButtonMapped(GamepadButton button) const` | Reports whether the active mapping has a source for this button. The built-in Windows XInput mapping omits Guide. |
| `float GetAxis(GamepadAxis axis) const` | Returns an axis value in [−1, 1]. A released trigger reads −1. |

`Application::GamepadButton` includes `A`, `B`, `X`, `Y`, `LeftBumper`, `RightBumper`, `Back`, `Start`, `Guide`, `LeftThumb`, `RightThumb`, `DpadUp`, `DpadRight`, `DpadDown` and `DpadLeft`. `Application::GamepadAxis` includes `LeftX`, `LeftY`, `RightX`, `RightY`, `LeftTrigger` and `RightTrigger`. Passing `Count` or another invalid identifier to any of the three accessors raises `ArgumentError`.

## Geometry and colors

### Change the dot color and react to hovering

Replace `frame.DrawCircle(...);` with this block. The dot turns red when its center enters the rectangle. Both use logical points, so no display-scale conversion is needed.

```cpp
const vk_window_lib::Rect area{40, 40, 240, 120};
vk_window_lib::Color dot = vk_window_lib::color_blue;

if (area.Contains(pointer)) dot = vk_window_lib::color_red;

frame.DrawRect(area, vk_window_lib::color_gray_100);
frame.DrawCircle(pointer, 10, dot);
```

For a zoomable view, include `<vk_window_lib/scene2d.hpp>`. Use the same `Camera2D` for `frame.PushTransform(camera.GetTransform())` and `area.Contains(camera.ScreenToWorld(pointer))`. Call `frame.PopTransform()` before drawing screen-space controls.

---

[Task index](#task-index) · [Your first window](#your-first-window)

Points, rectangles, colors and transforms are values you can prepare before opening a window. For example, a button can use the same rectangle for layout and pointer hit testing.

[types.hpp](../../include/vk_window_lib/types.hpp) · [color_palette.hpp](../../include/vk_window_lib/color_palette.hpp) · [scene2d.hpp](../../include/vk_window_lib/scene2d.hpp)

### Points, rectangles and pixels

**Edit the example** · Draw a panel from its bounds and mark its center and corners. Use PixelRegion for integer readback coordinates and PixelRect for fractional texture crops.

Replace the body of `draw` and set its capture list to `[]`

```cpp
const vk_window_lib::Rect panel = vk_window_lib::Rect::FromSize(240, 120);
frame.DrawRect(panel, vk_window_lib::color_gray_100);
frame.DrawLine(panel.GetTopLeft(), {panel.GetRight(), panel.GetBottom()}, vk_window_lib::color_blue, 2);
frame.DrawCircle({panel.GetCenterX(), panel.GetCenterY()}, 6, vk_window_lib::color_red);
```

**Reference**

Content coordinates start at the top left, with X increasing rightward and Y downward. Layout, text and drawing geometry use logical points. The top left of a window uses screen logical coordinates, which can be negative.

The drawing surface converts logical points to physical pixels using the display scale. Framebuffer dimensions, texture regions and pixel readback use physical pixels.

| Value type | Coordinates and defaults |
| --- | --- |
| `Point` | `float x` and `y`. The receiving API determines their units. |
| `Size` | `float width` and `height` in logical points. Both default to zero. |
| `Rect` | Float rectangle with top-left `x`, `y` and spans `w`, `h`. |
| `PixelSize` | `int width` and `height` in physical pixels. Both default to zero. |
| `PixelRegion` | Integer rectangle with `x`, `y`, `width`, `height`, all defaulting to zero. The left and top edges are included and the right and bottom edges are excluded. |
| `PixelRect` | Floating texture-pixel source rectangle with `x`, `y`, `width` and `height`. Fractional texel bounds are preserved. |

| `Point` member | Behavior |
| --- | --- |
| `Point()` | Creates the origin `(0, 0)`. |
| `Point(float x, float y)` | Sets the two coordinates. |
| `Point operator+(Point o) const` | Returns the component-wise sum. |

| `Rect` member | Behavior |
| --- | --- |
| `Rect()` | Creates a zero-sized rectangle at the origin. |
| `Rect(float x, float y, float w, float h)` | Stores the inputs as supplied, including negative spans. Each receiving API defines which spans it accepts. |
| `bool Contains(Point point) const`<br>`bool Contains(float px, float py) const` | Tests a point against `[x, x + w) × [y, y + h)` in the rectangle’s coordinate space. |
| `Point GetTopLeft() const` | Returns `Point{x, y}`. |
| `float GetRight() const` | Returns `x + w`. |
| `float GetBottom() const` | Returns `y + h`. |
| `float GetCenterX() const` | Returns `x + w / 2`. |
| `float GetCenterY() const` | Returns `y + h / 2`. |
| `static Rect FromSize(float w, float h)` | Returns `Rect{0, 0, w, h}`. |

### Colors and palettes

**Edit the example** · Define reusable colors once. Pass straight sRGB and linear opacity to MakeColor.

After the includes, before main

```cpp
constexpr vk_window_lib::Color highlight = vk_window_lib::MakeColor(0.1f, 0.5f, 1.0f, 0.5f);
```

Replace the body of `draw` and set its capture list to `[&pointer]`

```cpp
frame.DrawRect({10, 10, 240, 120}, vk_window_lib::color_amber_400);
frame.DrawCircle(pointer, 30, highlight);
```

**Reference**

Named colors and `MakeColor` can both supply fills, outlines and tints.

| Type or function | Behavior |
| --- | --- |
| `Color` | `r`, `g`, `b` are straight sRGB components and `a` is linear opacity. Normalized values are in [0, 1]. All four components default to 1 (opaque white). For transparent black, use `color_transparent`. |
| `constexpr Color MakeColor(float r, float g, float b, float a)` | Constructs a `Color` from four components as supplied. Normalize byte color values before passing them in. |

| Symbol | Description |
| --- | --- |
| `color_black`, `color_white`, `color_transparent` | Black, white and transparent black as compile-time `Color` values. |
| `color_red`, `color_green`, `color_blue`, `color_yellow`, `color_cyan`, `color_magenta` | Basic opaque sRGB colors. |

`color_primary` is `color_blue_500`, `color_success` is `color_green_500`, `color_warning` is `color_amber_500`, `color_danger` is `color_red_500` and `color_info` is `color_sky_500`. The following opaque sRGB shades run from light to dark within each family.

| Family | Shades 50–400 | Shades 500–900 |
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

Example · [Blend a translucent fill](examples/color.md)

### Affine transforms

**Edit the example** · Rotate a panel and map the pointer back into local coordinates. Skip hit testing when the matrix cannot be inverted.

Replace the body of `draw` and set its capture list to `[&pointer]`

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

**Reference**

`Transform2D` defaults to the identity transform. `m00`, `m01`, `m10`, `m11` form the linear matrix and `tx`, `ty` are translations. For a column vector the output is `(m00*x + m01*y + tx, m10*x + m11*y + ty)`.

In `translation * scale`, the point is scaled first and translated second. Given a transform from local to canvas coordinates, its inverse maps a point on the canvas back to local coordinates.

The factories require finite inputs. Invalid components or an unrepresentable result in mapping or composition raise `ArgumentError`.

| `Transform2D` member | Behavior |
| --- | --- |
| `static Transform2D Translation(float x, float y)` | Creates a horizontal and vertical translation. |
| `static Transform2D Rotation(float degrees)` | Rotates around the origin in degrees. Positive angles are clockwise in Y-down coordinates. |
| `static Transform2D Scale(float x, float y)` | Scales each axis independently. Zero makes the transform singular and a negative factor reflects that axis. |
| `Point ToTransformed(Point point) const` | Maps a point through the matrix. Throws `ArgumentError` if the result cannot be represented by finite floats. |
| `Transform2D operator*(const Transform2D& other) const` | Composes transforms. The right-hand operand acts on the point first. Throws `ArgumentError` if the product cannot be represented by finite floats. |
| `bool TryInvert(Transform2D& inverse) const noexcept` | Returns true and writes the inverse when it can be represented with finite floats. On failure, returns false and leaves `inverse` unchanged. |
| `bool IsIdentity() const noexcept` | Compares all six components with identity exactly. |

### World and screen coordinates

**Edit the example** · Set the camera once, then map clicks and draw in world units. When combining this with gestures, reuse the same camera declaration.

Additional headers · `<vk_window_lib/scene2d.hpp>`

Before `app.Run`

```cpp
vk_window_lib::Camera2D camera;
camera.offset = {240, 120};
camera.zoom = 2;
```

Replace the body of `draw` and set its capture list to `[&pointer, &camera]`

```cpp
const vk_window_lib::Point world = camera.ScreenToWorld(pointer);
frame.PushTransform(camera.GetTransform());
frame.DrawCircle(world, 8, vk_window_lib::color_blue);
frame.PopTransform();
frame.DrawCircleOutline(camera.WorldToScreen(world), 20, vk_window_lib::color_red);
```

**Reference**

Set `Camera2D::target` to the world point you want to see at `offset` on the canvas. Both points default to the origin. `rotation_degrees` defaults to zero and positive angles rotate clockwise. `zoom` defaults to one and must be finite and positive.

| `Camera2D` member | Behavior |
| --- | --- |
| `Transform2D GetTransform() const` | Returns the world-to-canvas transform. Pass it to `Frame::PushTransform` before drawing the scene and call `PopTransform` afterward. |
| `Point WorldToScreen(Point world) const` | Converts a world position into canvas logical points. |
| `Point ScreenToWorld(Point screen) const` | Converts a position such as `Input::Snapshot::GetMousePosition()` into world coordinates. Raises `ArgumentError` if the inverse transform cannot be represented. |

### Test intersections

**Edit the example** · Turn the moving circle red on contact with a line. Use Overlaps for positive rectangle overlap and Intersects when touching also counts.

Additional headers · `<vk_window_lib/scene2d.hpp>`

Replace the body of `draw` and set its capture list to `[&pointer]`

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

**Reference**

Keep both shapes in the same coordinate space. A `Circle2D` has a `Point center` and a `float radius`. A `Segment2D` has `Point start` and `end`. For these tests, coordinates and rectangle edges must be finite, and circle radii and rectangle spans must be nonnegative. Invalid geometry raises `ArgumentError`.

`Rect::Contains` compares half-open bounds directly. A zero or negative span contains no points. A zero-radius circle contains only its center.

| Function | Behavior |
| --- | --- |
| `bool Circle2D::Contains(Point point) const` | Includes the interior and the circumference. |
| `bool Overlaps(Rect a, Rect b)` | Requires positive overlap on both axes. Rectangles that only touch at an edge or corner return false. |
| `bool Intersects(Rect a, Rect b)` | Includes edge and corner contact between nonempty rectangles. An empty rectangle returns false. |
| `bool Intersects(Circle2D a, Circle2D b)` | Includes contact at a single point. |
| `bool Intersects(Circle2D circle, Rect rect)` | Includes contact with any edge or corner of a nonempty rectangle. An empty rectangle returns false. |
| `bool Intersects(Rect rect, Circle2D circle)` | Reverses the arguments with the same contact and empty-rectangle rules. |
| `bool Intersects(Circle2D circle, Segment2D segment)` | Includes tangency and contact at either endpoint. Coincident endpoints are treated as a point. |
| `bool Intersects(Segment2D segment, Circle2D circle)` | Reverses the arguments and tests the same finite segment. |

### Evaluate a cubic Bézier curve

**Edit the example** · Mark the midpoint in parameter space. Move the marker by varying t between zero and one.

Additional headers · `<vk_window_lib/scene2d.hpp>`

Replace the body of `draw` and set its capture list to `[]`

```cpp
const vk_window_lib::Point a{20, 160}, b{80, 20}, c{240, 20}, d{300, 160};
const float t = 0.5f;
frame.DrawCubicBezier(a, b, c, d, vk_window_lib::color_blue, 3);
frame.DrawCircle(vk_window_lib::CubicBezierPoint(a, b, c, d, t), 6, vk_window_lib::color_red);
```

**Reference**

Use the same endpoints and control points to place an object along the curve or draw its path. [Draw the curve on a frame](#draw-cubic-bézier-curves)

| Function | Behavior |
| --- | --- |
| `Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t)` | Evaluates the curve from `start` at zero to `end` at one. A parameter outside [0, 1] raises `ArgumentError`. |

## Frame submission and redraw

### Disable vertical sync

Set `options.vsync = false;` [before creating the window](#adapt-the-example). Vulkan surfaces may still fall back to FIFO. See [Window options and defaults](#window-options-and-defaults) for backend details.

### Set the background or redraw a region

**Clear to white.** Replace the line declaring `result`. Leave the callback and wait logic intact.

```cpp
vk_window_lib::WindowFrameOptions request;
request.background = vk_window_lib::color_white;
const vk_window_lib::FrameResult result = window.GetCanvas().Render(request, draw);
```

**Redraw just the moving dot.** Keep the previous submitted position outside `app.Run`. Leave `request.region` empty for the first frame. Later, cover both the old and new circles and repaint everything in that rectangle. Update the saved position only on `Submitted`. On `Retry`, keep the request. On `NeedsFullRedraw`, reset the region and submit a full frame. [Complete partial redraw loop](examples/partial-redraw.md)

---

[Task index](#task-index) · [Your first window](#your-first-window)

Borrow the window’s canvas and pass a drawing function to `Render`. A dirty region restricts a draw to part of the last valid window image.

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Submit a frame with `Render`

**Edit the example** · Submit a full frame with a custom clear color. The callback runs synchronously at most once. Do not nest another Render on the same canvas.

Replace the result declaration

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
if (!canvas.IsDrawingUsable()) return false;

const vk_window_lib::FrameResult result = canvas.Render({.background = vk_window_lib::color_gray_100}, draw);
```

**Reference**

`Canvas` is borrowed from its window and cannot be copied or moved. Call `Render` on the main thread. A missing callback raises `ArgumentError`. Starting a second frame on the same canvas before its callback returns raises `StateError`. All four overloads are `[[nodiscard]]`. Check the result before clearing a pending redraw.

| `Canvas` member | Behavior |
| --- | --- |
| `FrameResult Render(const std::function<void(Frame&)>& draw)` | Redraws the whole window with `Window::GetDefaultBackground()`. |
| `FrameResult Render(const WindowFrameOptions& options, const std::function<void(Frame&)>& draw)` | Selects the window redraw region and background. The callback still uses the full window coordinate system. |
| `FrameResult Render(const RenderTexture& target, const std::function<void(Frame&)>& draw)` | Clears the entire offscreen target to transparent black and draws into it. Works even when the window is hidden or minimized. |
| `FrameResult Render(const RenderTexture& target, Color background, const std::function<void(Frame&)>& draw)` | Redraws the full offscreen target with the supplied background. Both offscreen calls return `Submitted` or `Cancelled` on normal return. |
| `bool IsDrawingUsable() const noexcept` | Checks the shared device and this canvas’s frame scheduler. A healthy canvas can still return `Retry`, for example while hidden. |

| `WindowFrameOptions` field and default | Behavior |
| --- | --- |
| `std::optional<Rect> region{}` | Omit for a full redraw. A supplied rectangle always requests a partial redraw, even if it covers the whole window. Edges round to the nearest pixel and clip to the canvas. Outside pixels are preserved. |
| `std::optional<Color> background{}` | The redraw area is cleared before painting this color. Omit for the native background, transparent on transparent windows. Components must be finite. |

`Render` calls `draw` synchronously at most once. A normal return with an active frame submits commands in order. An escaping exception cancels the frame and propagates. A drawing command that throws `UsageError` rolls back that command, so the callback can catch the exception and continue. Other recording failures can cancel the frame.

### Frame size, clearing and cancellation

**Edit the example** · Cancel undersized frames. Otherwise clear a rectangle in target coordinates after drawing. A cleared hole reveals the desktop only on a transparent window.

Replace the body of `draw` and set its capture list to `[&pointer]`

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

Replace both wait branches, keep return true

```cpp
if (result == vk_window_lib::FrameResult::Retry) app.WaitEvents(1.0 / 60.0);

else app.WaitEvents();
```

**Reference**

`Frame&` is a noncopyable, nonmovable borrow that expires when the synchronous callback returns. Each frame starts with identity transform, a clip equal to the redraw region and `Canvas::BlendMode::Alpha`.

| `Frame` member | Behavior |
| --- | --- |
| `PixelSize GetPixelSize() const` | Returns the physical pixel size of the active window or offscreen target. |
| `void Cancel()` | Discards the recording immediately. Repeating `Cancel()` is harmless. Other frame operations then raise `StateError`. Return normally to get `FrameResult::Cancelled`. |
| `void ClearTargetRegion(Rect rect)` | Writes transparent black to the intersection of the rectangle and the redraw region. The rectangle uses target coordinates and ignores the transform and user clip. |

`ClearTargetRegion` uses logical points. It bypasses the blend mode, transform and scissor. A zero extent clears nothing. Negative extents or nonfinite edges here or in `WindowFrameOptions::region` raise `ArgumentError`.

### Handle frame results

**Edit the example** · For full-window rendering, wait for input after success, an empty region or a deliberate cancellation. Retry transient failures. For partial redraw, also clear the region on NeedsFullRedraw.

Replace both wait branches, keep return true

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

**Reference**

Keep simulation and input processing outside `draw` so a skipped or retried callback cannot change the simulation rate.

| `FrameResult` | Meaning and next step |
| --- | --- |
| `Submitted` | Clear the request. Submission has succeeded. GPU completion and display can follow later. |
| `Empty` | No callback ran. The requested window region has zero extent or covers no pixels after rounding and clipping. |
| `Retry` | Retry later. A hidden or minimized window or unavailable presentation target can skip the callback. On Windows, DirectComposition can also report occlusion after drawing. |
| `NeedsFullRedraw` | Clear `options.region` and redraw the full window. A partial request skips the callback if the base image is invalid after creation, size or scale changes, cancellation or failed presentation. A swapchain can also become out of date after the callback. |
| `Cancelled` | The frame was discarded. A cancelled window recording invalidates the base for partial redraw and readback. An offscreen target keeps its last submission. |

### Partial redraw

**Edit the example** · Redraw the union of the old and new dot bounds with one point of padding. Invalidate the saved position after a resize or refresh. Only a successful submission advances it.

Additional headers · `<algorithm>`

Before `app.Run`

```cpp
std::optional<vk_window_lib::Point> previous;
```

Inside while, after the close check

```cpp
if (event->type == vk_window_lib::Input::Event::Type::Refresh || event->type == vk_window_lib::Input::Event::Type::Resized ||
    event->type == vk_window_lib::Input::Event::Type::ContentScaleChanged || event->type == vk_window_lib::Input::Event::Type::FramebufferResized ||
    event->type == vk_window_lib::Input::Event::Type::Restored)
{
    previous.reset();
}
```

Replace the result declaration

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

Replace both wait branches, keep return true

```cpp
if (result == vk_window_lib::FrameResult::Retry || result == vk_window_lib::FrameResult::NeedsFullRedraw) app.WaitEvents(1.0 / 60.0);

else app.WaitEvents();
```

**Reference**

Set `WindowFrameOptions::region` to the damaged rectangle in window logical points. The canvas clears that region and clips drawing to it. Repaint every visible element in the region, including the background beneath an object that moved. For motion, cover both the old and new bounds.

Leave `region` empty for the initial full frame. Keep the request for `Retry`. On `NeedsFullRedraw`, reset `region` and draw the whole window. Presentation can still copy the entire canvas.

To reuse submitted pixels in another frame, render into a `RenderTexture`. [Offscreen targets](#rendertexture-offscreen-targets)

Example · [Partial redraw for a blinking caret](examples/partial-redraw.md)

### Read window pixels

**Edit the example** · Press F5 to save the presented canvas once. ReadPixels also accepts a PixelRegion within GetCanvasSize(). The named PNG is replaced if it exists.

Additional headers · `<vk_window_lib/texture.hpp>`

After Render, before waiting

```cpp
if (result == vk_window_lib::FrameResult::Submitted && input.GetSnapshot().GetState(vk_window_lib::Input::Key::F5).pressed)
{
    vk_window_lib::Canvas& canvas = window.GetCanvas();
    const vk_window_lib::PixelSize size = canvas.GetCanvasSize();
    canvas.ReadPixels({0, 0, size.width, size.height}).SavePng("window.png");
}
```

**Reference**

Read window pixels after presenting a frame, while the canvas is idle. Bound the region by `Canvas::GetCanvasSize()`. `Window::GetFramebufferSize()` reports the native framebuffer extent, which can differ from the canvas.

| `Canvas` member | Behavior |
| --- | --- |
| `PixelSize GetCanvasSize() const` | Physical extent of the window canvas. Within a draw, `frame.GetPixelSize()` reports the active target extent. |
| `Image ReadPixels(PixelRegion region) const` | Reads a nonempty, fully contained region of the last valid window canvas on the owner thread while idle. The image owns its size and straight sRGB RGBA8. An invalid region raises `ArgumentError` and an unavailable frame raises `StateError`. |
| `Image ReadPixels() const` | Reads the entire valid window image with the same representation and preconditions. |

### Read draw and presentation counters

**Edit the example** · Read counters before and after submission to separate draw calls from presentation work.

Additional headers · `<iostream>`

Replace the result declaration

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
const vk_window_lib::Canvas::Stats before = canvas.GetStats();
const vk_window_lib::FrameResult result = canvas.Render(draw);
const vk_window_lib::Canvas::Stats after = canvas.GetStats();
std::cout << after.recorded_draws - before.recorded_draws << " draws, "
          << after.presentation_copy_pixels - before.presentation_copy_pixels << " pixels\n";
```

**Reference**

These counters start at zero for each window. Subtract two readings from the same canvas to measure an interval.

| `Canvas` member | Behavior |
| --- | --- |
| `Stats GetStats() const` | Returns this window’s cumulative drawing and presentation counters. |

| `Canvas::Stats` Field | Description |
| --- | --- |
| `uint64_t recorded_draws = 0` | Window and offscreen draw commands recorded after batching. |
| `uint64_t presentation_copy_pixels = 0` | Canvas pixels converted for presentation. Each recorded conversion counts the full canvas once, including after a partial redraw with `WindowFrameOptions::region`. |

For an offscreen target use `layer.ReadPixels()`. The device reports upload counters shared across windows. [Texture readback](#read-pixels-from-textures-and-views) · [Device upload counters](#read-upload-counters)

## 2D shapes and drawing state

### Draw a ring and clip it to a panel

Replace `DrawCircle` with the following calls. The ring has a radius of 16 logical points and a stroke width of 2. Restore the clip before drawing other controls.

```cpp
frame.PushScissor({20, 20, 300, 180});
frame.DrawCircleOutline(pointer, 16, vk_window_lib::color_blue, 2);
frame.PopScissor();
```

---

[Task index](#task-index) · [Your first window](#your-first-window)

Use `Frame` inside the drawing callback to draw shapes and change the drawing state. See also [Fonts and text](#fonts-and-text) · [Textures and offscreen drawing](#textures-and-offscreen-drawing) · [`Shader` pipelines and GLSL](#shader-pipelines-and-glsl).

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [scene2d.hpp](../../include/vk_window_lib/scene2d.hpp)

### Shapes and outlines

**Edit the example** · Build a card with a border, independent corner radii, a triangle, a line and a circular marker.

Replace the body of `draw` and set its capture list to `[]`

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

**Reference**

A rectangle can have a fill, an inward border or both. For a rounded rectangle, pass one radius to use at all four corners, or specify each corner separately.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawRect(Rect rect, Color fill, Canvas::Border border = {color_transparent, 0})` | Fills a rectangle. A positive `border.width` draws an inward border of that logical width. |
| `void DrawRoundedRect(Rect rect, float radius, Color fill, Canvas::Border border = {color_transparent, 0})` | Draws a filled rectangle with one radius for all four corners and an optional inward border. |
| `void DrawRoundedRect(Rect rect, Canvas::CornerRadii radii, Color fill, Canvas::Border border = {color_transparent, 0})` | Takes a `CornerRadii` so each corner has its own radius. |
| `void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1)` | Draws only the inward outline with a uniform corner radius. The default width is one logical point. |
| `void DrawRoundedOutline(Rect rect, Canvas::CornerRadii radii, Color color, float thickness = 1)` | Draws the inward outline with four independent corner radii. |
| `void DrawCircle(Point center, float radius, Color color)` | Draws a filled circle. The center and radius retain logical subpixel precision. |
| `void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1)` | Draws an inward stroke. Zero thickness skips drawing and a thickness reaching the radius fills the circle. |
| `void DrawLine(Point from, Point to, Color color, float thickness = 1)` | Draws a round-capped segment. `thickness` is the full width. Identical endpoints produce a round dot. |
| `void DrawTriangle(Point a, Point b, Point c, Color color)` | Draws an antialiased filled triangle. Collinear vertices produce no coverage. |

`Canvas::CornerRadii` stores `top_left`, `top_right`, `bottom_right` and `bottom_left` in clockwise order, in logical points. Each defaults to zero. Geometry and transformed coordinates must be finite and representable.

`Canvas::Border` contains `color` (default `color_transparent`) and inward `width` in logical points (default 1). Omit the border for fill only. Passing `{.color = outline}` draws a one-point border.

With an identity transform, rectangles and rounded outlines snap each edge to the nearest physical pixel. Other transforms retain subpixel coordinates. Rectangle fills extend through the inward border. A translucent border blends over the fill, and a fully transparent border shows the fill up to the outer edge.

Each radius and the border width are capped at half the shorter side after pixel snapping and before the frame transform.

| Parameter (other arguments valid) | Zero | Negative |
| --- | --- | --- |
| Width or height for `DrawRect`, `DrawRoundedRect` and `DrawRoundedOutline` | Skips drawing | Throws `ArgumentError` |
| Rectangle border width / corner radius | Omits the border / makes the corner square | Throws `ArgumentError` |
| Line thickness | Skips drawing | Throws `ArgumentError` |
| Circle radius / circle outline thickness | Skips drawing | Throws `ArgumentError` |

### Draw cubic Bézier curves

**Edit the example** · Move the first control point with the pointer. The final argument caps the subdivision count.

Replace the body of `draw` and set its capture list to `[&pointer]`

```cpp
frame.DrawCubicBezier({20, 180}, pointer, {280, 20}, {360, 180}, vk_window_lib::color_blue, 4, 128);
```

**Reference**

To draw a cubic Bézier curve, supply its two endpoints and two control points in logical points. The same curve can supply positions along a path.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness = 1, int segments = 32)` | Draws a round-capped stroke with a single opacity contribution at joins and crossings. Zero thickness skips drawing. Negative thickness or `segments < 1` raises `ArgumentError`. The renderer estimates the subdivision needed for a chord error of 1/64 pixel, capped by both `segments` and 2048. A small cap can yield a larger error. |

All segments of one curve form a single drawing operation for validation and rollback.

To evaluate a position along the same curve, call `CubicBezierPoint`. [Curve evaluation](#evaluate-a-cubic-bézier-curve)

### Triangle meshes

**Edit the example** · Draw two triangles with four shared vertices. For a textured mesh, capture a prepared TextureView called view and pass it as the third argument. Use white vertex colors for an untinted texture.

Additional headers · `<cstdint>`

Replace the body of `draw` and set its capture list to `[]`

```cpp
const vk_window_lib::Canvas::Vertex2D vertices[]{
    {{20, 20}, {0, 0}, vk_window_lib::color_red}, {{180, 20}, {1, 0}, vk_window_lib::color_green},
    {{180, 140}, {1, 1}, vk_window_lib::color_blue}, {{20, 140}, {0, 1}, vk_window_lib::color_white}};
const std::uint32_t indices[]{0, 1, 2, 0, 2, 3};
frame.DrawMesh2D(vertices, indices);
```

**Reference**

Use a triangle mesh for shapes with vertex colors or custom texture coordinates. Each `Canvas::Vertex2D` contains a logical-point `position`, normalized texture coordinates `uv`, and a straight sRGB `color` that defaults to white. The canvas interpolates vertex colors in linear space.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices = {}, const std::optional<TextureView>& texture = std::nullopt)` | Draws triangles under the current transform and clip. Each triple of indices selects three vertices. An empty index span uses consecutive vertices. The draw copies the geometry and retains the optional texture, which uses linear filtering and edge clamping. Omitting the texture uses white. |

The element count must be divisible by three. Vertex and index counts must each fit in an `int`, and every index must refer to a vertex. Violations raise `ArgumentError`. A supplied texture must be sampleable on the canvas device.

### Blend modes

**Edit the example** · Apply additive blending only to the second circle. Substitute Multiply for a darkening effect.

Replace the body of `draw` and set its capture list to `[&pointer]`

```cpp
const vk_window_lib::Canvas::BlendMode saved = frame.GetBlendMode();
frame.DrawCircle({100, 100}, 60, vk_window_lib::color_red);
frame.SetBlendMode(vk_window_lib::Canvas::BlendMode::Additive);
frame.DrawCircle(pointer, 60, vk_window_lib::color_blue);
frame.SetBlendMode(saved);
```

**Reference**

To change blending for one shape, save the current mode with `GetBlendMode()` and restore it after drawing the shape.

| `Frame` member | Behavior |
| --- | --- |
| `void SetBlendMode(Canvas::BlendMode mode)` | Selects the mode for subsequent draws in the active frame. Invalid modes raise `ArgumentError`. |
| `Canvas::BlendMode GetBlendMode() const` | Returns the active frame's blend mode. Every frame starts in `BlendMode::Alpha`. |

| `Canvas::BlendMode` | Effect in linear color space |
| --- | --- |
| `Alpha` | Composites the source over the destination using premultiplied alpha. |
| `Additive` | Adds premultiplied colors and alpha, clamping the result to one. |
| `Multiply` | For straight linear source RGB `S`, source opacity `a` and stored destination RGB `D`, writes `D × (1 − a + a × S)` component by component. Preserves destination alpha. |

### Transform stack

**Edit the example** · Place a local origin at the pointer. ResetTransform resets the current level. PopTransform restores the saved parent.

Replace the body of `draw` and set its capture list to `[&pointer]`

```cpp
frame.PushTransform(vk_window_lib::Transform2D::Translation(pointer.x, pointer.y));
frame.DrawRect({-20, -10, 40, 20}, vk_window_lib::color_blue);
const vk_window_lib::Point center = frame.GetTransform().ToTransformed({0, 0});
frame.ResetTransform();
frame.DrawCircle(center, 4, vk_window_lib::color_white);
frame.PopTransform();
```

**Reference**

A transform maps subsequent drawing from local coordinates onto the canvas. The clip rectangle always uses the drawing target’s logical coordinates. For example, you can keep a list’s clip fixed while translating its rows as the list scrolls.

| `Frame` member | Behavior |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | Saves the current transform and right-multiplies it by the supplied transform. Translations are in logical points. |
| `Transform2D GetTransform() const` | Returns the current transform, initially identity in each frame. |
| `void PopTransform()` | Restores the last saved transform. An empty stack raises `StateError`. |
| `void ResetTransform()` | Restores identity at the current level. `PopTransform` can still restore each saved transform. |

### Scissor rectangles

**Edit the example** · Clip the child to its parent, restore the parent, then remove the user clip. All clip rectangles use target coordinates.

Replace the body of `draw` and set its capture list to `[&pointer]`

```cpp
frame.SetScissor({20, 20, 180, 120});
frame.PushScissor({60, 40, 180, 80});
frame.DrawCircle(pointer, 60, vk_window_lib::color_blue);
frame.PopScissor();
frame.DrawCircleOutline(pointer, 60, vk_window_lib::color_red);
frame.ClearScissor();
```

**Reference**

For nested panels, call `PushScissor` before drawing each panel and `PopScissor` afterwards. Each child stays within its parent’s clip.

| `Frame` member | Behavior |
| --- | --- |
| `void SetScissor(Rect rect)` | Replaces the current clip within the frame’s redraw region. The rectangle uses target logical coordinates, independent of the transform. An empty clip excludes all drawing. |
| `void PushScissor(Rect rect)` | Saves the current clip and intersects it with the supplied target-coordinate rectangle. |
| `void PopScissor()` | Restores the last saved clip. An empty stack raises `StateError`. |
| `void ClearScissor()` | Restores the frame’s redraw region as the current clip and retains saved clips on the stack. |

Scissors use the same pixel rounding and clipping as the redraw region. A zero extent clips out all ordinary draws. Negative extents or nonfinite bounds raise `ArgumentError`. `ClearTargetRegion` ignores the scissor.

## Fonts and text

### Draw UTF-8 text beside the dot

Add `#include <string_view>` after `<optional>`. Inside the loop, insert the following after `pointer` and before defining `draw`. Checking each iteration also handles a change of display scale.

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
const vk_window_lib::TextFont font{.size = 18};
const std::string_view label = "Pointer";

if (!canvas.IsFontCached(label, font)) canvas.CacheText(label, font);
```

Change the capture to `[&pointer, &font, &label]`. Append this line after `DrawCircle` inside `draw`. The 160-point width controls alignment. Use a scissor for clipping.

```cpp
frame.DrawText({pointer.x + 14, pointer.y - 9}, 160, label, vk_window_lib::color_blue, font);
```

For [typed text](examples/text-input.md), keep a `std::string` outside `Run`, append committed text once per iteration, then check the complete string. `DrawText` never prepares missing glyphs.

---

[Task index](#task-index) · [Your first window](#your-first-window)

Text rendering has two steps. Prepare the glyphs on an idle canvas with `CacheText`, then draw the text in an active frame with `DrawText`. Each window keeps the glyph cache for its default font.

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Configure the default font

**Edit the example** · Load the default font at startup with a larger atlas. Leave the path empty for the system UI font. Eager loading still requires CacheText.

Before window construction, set these [`options` fields](#adapt-the-example)

```cpp
options.font.path = "ui.ttf";
options.font.atlas_size = 2048;
options.font.eager = true;
```

**Reference**

Set `Window::Options::font` before constructing the window. Leave the path empty to use the system UI font.

| `Canvas::Font` field and default | Description |
| --- | --- |
| `std::string path` | Optional font file path. An empty path selects the system UI font. An explicit path that fails to load raises `FontLoadError` when the font is loaded. NUL is invalid. |
| `int atlas_size = 1024` | Edge length of one square, single-channel atlas page in pixels. Minimum 16. |
| `bool eager = false` | Set true to load the font when constructing the window. Otherwise the font loads when first needed. |

### Load and share a font

**Edit the example** · Keep a separate font cache across frames. A preview on the same device can use the same face. Check readiness separately for its pixel size.

Before `app.Run`

```cpp
const vk_window_lib::Canvas::FontFace face = window.GetCanvas().LoadFont("");
const vk_window_lib::TextFont font{.size = 20, .face = face};
```

After the event loop, before declaring pointer

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();

if (!canvas.IsFontCached("Preview", font)) canvas.CacheText("Preview", font);
```

Replace the body of `draw` and set its capture list to `[&pointer, &font]`

```cpp
frame.DrawText(pointer, 180, "Preview", vk_window_lib::color_blue, font);
```

**Reference**

To use a separate cache, call `canvas.LoadFont(path)` and pass the returned face in `TextFont` to all cache, measurement and drawing calls.

| `Canvas` member | Behavior |
| --- | --- |
| `FontFace LoadFont(std::string_view path, int atlas_size = 1024)` | Loads a font with its own glyph cache while the canvas is idle. An empty path selects the system UI font. A path containing NUL or an atlas page smaller than 16 pixels raises `FontConfigurationError`. A font that cannot be loaded raises `FontLoadError`. |

| `Canvas::FontFace` member | Behavior |
| --- | --- |
| `FontFace(const FontFace&) noexcept` | Shares the font and its glyph cache with the original handle. |
| `FontFace& operator=(const FontFace&) noexcept` | Releases this reference and shares the assigned font and cache. |
| `GraphicsDevice GetDevice() const noexcept` | Returns the creating device by value. Use `IsSameDevice` before sharing a face across windows. |

Copies of a `FontFace` share the same cache and retain its graphics device. The last handle releases that cache. A canvas on the same device can reuse the face at a matching pixel size. Passing a face from another device raises `DeviceMismatchError`.

### Select a face and size

**Edit the example** · Change the logical font size once and reuse the same TextFont for both preparation and drawing.

Before `app.Run`

```cpp
const vk_window_lib::TextFont font{.size = 28};
```

After the event loop, before declaring pointer

```cpp
if (!window.GetCanvas().IsFontCached("Title", font)) window.GetCanvas().CacheText("Title", font);
```

Replace the body of `draw` and set its capture list to `[&pointer, &font]`

```cpp
frame.DrawText(pointer, 200, "Title", vk_window_lib::color_blue, font);
```

**Reference**

Use the same `TextFont` for caching, measuring and drawing a run of text. Set `face` to select a loaded font.

| `TextFont` field and default | Behavior |
| --- | --- |
| `float size = 16` | Logical points. Must be finite and positive and round to 1–16384 pixels at the current scale, or `FontConfigurationError` is thrown. |
| `std::optional<Canvas::FontFace> face{}` | Omit to use the window font. An explicit face must belong to the same device. |

The cache key uses `floor(font.size × display_scale + 0.5)`. Size validation applies even to empty text. Check the cache again after a scale change.

### Cache and remove glyphs

**Edit the example** · Prepare counter digits at the current scale. Press F3 to remove this group and skip drawing it during the current iteration. Removing shared glyphs affects other labels.

Additional headers · `<string_view>`

Before `app.Run`

```cpp
const vk_window_lib::TextFont font{.size = 22};
const std::string_view digits = "0123456789";
```

After the event loop, before declaring pointer

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::F3).pressed)
{
    canvas.RemoveTextCache(digits, font);
    return true;
}

if (!canvas.IsFontCached(digits, font)) canvas.CacheText(digits, font);
```

Replace the body of `draw` and set its capture list to `[&pointer, &font]`

```cpp
frame.DrawText(pointer, 120, "100", vk_window_lib::color_blue, font);
```

**Reference**

Cache the complete text at its intended size. The required keys include code points, shaped glyphs and the line-break marker for multiline text. Preparing the whole run also covers ligatures, contextual forms and fallback faces. Text that uses only cached keys can reuse them, as the demo does for decimal digits.

| `Canvas` member | Behavior |
| --- | --- |
| `void CacheText(std::string_view text, const TextFont& font)` | While idle, prepares codepoint glyphs, shaped glyphs and subpixel phases for the whole UTF-8 run. Throws `FontCapacityError` if a glyph bitmap cannot fit on a single page or the font face limit is reached. Failed preparation preserves the previously published cache. |
| `bool IsFontCached(std::string_view text, const TextFont& font)` | While idle, checks that all glyphs are prepared for the run. Empty text returns true after size and device validation. |
| `void RemoveTextCache(std::string_view text, const TextFont& font)` | While idle, removes the run’s glyph keys at that pixel size. Other runs sharing those keys are affected. Removing all keys for the size releases its atlas pages. Partial removal leaves the page packing intact. |

Atlas pages are allocated as needed. Caching another run or pixel font size preserves all existing glyphs. Removing all cached keys at a pixel size releases its atlas pages. The default font’s cache belongs to the window.

For `CacheText`, `IsFontCached`, `RemoveTextCache` and `DrawText`, LF (`\n`) and CRLF (`\r\n`) each count as one line break and share a cache key. A standalone `\r` stays in the line. Invalid UTF-8 decodes to `U+FFFD`, which has the same explicit caching requirement as other characters. `MeasureText` measures one line.

A glyph that the font cannot provide raises `GlyphUnavailableError` during caching. If drawing reports `GlyphCacheMissError`, cancel the frame or let the exception propagate. Cache the run while idle and retry.

### Measure text with `MeasureText`

**Edit the example** · Center the visible ink vertically at the pointer. Measure one line at a time. Omit the last argument when only advance width is needed.

Additional headers · `<string_view>`

After the event loop, before declaring pointer

```cpp
vk_window_lib::Canvas& canvas = window.GetCanvas();
const vk_window_lib::TextFont font{.size = 24};
const std::string_view label = "Center";

if (!canvas.IsFontCached(label, font)) canvas.CacheText(label, font);

const vk_window_lib::Canvas::TextMetrics metrics = canvas.MeasureText(label, font, true);
```

Replace the body of `draw` and set its capture list to `[&pointer, &metrics, &font, &label]`

```cpp
const float y = pointer.y - metrics.ascent - (metrics.ink_top + metrics.ink_bottom) * 0.5f;
frame.DrawText({pointer.x - metrics.width * 0.5f, y}, metrics.width, label, vk_window_lib::color_blue, font);
```

**Reference**

Measure text while the canvas is idle and draw the prepared run during a frame. Use the advance width to position the next label. When alignment depends on the visible glyphs, cache them first and pass `include_ink = true` to `MeasureText`.

| `Canvas` member | Behavior |
| --- | --- |
| `Canvas::TextMetrics MeasureText(std::string_view text, const TextFont& font, bool include_ink = false)` | Measures a single line while idle. Width and line metrics require no glyph cache. With `include_ink = true` missing glyphs raise `GlyphCacheMissError`. Measure multiline labels one line at a time. |

| `Canvas::TextMetrics` field | Description |
| --- | --- |
| `float width = 0.0f` | Advance width of the line in logical points. |
| `float ascent = 0.0f` | Ascender distance above the baseline. |
| `float descent = 0.0f` | Descender distance below the baseline. |
| `float line_gap = 0.0f` | Additional spacing between lines. |
| `float ink_top = 0.0f` | Top of visible ink relative to the baseline, positive downward. |
| `float ink_bottom = 0.0f` | Bottom of visible ink in the same coordinates. Both ink fields are zero when ink bounds are omitted or the line has no ink. |

The visible vertical interval is `[ink_top, ink_bottom)` relative to the baseline. Its height is `ink_bottom - ink_top`.

### Draw cached text

**Edit the example** · Center two lines in a 280-point column with extra spacing. Cache the line break with the entire string.

Additional headers · `<string_view>`

After the event loop, before declaring pointer

```cpp
const std::string_view label = "First line\nSecond line";
const vk_window_lib::TextFont font{.size = 20};
vk_window_lib::Canvas& canvas = window.GetCanvas();

if (!canvas.IsFontCached(label, font)) canvas.CacheText(label, font);
```

Replace the body of `draw` and set its capture list to `[&font, &label]`

```cpp
frame.DrawText({20, 20}, 280, label, vk_window_lib::color_blue, font, vk_window_lib::Canvas::Align::Center, 1.25f);
```

**Reference**

Pass the prepared text and `TextFont` to `frame.DrawText`. [Cache and remove glyphs](#cache-and-remove-glyphs) · [Text measurement](#measure-text-with-measuretext)

| `Frame` member | Behavior |
| --- | --- |
| `void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font, Canvas::Align align = Canvas::Align::Left, float line_spacing = 1)` | Checks all lines before recording, even when clipped or transparent. A missing cached glyph raises `GlyphCacheMissError`. Draws from `top_left` with explicit line breaks only. `alignment_width` determines horizontal placement in logical points. Use a scissor to clip overflow. |

`Canvas::Align` sets horizontal placement for each line independently. `Left` aligns to the left boundary, `Center` centers the line and `Right` aligns to the right boundary.

The first baseline is `top_left.y + ascent`. Subsequent baselines advance by `(ascent + descent + line_gap) × line_spacing` and round individually to physical pixels. A negative alignment width or nonfinite spacing raises `ArgumentError`. Invalid alignment or finite spacing ≤ 0 raises `FontConfigurationError`.

Example · [Cache and draw committed text](examples/text-input.md)

## CPU images

### Load a file and show it under the dot

Include `<vk_window_lib/texture.hpp>` after the application header. Put `photo.png` in the working directory. Insert these lines after window construction and before `app.Run`.

```cpp
const vk_window_lib::Image image = vk_window_lib::Image::Load("photo.png");
const vk_window_lib::Texture texture = window.GetDevice().CreateTexture(image);
```

Change the capture to `[&pointer, &texture]`. Insert the line below **before** `DrawCircle` to keep the dot on top. The rectangle stretches the image to 320 × 180 logical points.

```cpp
frame.DrawTexture({20, 20, 320, 180}, texture);
```

For large files, keep an [asynchronous load task](#decode-images-in-the-background) outside the loop. Poll `TryTake()` before drawing and use a timed wait while pending. Upload on the device thread once the image is ready.

---

[Task index](#task-index) · [Your first window](#your-first-window)

An `Image` owns editable pixels in CPU memory. Upload them to a `Texture` to draw the same image across frames. Each draw call sets its position, size and sampling on the canvas.

[image.hpp](../../include/vk_window_lib/image.hpp)

### Load and decode images

**Edit the example** · Decode an image from memory. Here EncodePng creates sample bytes. In an application pass your existing encoded buffer directly to Decode.

Additional headers · `<cstdint>`, `<vector>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::Image source{{1, 1}, {255, 128, 0, 255}};
const std::vector<std::uint8_t> encoded = source.EncodePng();
const vk_window_lib::Image decoded = vk_window_lib::Image::Decode(encoded);
const vk_window_lib::Texture texture = window.GetDevice().CreateTexture(decoded);
```

Replace the body of `draw` and set its capture list to `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 160}, texture);
```

**Reference**

Use `Image` to edit pixels in CPU memory before uploading a texture. The `PixelSize size{}` field gives the width and height in physical pixels. The `std::vector<std::uint8_t> rgba8` buffer owns tightly packed rows starting at the top left. Each pixel holds straight sRGB red, green and blue followed by linear alpha. Copying an image copies its pixels. These operations can run without a window or graphics device.

| `Image` member | Behavior |
| --- | --- |
| `static Image Load(std::string_view path)` | Opens the file and decodes its first image with the platform decoder, applying orientation metadata. An empty path or embedded NUL raises `ArgumentError`. |
| `static LoadTask LoadAsync(std::string path)` | Takes ownership of the path and runs `Image::Load` on a worker. Path validation and decoding errors surface when taking the result. |
| `static Image Decode(std::span<const std::uint8_t> encoded)` | Decodes the first image from encoded bytes in memory with the same orientation rules. Empty input raises `ArgumentError`. The result owns its pixels independently of the byte span. |

### Decode images in the background

**Edit the example** · Keep the asynchronous task alive across updates. Poll without blocking, upload once, then return to event-driven waits. Press Enter to wait synchronously instead. This can block the UI.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
vk_window_lib::Image::LoadTask task = vk_window_lib::Image::LoadAsync("photo.png");
vk_window_lib::Texture texture;
```

After the event loop, before declaring pointer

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

Replace the body of `draw` and set its capture list to `[&texture]`

```cpp
if (texture.IsValid()) frame.DrawTexture({20, 20, 320, 180}, texture);
```

Replace both wait branches, keep return true

```cpp
if (task.IsValid() || result != vk_window_lib::FrameResult::Submitted) app.WaitEvents(1.0 / 60.0);

else app.WaitEvents();
```

**Reference**

The task returned by `Image::LoadAsync` is move-only. Take its `Image` once. Upload it separately with `device.CreateTexture(image)` on the device thread. The CPU pixels remain available if the upload fails.

| `Image::LoadTask` member | Behavior |
| --- | --- |
| `LoadTask() noexcept` | Creates an empty task. |
| `LoadTask(LoadTask&& other) noexcept` | Implicit move constructor. Transfers ownership from `other` and leaves it empty. |
| `LoadTask& operator=(LoadTask&& other) noexcept` | Implicit move assignment. Replaces the current task by transferring ownership from `other`. Releasing an unfinished current task can block. |
| `~LoadTask()` | Implicit destructor. Releases the task. Destroying the last owner of an unfinished background decode can block until that decode finishes. |
| `bool IsValid() const noexcept` | Reports whether the task still holds a decode result that can be taken, including a pending decode. |
| `bool IsReady() const` | Returns true when decoding has completed, including failed decoding. An empty or consumed task raises `StateError`. The query does not wait or rethrow decode errors. |
| `Image Wait()` | Waits for and consumes the result. A decode error propagates and consumes the task. An empty or consumed task raises `StateError`. |
| `std::optional<Image> TryTake()` | Returns `nullopt` while decoding. Once ready, follows `Wait()`. |

### Crop, resize and save PNG

**Edit the example** · Crop the largest square from the top left and export a thumbnail. SavePng replaces an existing file at the destination.

Additional headers · `<algorithm>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::Image photo = vk_window_lib::Image::Load("photo.png");
const int side = std::min(photo.size.width, photo.size.height);
const vk_window_lib::Image thumbnail = photo.Crop({0, 0, side, side}).ResizeNearest({96, 96});
thumbnail.SavePng("thumbnail.png");
```

**Reference**

`Crop` and `ResizeNearest` each return a new image. Use `EncodePng` for an in-memory result or `SavePng` to write a file.

| `Image` member | Behavior |
| --- | --- |
| `Image Crop(PixelRegion region) const` | Copies a nonempty rectangle from the source image into a new image of the region’s size. An empty or out-of-bounds region raises `ArgumentError`. |
| `Image ResizeNearest(PixelSize destination) const` | Returns a new image of the requested size, sampling the nearest source pixel at each destination pixel center. |
| `std::vector<std::uint8_t> EncodePng() const` | Encodes the pixels as PNG and returns the bytes. |
| `void SavePng(std::string_view path) const` | Writes a temporary PNG in the destination directory, then replaces the destination after the temporary file closes successfully. An empty path or embedded NUL raises `ArgumentError`. |

Cropping, resizing and encoding require positive dimensions with `width × height × 4 ≤ INT_MAX` and exactly `width × height × 4` bytes of pixel storage. Invalid dimensions or a mismatched buffer raise `ImageFormatError`. File and codec failures raise `ImageError` or a subclass. Upload the result with `device.CreateTexture(image)`.

## Graphics devices

### Open a preview on the same GPU device

Insert this after the original window declaration. Each window has its own event queue and canvas. Supplying the same device lets them use the same textures, shaders and explicit font faces.

```cpp
vk_window_lib::Window::Options options;
options.title = "Preview";
options.device = window.GetDevice();
vk_window_lib::Window preview(options);
```

Keep one `app.Run`. After the original `result` declaration, replace both wait branches with this block. Both windows show the main window’s pointer coordinates. Closing either ends this example. [Share a texture between windows](examples/shared-device.md)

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

[Task index](#task-index) · [Your first window](#your-first-window)

A `GraphicsDevice` owns GPU resources. Windows on the same device can share textures, shaders and font faces.

[graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Obtain and share a device

**Edit the example** · Keep the device when replacing a window. Check its status independently of handle validity. Log the generation to identify which device owned a resource.

Additional headers · `<iostream>`

Before `app.Run`

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();

if (!device.IsValid()) return 1;

if (device.GetStatus() == vk_window_lib::GraphicsDevice::Status::Lost) return 2;

if (!device.IsUsable()) return 1;

std::cout << "Device " << device.GetGeneration() << '\n';
```

**Reference**

`GraphicsDevice` is a copyable and movable shared handle. A default-constructed handle is empty. A window that has finished construction gives you its device by value through `GetDevice()`. A valid handle can outlive its window.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `GraphicsDevice() noexcept` | Creates an empty handle. |
| `bool IsValid() const noexcept` | Checks whether the handle references device resources. A lost device can still have a valid handle. |
| `bool IsUsable() const noexcept` | Returns true when `GetStatus()` is `Ready`. |
| `Status GetStatus() const noexcept` | Reports the underlying device’s current status. |
| `std::uint64_t GetGeneration() const noexcept` | Returns the device generation identifier, or zero for an empty handle. |
| `bool IsSameDevice(const GraphicsDevice& other) const noexcept` | Checks whether both handles reference the same device. Two empty handles compare false. |

| `GraphicsDevice::Status` | Description |
| --- | --- |
| `Unavailable` | The handle is empty or the device resources cannot currently submit work. |
| `Ready` | The device, shared pipelines and upload context are usable. |
| `Lost` | Vulkan reported device loss. Recreate affected windows and GPU resources on a new device. |

Set `Window::Options::device` before constructing the second window to select the shared device. Leaving it empty allows automatic reuse or creation.

Example · [Share a texture between windows](examples/shared-device.md)

### Check ownership and sampling access

**Edit the example** · Check ownership and readiness before sampling an optional resource. Skip the texture while it is being written.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
```

Replace the body of `draw` and set its capture list to `[&device, &texture]`

```cpp
if (device.IsSameDevice(texture.GetDevice()) && device.CanSample(texture))
{
    frame.DrawTexture({20, 20, 160, 80}, texture);
}
```

**Reference**

Check ownership with `device.IsSameDevice(resource.GetDevice())` for textures, views, compiled shaders and font faces. To check a texture’s sampling readiness on the device thread use `CanSample`. Drawing checks again when recording the sample.

A recorded sample prevents writes through every alias until all reading frames submit or cancel, including on other windows. This applies to meshes, textures, nine-patches and shader draws. A conflicting `Texture::Update` or offscreen write raises `StateError`. Use separate textures for two versions in one frame.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `bool CanSample(const TextureView& texture) const` | True for committed pixels on this usable device with no active writer. Returns false for empty handles or a foreign device. |

### Read upload counters

**Edit the example** · Measure bytes, submissions and wait time for one upload. These totals include other windows sharing the device.

Additional headers · `<iostream>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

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

Replace the body of `draw` and set its capture list to `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 80}, texture);
```

**Reference**

Handles for the same device share these counters. Subtract two readings to measure uploads across its windows, glyph atlases and textures.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `UploadStats GetUploadStats() const` | Reads cumulative uploads on the device’s owning thread, including after device loss. An empty handle raises `StateError`. |

| `GraphicsDevice::UploadStats` Field | Description |
| --- | --- |
| `std::uint64_t texture_upload_bytes = 0` | Bytes written to upload staging, including alignment padding. |
| `std::uint64_t upload_submissions = 0` | Submitted upload batches. |
| `double upload_wait_ms = 0` | Time waiting for upload fences, in milliseconds. |

## Textures and offscreen drawing

### Cache a background or export a PNG

Include `<vk_window_lib/texture.hpp>` after the application header. Before `app.Run`, allocate a 256 × 256 pixel target. Divide by the window scale because drawing uses logical points.

```cpp
vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({256, 256});
const float side = 256.0f / window.GetDisplayScale();
const vk_window_lib::FrameResult painted = window.GetCanvas().Render(layer, [side](vk_window_lib::Frame& frame) {
    frame.DrawRect({0, 0, side, side}, vk_window_lib::color_gray_100);
});

if (painted != vk_window_lib::FrameResult::Submitted) return 1;
```

Change the original capture to `[&pointer, &layer]` and insert `frame.DrawTexture({20, 20, 256, 256}, layer);` before `DrawCircle`. To export once, add `layer.ReadPixels().SavePng("layer.png");` after the submission check, before `Run`. The file contains only the layer. [Reuse a cached layer](examples/cached-layer.md) · [Export without showing a window](examples/readback.md)

---

[Task index](#task-index) · [Your first window](#your-first-window)

Upload pixels to a `Texture` or draw into a `RenderTexture`. Both can supply a `TextureView` for sampling.

[texture.hpp](../../include/vk_window_lib/texture.hpp) · [graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [drawing.hpp](../../include/vk_window_lib/drawing.hpp)

### Create and upload textures

**Edit the example** · Upload tightly packed RGBA8 bytes and request mipmaps. For a file use `device.LoadTexture("photo.png", true)` instead. Omit source_pixels to allow mip sampling.

Additional headers · `<cstdint>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const std::uint8_t rgba[]{255, 0, 0, 255, 0, 0, 255, 255};
const vk_window_lib::Texture texture = device.CreateTexture({2, 1}, rgba, true);
```

Replace the body of `draw` and set its capture list to `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 80}, texture);
```

**Reference**

Use `CreateTexture` for pixels already in memory and `LoadTexture` for an image file. Include `<vk_window_lib/texture.hpp>` when creating or receiving a `Texture`. Uploads run on the device’s owning thread. Texture dimensions and update regions use physical pixels.

Color textures use premultiplied linear RGBA16 on the GPU. Filtering and mipmap generation weight colors by opacity, so transparent pixels do not add a colored fringe. The base level takes 8 bytes per pixel on the GPU and the default RGBA8 copy takes 4 bytes per pixel on the CPU, excluding staging and mip levels.

Both `CreateTexture` overloads and `LoadTexture` accept a final `GraphicsDevice::TextureReadback` argument after the mipmap flag. Existing calls use `Exact`. For textures used mainly for drawing, `device.CreateTexture(image, false, GraphicsDevice::TextureReadback::Gpu)` skips the CPU copy. This choice also applies to updates and all views of that texture. It does not change filtering or mipmap generation.

Creating or loading a GPU resource requires the owning thread (`ThreadError`), a nonempty handle (`StateError`) and a usable device (`DeviceUnavailableError`). Invalid texture dimensions or upload byte counts raise `TextureUsageError`.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | Uploads tightly packed straight sRGB RGBA8 from the top left. Dimensions must be positive and the byte count must equal `width × height × 4`. Set `generate_mipmaps` to true to generate mipmaps. Requires a usable device and its owning thread. |
| `Texture CreateTexture(const Image& image, bool generate_mipmaps = false) const` | Uploads the size and RGBA8 data of an image under the same validation and threading rules. |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | Decodes an image file synchronously and uploads it. The decoder takes the first image, applies its orientation metadata and converts to straight sRGB RGBA8. Requires a usable device and its owning thread. |
| `RenderTexture CreateRenderTexture(PixelSize size) const` | Allocates a single-level target on the owner thread. Width and height must be positive and within device limits. |

### Update texture pixels

**Edit the example** · Press Space to replace the left pixel. Write before recording a draw that samples the texture.

Additional headers · `<cstdint>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
```

After the event loop, before declaring pointer

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::Key::Space).pressed)
{
    const std::uint8_t green[]{0, 255, 0, 255};
    texture.Update({0, 0, 1, 1}, green);
}
```

Replace the body of `draw` and set its capture list to `[&texture]`

```cpp
frame.DrawTexture({20, 20, 160, 80}, texture, {.filter = vk_window_lib::Canvas::Filter::Nearest});
```

**Reference**

`Texture` is a shared handle to GPU pixels and their creating device. Copying shares both the pixels and later updates. Moving transfers the handle. `Reset()` and destruction release that handle’s references. Pending drawing work can retain the resources until it completes.

| `Texture` member | Behavior |
| --- | --- |
| `Texture() noexcept` | Creates an empty handle. |
| `bool IsValid() const noexcept` | Checks whether this handle holds a texture resource. To inspect its device, call `GetDevice()` and query the device status. |
| `explicit operator bool() const noexcept` | Equivalent to `IsValid()`. |
| `operator TextureView() const noexcept` | Implicitly creates a read-only view of the same resource. It sees subsequent changes and survives `Reset()` on the original handle. |
| `PixelSize GetSize() const` | Returns texture dimensions in pixels. Returns a zero size for an empty handle. |
| `GraphicsDevice GetDevice() const noexcept` | Returns a shared device handle by value. An empty texture yields an empty device. The returned handle can outlive the texture. |
| `void Update(PixelRegion region, std::span<const std::uint8_t> rgba8)` | Replaces a nonempty region on the device thread with packed straight sRGB RGBA8, then rebuilds existing mipmaps. Invalid bounds or byte counts other than `width × height × 4` raise `TextureUsageError`. An empty handle or an unsubmitted sampling frame raises `StateError`. Submitted draws precede the update on the queue. |
| `void Reset() noexcept` | Releases this handle’s texture and device references and leaves it empty. |

Both `ReadPixels` overloads follow the readback mode chosen at creation. [Readback rules](#read-pixels-from-textures-and-views)

### `RenderTexture` offscreen targets

**Edit the example** · Clear an offscreen target to white, paint once and display the same image twice. Omitting the background clears to transparent black.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
vk_window_lib::RenderTexture layer = window.GetDevice().CreateRenderTexture({128, 128});
const float side = 128.0f / window.GetDisplayScale();
const vk_window_lib::FrameResult painted = window.GetCanvas().Render(layer, vk_window_lib::color_white, [side](vk_window_lib::Frame& frame) {
    frame.DrawCircle({side / 2, side / 2}, side / 3, vk_window_lib::color_blue);
});

if (painted != vk_window_lib::FrameResult::Submitted) return 1;
```

Replace the body of `draw` and set its capture list to `[&layer]`

```cpp
frame.DrawTexture({20, 20, 64, 64}, layer);
frame.DrawTexture({100, 20, 128, 128}, layer);
```

**Reference**

To reuse a static grid or background, draw it into a texture and sample it in later frames. The same texture can serve as the input to a shader when you want to adjust its colors.

| `RenderTexture` member | Behavior |
| --- | --- |
| `RenderTexture() noexcept` | Creates an empty target handle. Allocate storage with `GraphicsDevice::CreateRenderTexture`. |
| `bool IsValid() const noexcept` | Reports whether the target exists. Use `CanSample` to check readiness after submission. |
| `explicit operator bool() const noexcept` | Equivalent to `IsValid()`. |
| `operator TextureView() const noexcept` | Implicitly creates a read-only view of the same resource. It sees subsequent changes and survives `Reset()` on the original handle. |
| `PixelSize GetSize() const` | Returns the physical target dimensions or `{0, 0}` for an empty handle. |
| `GraphicsDevice GetDevice() const noexcept` | Returns the creating device or an empty handle. |
| `void Reset() noexcept` | Releases this reference. Copies and views retain the shared target. |

Use the window’s device to allocate a `RenderTexture` in physical pixels. Within `canvas.Render(layer, draw)`, positions use the window’s logical-point scale, and text uses the same font caches. A transparent background clears the target by default. Supply `canvas.Render(layer, background, draw)` for another color.

An offscreen call returns `Submitted` or `Cancelled`, or propagates an exception. A submitted offscreen frame replaces the layer’s previous pixels. After cancellation, the previous committed image is available again. A newly created layer needs its first submission before sampling or readback. Sampling an active writer, starting a second writer, or writing to a resource sampled by an unsubmitted frame raises `StateError`. A foreign device raises `DeviceMismatchError`.

Read back the submitted pixels on the device thread or pass the layer to another drawing command. [Texture readback](#read-pixels-from-textures-and-views) · [Draw a texture](#texture-sampling)

Examples · [Draw an offscreen texture](examples/render-texture.md) · [Reuse a cached layer on refresh](examples/cached-layer.md)

### Use texture views

**Edit the example** · Retain read-only sampling access after resetting the writable handle. A view holds a reference to the pixels and sees subsequent updates through other handles.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
const vk_window_lib::TextureView view = texture;
texture.Reset();
```

Replace the body of `draw` and set its capture list to `[&device, &view]`

```cpp
if (view.IsValid() && device.CanSample(view)) frame.DrawTexture({20, 20, 160, 80}, view);
```

**Reference**

A `TextureView` keeps an uploaded texture or offscreen target alive. Pass it to texture, mesh or shader draws. Changes to the shared resource are visible through existing views.

| `TextureView` member | Behavior |
| --- | --- |
| `TextureView() noexcept` | Creates an empty view. Assign a `Texture` or `RenderTexture` to acquire a reference. |
| `bool IsValid() const noexcept` | Checks for a resource. A target awaiting its first submission still has a valid view. |
| `PixelSize GetSize() const` | Returns base-level pixel dimensions or `{0, 0}` for an empty view. |
| `GraphicsDevice GetDevice() const noexcept` | Returns a shared handle to the creating device or an empty device for an empty view. |

### Texture sampling

**Edit the example** · Crop the second texel, rotate it clockwise and magnify it with nearest sampling. Remove source_pixels to draw the full image.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::GraphicsDevice device = window.GetDevice();
const vk_window_lib::Image image{{2, 1}, {255, 0, 0, 255, 0, 0, 255, 255}};
vk_window_lib::Texture texture = device.CreateTexture(image);
```

Replace the body of `draw` and set its capture list to `[&texture]`

```cpp
vk_window_lib::Canvas::TextureOptions sampling;
sampling.source_pixels = vk_window_lib::PixelRect{1, 0, 1, 1};
sampling.rotation_degrees = 15;
sampling.filter = vk_window_lib::Canvas::Filter::Nearest;
sampling.tint = vk_window_lib::color_white;
frame.DrawTexture({60, 60, 120, 120}, texture, sampling);
```

**Reference**

In an active frame, `DrawTexture(destination, texture)` draws the whole image into a rectangle in logical points. The texture must belong to the window’s device. By default the canvas uses linear filtering and a white tint.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawTexture(Rect destination, const TextureView& texture, const Canvas::TextureOptions& options = {})` | Draws the entire source with default options. Pass named options such as `{.filter = vk_window_lib::Canvas::Filter::Nearest}` to override sampling. |

For a sprite sheet, set `source_pixels` to the frame you want in texture pixels. For pixel art, choose `Canvas::Filter::Nearest` to keep the edges sharp when scaling up.

For `DrawTexture` and `DrawNinePatch`, specifying `source_pixels` selects mip level zero, even for an explicit full-image rectangle. Omit the field to allow mipmaps. A crop clamps sampling half a texel inside each edge, or to the midpoint on an axis narrower than one texel.

| `Canvas::TextureOptions` field | Meaning |
| --- | --- |
| `std::optional<PixelRect> source_pixels{}` | Floating source bounds in texture pixels. Omit for the entire image. The source rectangle must fit within the texture. Zero extent skips drawing and negative extent raises `ArgumentError`. |
| `float rotation_degrees = 0.0f` | Clockwise rotation around the destination center. Defaults to zero. |
| `Filter filter = Filter::Linear` | Defaults to `Canvas::Filter::Linear`. Use `Canvas::Filter::Nearest` for nearest-neighbor sampling. Other enum values raise `ArgumentError`. |
| `Color tint = color_white` | Straight sRGB tint. The renderer converts RGB to linear before multiplication and multiplies opacity separately. |

A recorded sample keeps the texture alive and prevents updates until the frame submits or cancels. [Shared resource access](#check-ownership-and-sampling-access)

### Nine-patch panels

**Edit the example** · Use a panel image at least 25 pixels wide and high. Keep twelve pixels on each edge and stretch the center.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

```cpp
const vk_window_lib::Texture panel = window.GetDevice().LoadTexture("panel.png");
```

Replace the body of `draw` and set its capture list to `[&panel]`

```cpp
vk_window_lib::NinePatchOptions patch;
patch.insets = {12, 12, 12, 12};
frame.DrawNinePatch({20, 20, 320, 160}, panel, patch);
```

**Reference**

`NinePatchOptions` defaults to the full texture (`source_pixels = std::nullopt`), zero borders (`PatchInsets insets{}`) and `tint = color_white`. The corners keep their size when space permits. The edges stretch along one axis and the center stretches along both.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)` | Draws in the active frame. The source rectangle and its `left`, `top`, `right` and `bottom` insets are in texture pixels. The insets must be nonnegative and fit within the source, which must fit within the texture. Each border uses the same numeric width in destination logical points. If the destination is too small, opposite borders shrink proportionally along that axis. |

For both texture draws, a zero source or destination extent skips drawing after validation. Negative extents, out-of-bounds sources or invalid insets raise `ArgumentError`. The texture must still be sampleable.

### Read pixels from textures and views

**Edit the example** · Read the middle 64 × 64 pixels after submission. Omit the rectangle for the full image. The same calls work through a TextureView.

Additional headers · `<vk_window_lib/texture.hpp>`

Before `app.Run`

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

**Reference**

Read back on the device thread. In `Exact` mode, uploaded textures return the latest RGBA8 bytes from a CPU copy, including RGB under zero alpha. Reading a canvas, a render texture or an uploaded texture in `Gpu` mode waits for the GPU copy and converts premultiplied linear RGBA16 to straight sRGB RGBA8. For uploaded textures in `Gpu` mode, fully transparent pixels lose their RGB and low alpha can cause rounding errors. Every result owns its pixels.

| `Texture` / `RenderTexture` / `TextureView` member | Behavior |
| --- | --- |
| `Image ReadPixels() const` | Reads the whole base mip in physical pixels. Only uploaded textures in `Exact` mode preserve the original RGBA8 bytes exactly. |
| `Image ReadPixels(PixelRegion region) const` | Reads a nonempty rectangle from the base mip. The origin is the top left of the texture. The returned image has the dimensions of the region. |

An invalid pixel region raises `ArgumentError`. An empty handle, active writer or missing first submission raises `StateError`. An unusable device raises `DeviceUnavailableError`.

Example · [Save a render texture as PNG](examples/readback.md)

## `Shader` pipelines and GLSL

### Draw a GLSL gradient behind the dot

Compile the shader once before `app.Run`. The native `shade` function receives texture coordinates and returns straight linear RGBA.

```cpp
const vk_window_lib::Shader gradient = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        return vec4(uv.x, uv.y, 0.25, 1.0);
    }
)");
```

Use `[&pointer, &gradient, &window]` and insert these lines before `DrawCircle`. Reading the size on each redraw keeps the gradient fitted to the window.

```cpp
const vk_window_lib::Size size = window.GetSize();
frame.DrawShader({0, 0, size.width, size.height}, gradient);
```

For an animated effect, see [Shadertoy time and frame inputs](examples/gradient.md). For image filters, see [native parameters](examples/grayscale.md) and [offscreen layers](examples/layer-shader.md).

---

[Task index](#task-index) · [Your first window](#your-first-window)

Load a file once with `LoadShader`, or pass the same source text to `CreateShader`. Copies of a `Shader` share the compiled pipeline on that device.

[shader.hpp](../../include/vk_window_lib/shader.hpp) · [graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [drawing.hpp](../../include/vk_window_lib/drawing.hpp)

### Compile and load shaders

**Edit the example** · Load `auroras.fs` from the [raylib example](examples/load-shader.md) once. Check the selected entry format before passing effect inputs.

Before `app.Run`

```cpp
const vk_window_lib::Shader effect = window.GetDevice().LoadShader("auroras.fs");

if (!effect.IsValid() || effect.GetFormat() != vk_window_lib::Shader::Format::Raylib) return 1;
```

Replace the body of `draw` and set its capture list to `[&effect]`

```cpp
frame.DrawShader({0, 0, 400, 240}, effect, vk_window_lib::Shader::Inputs{});
```

**Reference**

Use `CreateShader` for GLSL source strings and `LoadShader` for a fragment shader file. Supply custom vertex code through `CreateShader`.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | Compiles GLSL with a `shade`, `main` or `mainImage` entry point on the device’s owning thread. An empty vertex source selects the standard vertex transformation. |
| `Shader CreateShader(std::string_view fragment, Shader::Format format, std::string_view vertex = {}) const` | Selects the fragment format explicitly. A mismatched entry point raises `ShaderError`. |
| `Shader LoadShader(std::string_view path, Shader::Format format = Shader::Format::Auto) const` | Reads a UTF-8 fragment file (optional BOM) and calls `CreateShader`. Empty paths and embedded NULs in paths raise `ArgumentError`. File or compilation failures raise `ShaderError` with the path. |

Empty fragment source, embedded NUL in GLSL or compilation errors raise `ShaderError`. An unknown format value raises `ArgumentError`.

### Select a shader format

**Edit the example** · Explicitly select a single-pass Shadertoy entry. Use Auto for detection or Native for a shade function.

Before `app.Run`

```cpp
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(R"(
    void mainImage(out vec4 color, in vec2 coord)
    {
        color = vec4(coord / iResolution.xy, 0.5, 1.0);
    }
)", vk_window_lib::Shader::Format::Shadertoy);
```

Replace the body of `draw` and set its capture list to `[&effect]`

```cpp
frame.DrawShader({0, 0, 400, 240}, effect, vk_window_lib::Shader::Inputs{});
```

**Reference**

Use `effect.GetFormat()` to inspect the chosen entry point. Select one explicitly with `device.LoadShader(path, Shader::Format::Raylib)` or `device.CreateShader(source, Shader::Format::Shadertoy)`.

| `Shader::Format` | Fragment entry and color space |
| --- | --- |
| `Auto` | Detects active definitions after preprocessing. Tries `shade`, then `main`, then `mainImage`. |
| `Native` | `vec4 shade(vec2 uv)` returns straight linear RGBA. Explicit selection skips detection. |
| `Raylib` | `void main()` writes straight sRGB to `finalColor`. |
| `Shadertoy` | `void mainImage(out vec4 color, in vec2 coord)` writes straight sRGB to `color`. |

| `Shader` member | Behavior |
| --- | --- |
| `Shader() noexcept` | Creates an empty handle. |
| `bool IsValid() const noexcept` | Reports whether the handle holds a compiled pipeline. |
| `Shader::Format GetFormat() const noexcept` | Returns the resolved format, or `Auto` for an empty handle. |
| `GraphicsDevice GetDevice() const noexcept` | Returns the creating device by value, or an empty device for an empty shader. |

### Set parameters and texture inputs

**Edit the example** · Pass native parameters separately from imported effect inputs. The C++ element at `[0][0]` maps to `canvas.params[0].x`.

Before `app.Run`

```cpp
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(R"(
    vec4 shade(vec2 uv)
    {
        return vec4(uv, canvas.params[0].x, 1.0);
    }
)");
```

Replace the body of `draw` and set its capture list to `[&effect]`

```cpp
vk_window_lib::Shader::Parameters parameters{};
parameters[0][0] = 0.75f;
frame.DrawShader({20, 20, 300, 160}, effect, parameters);
```

**Reference**

Use `Shader::Parameters` for native shaders and `Shader::Inputs` for imported effects. Passing nonzero raw parameters to an effect or supplying a mouse position, nonzero time or frame to a native shader raises `ArgumentError`. All formats allow omitted parameters and texture sources.

`Shader::Parameters` is `std::array<std::array<float, 4>, 4>`. An omitted parameter block is zero-initialized.

| `Shader::Inputs` field and default | Behavior |
| --- | --- |
| `float time = 0` | Elapsed seconds supplied by the caller. Update on each draw for animation. |
| `std::optional<Point> mouse{}` | Logical coordinates relative to the destination’s top left. For an untransformed rectangle subtract its origin from the pointer. An omitted mouse maps to zero in shader coordinates. |
| `std::int32_t frame = 0` | Frame number supplied by the caller. Repeating the draw does not advance it. |
| `std::span<const TextureView> sources{}` | Borrows up to `Shader::max_sources` (4) views until `DrawShader` records them. Use an array of views for multiple textures. |

For a native shader, `Shader::Inputs{.sources = views}` is also valid if the other inputs keep their defaults.

### Draw with a shader

**Edit the example** · Mix two textures in a single pass. Use sampleSource(uv) and pass only one texture for a single input.

Additional headers · `<span>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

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

Replace the body of `draw` and set its capture list to `[&texture, &second, &blend]`

```cpp
const vk_window_lib::TextureView sources[]{texture, second};
frame.DrawShader({20, 20, 320, 160}, blend, std::span<const vk_window_lib::TextureView>{sources});
```

**Reference**

Pass a compiled `Shader` to `frame.DrawShader` with parameters and any source textures.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Parameters& parameters = {})` | Draws a procedural shader with no source images. Supply parameters directly as the third argument. |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Inputs& inputs)` | Supplies named inputs for `main` or `mainImage`. The draw copies the values and retains the textures in `inputs.sources`. |
| `void DrawShader(Rect destination, const Shader& shader, const TextureView& source, const Shader::Parameters& parameters = {})` | Binds one texture to slot zero. Native shaders read it with `sampleSource(uv)`, raylib with `texture0` and Shadertoy with `iChannel0`. |
| `void DrawShader(Rect destination, const Shader& shader, std::span<const TextureView> sources, const Shader::Parameters& parameters = {})` | Binds textures in span order under the same drawing and lifetime rules as `DrawShader`. All sources must be sampleable on the canvas device. Passing more than `Shader::max_sources` (four) raises `ArgumentError`. |

All overloads use a destination in logical points under the current transform and clip. An empty shader raises `StateError`. The shader and every supplied texture must belong to this device (`DeviceMismatchError`). Sources must be sampleable. A zero extent skips drawing after validation. Negative extents or more than four sources raise `ArgumentError`. The draw copies the parameters and retains the shader and sampled resources for GPU execution.

Example · [Apply a shader to an offscreen layer](examples/layer-shader.md)

### Use a raylib or Shadertoy effect

**Edit the example** · Animate an imported shader. Subtract the destination origin from the pointer, and advance the frame number only after a successful submission.

Additional headers · `<cstdint>`

Before `app.Run`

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

Replace the body of `draw` and set its capture list to `[&pointer, &start, &index, &effect]`

```cpp
vk_window_lib::Shader::Inputs inputs;
inputs.time = static_cast<float>(vk_window_lib::Application::Now() - start);
inputs.frame = index;
inputs.mouse = vk_window_lib::Point{pointer.x - 20, pointer.y - 20};
frame.DrawShader({20, 20, 400, 240}, effect, inputs);
```

After Render, before waiting

```cpp
if (result == vk_window_lib::FrameResult::Submitted) ++index;
```

Replace both wait branches, keep return true

```cpp
app.WaitEvents(1.0 / 60.0);
```

**Reference**

The library recognizes raylib-style `void main()` writing `finalColor` and single-pass Shadertoy `void mainImage(out vec4 color, in vec2 coord)`. An optional `#version 330` or `#version 450` may include `core`. The file extension is unrestricted.

| Input | raylib | Shadertoy |
| --- | --- | --- |
| Destination size in physical pixels before canvas transforms | `vec2 resolution` | `vec3 iResolution` with Z = 1 |
| Pixel position from the bottom left of the rectangle | `gl_FragCoord.xy` | Second argument of `mainImage` |
| `Shader::Inputs::time` in seconds and integer `frame`, both default to zero | `float time`, `int frame` | `float iTime`, `int iFrame` |
| `mouse` as a local `Point` from the top left in logical units, converted to bottom-left pixels. Omit for (0, 0). | `vec2 mouse` | `iMouse.xy`, with Z and W zero |
| `sources` as a span of up to four `TextureView`s | `texture(texture0, fragTexCoord)` uses the first source with top-left UVs | `texture(iChannel0, uv)` through `iChannel3` use bottom-left UVs |

Both forms use straight sRGB for texture reads and output. The canvas clamps the output to [0, 1] and converts RGB to linear before blending. `fragColor`, `colDiffuse` and missing textures are opaque white. Use simple individual declarations and two-argument `texture` calls. Custom uniforms, additional passes and other sampler operations require manual adaptation. An optional `vertex` function can read `canvas.time`, `canvas.frame`, `canvas.mouse`, `canvas.resolution` and `canvas.targetSize`.

Examples · [Load a raylib fragment shader](examples/load-shader.md) · [Animate a Shadertoy gradient](examples/gradient.md)

### Write a native canvas shader

**Edit the example** · Supply a vertex function as a second source string. This offsets the right edge downward by 16 physical pixels.

Before `app.Run`

```cpp
const vk_window_lib::Shader effect = window.GetDevice().CreateShader(
    "vec4 shade(vec2 uv) { return vec4(uv, 0.4, 1.0); }",
    "vec2 vertex(vec2 position, vec2 uv) { return position + vec2(0.0, uv.x * 16.0); }");
```

Replace the body of `draw` and set its capture list to `[&effect]`

```cpp
frame.DrawShader({20, 20, 320, 160}, effect);
```

**Reference**

Implement `shade(vec2 uv)` for direct access to the four parameter vectors and linear color.

| GLSL interface | Meaning |
| --- | --- |
| `vec4 shade(vec2 uv)` | Required fragment function. UV runs from `(0, 0)` at top left to `(1, 1)` at bottom right. Return straight linear RGBA. The canvas premultiplies before blending. |
| `vec4 sampleSource(vec2 uv)` | Fragment helper for linear-filtered sampling in straight linear RGBA. Accepts an uploaded texture or a submitted render texture. An omitted source samples as opaque white. |
| `vec4 sampleSource(int index, vec2 uv)` | Samples a source bound by `DrawShader`. Slots are numbered 0 through 3, and unbound slots return opaque white. `sampleSource(uv)` reads slot zero. |
| `vec2 vertex(vec2 position, vec2 uv)` | Optional vertex function. Receives the transformed position in target pixels, with Y increasing downward. Return the new position in the same space. Omitting the function preserves the position. |
| `canvas.targetSize`, `canvas.params[0..3]` | Both stages receive the target dimensions in physical pixels and four `vec4` parameter values. In C++, `Shader::Parameters` is a 4 × 4 array of floats. Omitted parameters are zero. |

Supply function definitions and any helper functions. The library supplies GLSL 450, `main`, stage inputs and outputs, texture bindings and the push constant block. The supported SPIR-V capabilities are `Shader`, `Matrix`, `ImageQuery` and `DerivativeControl`. Source or interface errors and unsupported capabilities raise `ShaderError` with stage diagnostics.

Example · [Control grayscale with native shader parameters](examples/grayscale.md)

## Audio playback

### Play a sound on a click

Include `<vk_window_lib/audio.hpp>` after the application header. Put `click.wav` in the working directory. Before `app.Run`, open the output device and load the sound.

```cpp
vk_window_lib::AudioDevice audio = vk_window_lib::AudioDevice::OpenDefault();
vk_window_lib::Sound click = audio.LoadSound("click.wav");
```

Insert this inside the `while` loop after the close check. Replaying a single voice from the beginning cuts off its previous playback.

```cpp
if (event->type == vk_window_lib::Input::Event::Type::MousePress && event->button == vk_window_lib::Input::MouseButton::Left)
{
    click.Stop();
    click.Play();
}
```

---

[Task index](#task-index) · [Your first window](#your-first-window)

An `AudioDevice` mixes sounds on the default output device. Playback continues independently of the window event loop.

[audio.hpp](../../include/vk_window_lib/audio.hpp)

### Load and mix sounds

**Edit the example** · Stream music at reduced gain and play a short effect on a click. Load separate voices for overlapping effects.

Additional headers · `<vk_window_lib/audio.hpp>`

Before `app.Run`

```cpp
vk_window_lib::AudioDevice audio = vk_window_lib::AudioDevice::OpenDefault();
vk_window_lib::Sound music = audio.OpenMusic("music.mp3");
vk_window_lib::Sound click = audio.LoadSound("click.wav");
audio.SetVolume(0.8f);
music.SetVolume(0.4f);
music.SetLooping(true);
music.Play();
```

After the event loop, before declaring pointer

```cpp
if (input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left).pressed) click.Play();
```

**Reference**

Use `LoadSound` for a short effect you play repeatedly. For a longer track, `OpenMusic` streams the file during playback. Both accept UTF-8 paths to WAV, FLAC or MP3 files.

| `AudioDevice` member | Behavior |
| --- | --- |
| `static AudioDevice OpenDefault()` | Opens the default output device. Copies share this device and its mixer. |
| `AudioDevice(const AudioDevice&) noexcept` | Shares the output device and master volume. |
| `AudioDevice& operator=(const AudioDevice&) noexcept` | Releases the previous reference and shares the assigned mixer. |
| `Sound LoadSound(std::string_view path) const` | Decodes the whole file into memory and returns a voice ready to play. |
| `Sound OpenMusic(std::string_view path) const` | Opens a streaming voice. Keep the source file available during playback. |
| `void SetVolume(float volume)` | Sets gain for every voice in this mixer. Zero mutes, one preserves level. Negative or nonfinite values raise `ArgumentError`. |

A `Sound` keeps its device alive. Copies share the playback position, volume and loop setting. To overlap two plays of the same effect, load a separate voice for each. Empty paths and paths containing NUL raise `ArgumentError`. Device, file and playback failures raise `Error`.

### Control playback

**Edit the example** · Space toggles pause, Right seeks ahead five seconds, and Home stops and rewinds.

Additional headers · `<algorithm>`, `<vk_window_lib/audio.hpp>`

Before `app.Run`

```cpp
vk_window_lib::AudioDevice audio = vk_window_lib::AudioDevice::OpenDefault();
vk_window_lib::Sound music = audio.OpenMusic("music.mp3");
music.Play();
```

After the event loop, before declaring pointer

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

**Reference**

Use `Pause` to keep the playback position or `Stop` to rewind. Copies of a `Sound` control the same playback instance.

| `Sound` member | Behavior |
| --- | --- |
| `Sound(const Sound&) noexcept` | Shares the same playback cursor, gain and loop state. |
| `Sound& operator=(const Sound&) noexcept` | Releases the previous reference and shares the assigned voice. |
| `void Play()` | Starts or resumes playback. Calling it after the end restarts the track. |
| `void Pause()` | Pauses playback at the current position. |
| `void Stop()` | Stops playback and returns the cursor to the beginning. |
| `void Seek(float seconds)` | Sets the cursor to a finite time from zero to the track duration, inclusive. Other values raise `ArgumentError`. |
| `void SetLooping(bool looping)` | Sets whether playback repeats at the end of the track. |
| `void SetVolume(float volume)` | Sets this voice’s gain. Both master and voice gain must be finite and nonnegative. A value of 1 preserves the original volume. Invalid values raise `ArgumentError`. |
| `bool IsPlaying() const` | Reports whether the voice is playing. |
| `float GetPosition() const` | Returns the current playback cursor in seconds. |
| `float GetDuration() const` | Returns the track length in seconds, the upper bound accepted by `Seek`. |

## Build and version

### Show the library version in the title

Include `<vk_window_lib/version.hpp>` before the window header. Immediately after declaring `window`, set its title to the version of the headers used to build the app.

```cpp
window.SetTitle(vk_window_lib::kVersionString);
```

---

[Task index](#task-index) · [Your first window](#your-first-window)

Link the CMake target `vk_window_lib::vk_window_lib` from a C++20 project. [Build and installation](../../README.md#install-and-link)

[version.hpp](../../include/vk_window_lib/version.hpp)

### Platform dependencies

**Edit the example** · Select the loader when configuring the library on macOS. To return to direct MoltenVK linking set the option to OFF. To build the desktop demo on either platform add `-DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON`. Set `-DVK_WINDOW_LIB_WERROR=ON` to treat project warnings as errors.

At the repository root

```sh
cmake --preset macos -DVK_WINDOW_LIB_USE_VULKAN_LOADER=ON
cmake --build --preset macos
```

**Reference**

The default macOS build links MoltenVK directly. Configuring with `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` selects the Vulkan loader and requires an installed MoltenVK ICD at runtime. Windows uses the Vulkan loader and the installed GPU driver. [Build dependencies](../../README.md#build-requirements)

On Windows, if you need `windows.h` or `windowsx.h`, include them before the library headers. The library undefines `DrawText`, `IsMinimized` and `IsMaximized` so these macros cannot rewrite member calls. If Win32 headers define them later, undefine them again. Native code can call `DrawTextW`, `DrawTextA`, `IsIconic` and `IsZoomed`.

### Check the library version

**Edit the example** · Require at least 1.4.0 at compile time. Its encoded value is `1 × 10000 + 4 × 100 + 0 = 10400`. For an exact version in CMake use `find_package(vk_window_lib 1.4.0 EXACT CONFIG REQUIRED)`.

Additional headers · `<vk_window_lib/version.hpp>`

After the includes, before main

```cpp
static_assert(vk_window_lib::kVersion >= 10400, "Requires vk_window_lib 1.4.0 or later");
```

**Reference**

Use `kVersionString` in an About dialog or a log. For a compile-time check, compare `kVersion` or use the individual version macros in a preprocessor condition.

| Symbol | Meaning |
| --- | --- |
| `kVersionString` | Compile-time `std::string_view` in `major.minor.patch` form. |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | Compile-time integer version components for preprocessor checks. |
| `kVersion` | Compile-time `std::uint32_t` encoded as `major * 10000 + minor * 100 + patch`. |

## Errors and recovery

### Report startup and rendering failures

Add `#include <cstdio>` before `<functional>` and `#include <vk_window_lib/errors.hpp>` after the application header. Insert `try` between `int main()` and its opening brace. Append the handlers below after the closing brace of `main`.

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

A normal `FrameResult::Retry` stays in the event loop. To continue after a device loss, follow the [recovery procedure](#recover-from-device-loss) before submitting more work.

---

[Task index](#task-index) · [Your first window](#your-first-window)

Catch `vk_window_lib::Error` to handle library exceptions. Use the derived type to decide whether a resource can be reused.

[errors.hpp](../../include/vk_window_lib/errors.hpp)

### Recognize library exceptions

**Edit the example** · Handle invalid user settings at the call site. Leave unexpected device errors to the outer handler.

Additional headers · `<iostream>`, `<vk_window_lib/errors.hpp>`

Before `app.Run`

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

**Reference**

Catch `const vk_window_lib::Error&` for a library failure and read its `what()` message. Standard exceptions such as allocation failures can also propagate. The arrow points from an exception to its direct base.

| Error type and direct base | Description |
| --- | --- |
| `Error` → `std::runtime_error` | Common library exception base. |
| `UsageError` → `Error` | The call violates an API precondition on arguments, state, call order or the calling thread. |
| `ArgumentError` → `UsageError` | General error for invalid argument values or combinations, such as `maximized = true` with `resizable = false`. |
| `StateError` → `UsageError` | The current object or frame state prevents the operation, as when calling `Maximize()` on a non-resizable window. |
| `ThreadError` → `UsageError` | The call must run on the thread that owns the relevant window runtime or graphics device. |

In `Window::Options`, an embedded NUL in `title` raises `ArgumentError`. The same character in `font.path` raises `FontConfigurationError`, which derives from [`FontUsageError`](#identify-specific-failures). Catch `const vk_window_lib::UsageError&` to handle both.

### Identify specific failures

**Edit the example** · Keep the window usable when an optional image is missing or cannot be decoded. More specific handlers must come first.

Additional headers · `<iostream>`, `<vk_window_lib/errors.hpp>`, `<vk_window_lib/texture.hpp>`

Before `app.Run`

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

Replace the body of `draw` and set its capture list to `[&pointer, &icon]`

```cpp
if (icon.IsValid()) frame.DrawTexture({10, 10, 48, 48}, icon);

else frame.DrawCircle(pointer, 10, vk_window_lib::color_blue);
```

**Reference**

Catch a specific exception before its base class when it needs different handling. The arrow points to the direct base.

| Error type and direct base | Description |
| --- | --- |
| `FontUsageError` → `UsageError` | Invalid font configuration or unmet glyph precondition. |
| `FontConfigurationError` → `FontUsageError` | Invalid font size, layout option, alignment or atlas configuration. |
| `GlyphCacheMissError` → `FontUsageError` | A required glyph was not cached before drawing or measuring ink. |
| `GlyphUnavailableError` → `FontUsageError` | The font source cannot supply a required glyph. |
| `TextureUsageError` → `ArgumentError` | Invalid texture creation or upload arguments. |
| `DeviceMismatchError` → `UsageError` | The texture, shader or font face belongs to a different graphics device. |
| `WindowError` → `Error` | A native window operation failed. |
| `GraphicsError` → `Error` | The renderer could not complete a graphics operation. |
| `ShaderError` → `GraphicsError` | GLSL compilation or shader interface validation failed. |
| `DeviceUnavailableError` → `GraphicsError` | The device or its configuration cannot perform the requested operation. |
| `SurfaceError` → `GraphicsError` | The native surface or required presentation support is unavailable. |
| `CompositionDeviceLostError` → `SurfaceError` | The Windows composition device was removed, reset or hung. `GetCode()` returns the DXGI HRESULT. Recreate the affected window. The shared Vulkan device may still be usable. |
| `UploadError` → `GraphicsError` | The shared upload context could not continue after a failure. |
| `GraphicsMemoryError` → `GraphicsError` | Compatible graphics memory could not be allocated. |
| `FontError` → `Error` | The system font engine or glyph atlas could not complete the requested work. |
| `FontLoadError` → `FontError` | The font or a font instance could not be loaded. |
| `FontLayoutError` → `FontError` | Text shaping failed. |
| `FontRasterizationError` → `FontError` | Glyph bitmap creation failed. |
| `FontCapacityError` → `FontError` | A glyph bitmap exceeds the atlas page size or the font source cannot register another face. |
| `ImageError` → `Error` | An image could not be read, decoded, encoded or saved. |
| `ImageOpenError` → `ImageError` | Failed to open an image source or create the temporary PNG output file. |
| `ImageDecodeError` → `ImageError` | Image decoding or conversion failed. |
| `ImageFormatError` → `ImageError` | Unsupported image dimensions or an RGBA8 byte count that disagrees with the image size. |
| `VulkanError` → `GraphicsError` | A Vulkan operation failed with a raw result code. |
| `DeviceLostError` → `VulkanError` | Vulkan reported that the graphics device was lost. Its resources can no longer submit work. |

### Read diagnostics and native codes

**Edit the example** · Add these handlers before the general Error handler in this chapter. Keep the VulkanError handler for VkResult. The two GetCode methods belong to different error domains.

Additional headers · `<iostream>`

Inside the exception example, before catch (const vk_window_lib::Error& error)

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

**Reference**

For a log entry, start with the message from `what()`. When tracing a native failure, `WindowError::GetCode()` supplies the GLFW code and `VulkanError::GetResult()` supplies the Vulkan result.

| Interface | Behavior |
| --- | --- |
| `const char* Error::what() const noexcept` | Returns the diagnostic message. It includes cleanup context when available. |
| `WindowError(const std::string& message, int code = 0)` | Constructs an error with an optional raw GLFW code stored as `int`. |
| `int WindowError::GetCode() const noexcept` | Returns the stored GLFW code. Zero means no GLFW result was supplied. |
| `CompositionDeviceLostError(const std::string& message, std::int32_t code)` | Stores the Windows composition failure and its DXGI HRESULT. |
| `std::int32_t CompositionDeviceLostError::GetCode() const noexcept` | Returns the stored HRESULT. Recreate the affected window and check the shared Vulkan device separately. |
| `VulkanError(const std::string& message, std::int32_t result)` | Constructs an error with a raw `VkResult` stored as `std::int32_t`. |
| `std::int32_t VulkanError::GetResult() const noexcept` | Returns the stored Vulkan result. `DeviceLostError` exposes the same accessor through inheritance. |
| `DeviceLostError(const std::string& message, std::int32_t result)` | Constructs a device-loss error with the supplied message and Vulkan result. |

Except for `ShaderError`, the message-only exception classes accept `explicit T(const std::string& message)` and `explicit T(const char* message)`, where `T` is the exception type. `ShaderError` declares only `explicit ShaderError(const std::string& message)`.

### Recover from device loss

**Edit the example** · For this single-window program, recreate the window once on device loss. Keep the application outside the retry loop. Put all per-device initialization inside the helper. A second failure propagates to the outer handler. For multiple windows follow the rules below.

In the exception example, wrap everything from the window declaration through the end of app.Run in a local lambda named runWindow. Put the following code immediately after it. Start the lambda with `const std::function<void()> runWindow = [&app] {` and end it with `};`.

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

**Reference**

After `DeviceLostError`, stop submitting work on that device. Destroy its windows, create a window with an empty `Window::Options::device` and recreate textures, render targets, shaders and font faces. Prepare glyphs again. For `CompositionDeviceLostError`, check `GetDevice().GetStatus()`. If it is `Ready`, recreate the affected window and reuse resources on the shared device.
