# vk_window_lib API

English · [中文](../zh-CN/API.md) · [Examples](examples/README.md)

`Application` dispatches events for all windows. Each `Window` owns an `Input` and a `Canvas`. Call `Canvas::Render` to record drawing commands on the `Frame&` passed to your callback.

Choose a feature and a task below. Tables show member signatures in the scope of the named type. All types and functions belong to `vk_window_lib`. [Build and installation](../../README.md#install-and-link)

| Feature | Tasks |
| --- | --- |
| [Application and event loop](#application-and-event-loop) | [Ownership and threads](#ownership-and-threads) · [Run the event loop](#run-the-event-loop) · [Measure elapsed time](#measure-elapsed-time) · [Enumerate displays](#enumerate-displays) · [Read and write clipboard text](#read-and-write-clipboard-text) |
| [Window management](#window-management) | [Create a window](#create-a-window) · [Set initial window options](#set-initial-window-options) · [Position, size and scale](#position-size-and-scale) · [Resize policy and live resize](#resize-policy-and-live-resize) · [Choose a display and enter fullscreen](#choose-a-display-and-enter-fullscreen) · [Visibility and focus](#visibility-and-focus) · [Minimize, maximize and restore](#minimize-maximize-and-restore) · [Window level and mouse passthrough](#window-level-and-mouse-passthrough) · [Title and draggable area](#title-and-draggable-area) · [Transparency and background colors](#transparency-and-background-colors) · [Configure the native backdrop](#configure-the-native-backdrop) · [Query backdrop support](#query-backdrop-support) · [Request window closure](#request-window-closure) |
| [Input](#input) | [Read the event queue](#read-the-event-queue) · [Event types and fields](#event-types-and-fields) · [Track touch contacts and gestures](#track-touch-contacts-and-gestures) · [Read the input snapshot](#read-the-input-snapshot) · [Keys and mouse buttons](#keys-and-mouse-buttons) · [Pointer and scrolling](#pointer-and-scrolling) · [Query the live pointer](#query-the-live-pointer) · [Set the cursor shape and mode](#set-the-cursor-shape-and-mode) · [Read committed text](#read-committed-text) · [Check input capabilities](#check-input-capabilities) · [Gamepad input](#gamepad-input) |
| [Geometry and colors](#geometry-and-colors) | [Points, rectangles and pixels](#points-rectangles-and-pixels) · [Colors and palettes](#colors-and-palettes) · [Affine transforms](#affine-transforms) · [World and screen coordinates](#world-and-screen-coordinates) · [Test intersections](#test-intersections) · [Evaluate a cubic Bézier curve](#evaluate-a-cubic-bézier-curve) |
| [Frame submission and redraw](#frame-submission-and-redraw) | [Submit a frame with `Render`](#submit-a-frame-with-render) · [Frame size, clearing and cancellation](#frame-size-clearing-and-cancellation) · [Handle frame results](#handle-frame-results) · [Partial redraw](#partial-redraw) · [Read window pixels](#read-window-pixels) · [Read draw and presentation counters](#read-draw-and-presentation-counters) |
| [2D shapes and drawing state](#2d-shapes-and-drawing-state) | [Shapes and outlines](#shapes-and-outlines) · [Draw cubic Bézier curves](#draw-cubic-bézier-curves) · [Triangle meshes](#triangle-meshes) · [Blend modes](#blend-modes) · [Transform stack](#transform-stack) · [Scissor rectangles](#scissor-rectangles) |
| [Fonts and text](#fonts-and-text) | [Configure the default font](#configure-the-default-font) · [Load and share a font](#load-and-share-a-font) · [Select a face and size](#select-a-face-and-size) · [Cache and remove glyphs](#cache-and-remove-glyphs) · [Measure text with `MeasureText`](#measure-text-with-measuretext) · [Draw cached text](#draw-cached-text) |
| [CPU images](#cpu-images) | [Load and decode images](#load-and-decode-images) · [Decode images in the background](#decode-images-in-the-background) · [Crop, resize and save PNG](#crop-resize-and-save-png) |
| [Graphics devices](#graphics-devices) | [Obtain and share a device](#obtain-and-share-a-device) · [Check ownership and sampling access](#check-ownership-and-sampling-access) · [Read upload counters](#read-upload-counters) |
| [Textures and offscreen drawing](#textures-and-offscreen-drawing) | [Create and upload textures](#create-and-upload-textures) · [Update texture pixels](#update-texture-pixels) · [`RenderTexture` offscreen targets](#rendertexture-offscreen-targets) · [Use texture views](#use-texture-views) · [Texture sampling](#texture-sampling) · [Nine-patch panels](#nine-patch-panels) · [Read pixels from textures and views](#read-pixels-from-textures-and-views) |
| [`Shader` pipelines and GLSL](#shader-pipelines-and-glsl) | [Compile and load shaders](#compile-and-load-shaders) · [Select a shader format](#select-a-shader-format) · [Set parameters and texture inputs](#set-parameters-and-texture-inputs) · [Draw with a shader](#draw-with-a-shader) · [Use a raylib or Shadertoy effect](#use-a-raylib-or-shadertoy-effect) · [Write a native canvas shader](#write-a-native-canvas-shader) |
| [Audio playback](#audio-playback) | [Load and mix sounds](#load-and-mix-sounds) · [Control playback](#control-playback) |
| [Build and version](#build-and-version) | [Platform dependencies](#platform-dependencies) · [Check the library version](#check-the-library-version) |
| [Errors and recovery](#errors-and-recovery) | [Recognize library exceptions](#recognize-library-exceptions) · [Identify specific failures](#identify-specific-failures) · [Read diagnostics and native codes](#read-diagnostics-and-native-codes) · [Recover from device loss](#recover-from-device-loss) |

## Application and event loop

Use `Application` for the event loop, clock, displays and clipboard. It also publishes [gamepad snapshots](#gamepad-input) for all windows.

[application.hpp](../../include/vk_window_lib/application.hpp)

### Ownership and threads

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

For frame timing, subtract the previous value of `Application::Now()` from the current one.

| `Application` member | Behavior |
| --- | --- |
| `static double Now()` | Reads the GLFW clock in seconds while the runtime is initialized. Subtract two readings to measure an interval. Calling before initialization raises `WindowError`. |

### Enumerate displays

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

### Read and write clipboard text

For a paste command, read the clipboard through `Application` on the main thread. An empty string means text is available and contains zero characters. An empty optional means the clipboard has no text.

| `Application` member | Behavior |
| --- | --- |
| `std::optional<std::string> GetClipboardText() const` | Returns an owned copy of the clipboard’s UTF-8 text when available. |
| `void SetClipboardText(std::string_view text) const` | Writes UTF-8 text to the system clipboard. Invalid UTF-8 or an embedded NUL raises `ArgumentError`. |

Native clipboard failures raise `WindowError`.

## Window management

Each window owns its canvas and input and can share its graphics device with other windows. [`GetCanvas()`](#frame-submission-and-redraw) · [`GetInput()`](#input) · [`GetDevice()`](#obtain-and-share-a-device)

[window.hpp](../../include/vk_window_lib/window.hpp)

### Create a window

Construct `Window` with no arguments for the defaults, or pass `Window::Options` to choose the initial settings. The window owns its `Canvas` and `Input`. References borrowed from the window expire when it is destroyed.

| `Window` member | Behavior |
| --- | --- |
| `Window()` | Creates a window with default `Options`. |
| `explicit Window(const Options& options)` | Validates options and creates native and drawing resources. Invalid options raise `UsageError` subclasses. |
| `~Window()` | Releases drawing resources before the native window. Destruction during its drawing callback or native dispatch or on a different thread terminates the process. |
| `Canvas& GetCanvas() noexcept`<br>`const Canvas& GetCanvas() const noexcept` | Borrows the window’s drawing interface. The const overload returns `const Canvas&`. |
| `Input& GetInput() noexcept`<br>`const Input& GetInput() const noexcept` | Borrows the window’s input interface. The const overload returns `const Input&`. |
| `GraphicsDevice GetDevice() const` | Returns a shared handle to the graphics device that owns this window’s GPU resources. |
| `void* GetNativeHandle() const` | Returns a borrowed `NSWindow*` on macOS or `HWND` on Windows as `void*`. Its lifetime is bounded by this window. |
| `Color GetDefaultBackground() const` | Returns the clear color used by the next window frame without an explicit background. |

Operations marked idle require the window’s `Render` callback to have returned, even after `Cancel()`. Operations marked windowed require fullscreen to be off. Violating either condition raises `StateError`.

### Set initial window options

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

### Position, size and scale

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

### Choose a display and enter fullscreen

To open a window fullscreen on a particular display, first choose an index from `application.GetDisplays()`. Call `window.SetDisplay(index)` while windowed, then `window.SetFullscreen(true)`. Refresh the display list after a monitor is connected or disconnected.

| `Window` member | Behavior |
| --- | --- |
| `std::size_t GetDisplayIndex() const` | Returns the index of the display with the largest overlap with the content area. Ties select the first match. A window outside all displays selects the primary display. An empty list raises `WindowError`. |
| `void SetDisplay(std::size_t index)` | While idle and windowed, centers the window in the selected work area. Restores a minimized window and preserves maximization. An out-of-range index raises `ArgumentError`. |
| `void SetFullscreen(bool enabled)` | While idle, enters fullscreen on the current display or returns to windowed mode. Requesting entry when `Options::allow_fullscreen` is false raises `StateError`. |
| `bool IsFullscreen() const` | Reports whether the window is in system fullscreen mode. |

Windows uses the current display mode and restores the window placement on exit. On macOS the system animates the transition to a fullscreen Space. Continue pumping events and check `IsFullscreen()` before requesting another transition or moving or resizing the window.

### Visibility and focus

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

Call `Minimize`, `Maximize` or `Restore` after the drawing callback returns. To maximize, the window must also be resizable and in windowed mode.

| `Window` member | Behavior |
| --- | --- |
| `void Minimize()` | While idle, minimizes the window. |
| `bool IsMinimized() const` | Reports whether the window is minimized. |
| `void Maximize()` | Maximizes an idle, resizable window in windowed mode. Otherwise raises `StateError`. |
| `bool IsMaximized() const` | Reports whether the window is maximized. |
| `void Restore()` | While idle, restores the window from minimized or maximized state. An ordinary hidden window stays hidden. |

### Window level and mouse passthrough

For a floating overlay that passes clicks to the window underneath, enable both `SetFloating(true)` and `SetMousePassthrough(true)`.

| `Window` member | Behavior |
| --- | --- |
| `void SetFloating(bool enabled)` | Switches between normal and floating window levels. |
| `bool IsFloating() const` | Reports whether the window is at the floating level. |
| `void SetMousePassthrough(bool enabled)` | Chooses whether pointer input reaches the windows below. |
| `bool IsMousePassthrough() const` | Reports whether pointer input passes through the window. |

### Title and draggable area

For a custom title bar, pass the draggable part of the content area to `SetTitlebarRegion`. The system handles native dragging and title-bar double clicks inside that rectangle.

Update this rectangle when the layout changes.

| `Window` member | Behavior |
| --- | --- |
| `void SetTitle(std::string_view title)` | Copies the system title. Raises `ArgumentError` on embedded NUL. |
| `void SetTitlebarRegion(Rect region)` | Updates the custom title bar hit region in logical content coordinates for native dragging and title bar double-click actions. A zero extent disables it. Negative extents or nonfinite bounds raise `ArgumentError`. |
| `Rect GetTitlebarRegion() const` | Returns the current custom title bar hit region. |

### Transparency and background colors

An ordinary window shows its native background before the first frame. Setting `transparent = true` gives it a clear native background.

Windows follows the app color preference for the title bar and the default background. Dark mode uses `#202020`. Light mode, high contrast and unavailable settings use `COLOR_WINDOW`. Theme changes request a repaint. An explicit frame background takes precedence.

For a clear overlay, set `transparent = true` and leave the backdrop at its default, `None`. On Windows, Vulkan draws the canvas and shares a GPU texture with Direct3D 11 on the same adapter through `VK_KHR_external_memory_win32` and `VK_KHR_win32_keyed_mutex`. DirectComposition blends the premultiplied DXGI swapchain with the desktop. This path also works when the Vulkan window surface reports only `OPAQUE`.

If the native composition path is unavailable at startup, the library falls back to the Vulkan window surface. That surface must support `PRE_MULTIPLIED` or `INHERIT` for a transparent window. Missing transparent presentation support raises `SurfaceError` during window creation or frame acquisition.

### Configure the native backdrop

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

| `Window::Backdrop::Material` | Description |
| --- | --- |
| `None` | Disables the effect. |
| `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | Native materials for title bars, selections, menus, popovers and sidebars, respectively. |
| `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | Native header/footer, sheet, window background and HUD materials. |
| `FullScreenUI`, `ToolTip`, `ContentBackground` | Native fullscreen UI, tooltip and content area materials. |
| `UnderWindowBackground`, `UnderPageBackground` | Native materials beneath a window background and document page, respectively. |
| `Glass` | On macOS, uses `NSGlassEffectView` on version 26 and later when built with a supporting SDK. Otherwise uses `UnderWindowBackground`. |
| `Count` | Enum range sentinel. Passing it as a material raises `ArgumentError`. |

| `Window::Backdrop::State` | Description |
| --- | --- |
| `FollowsWindowActiveState` | Tracks the window’s activation state. |
| `Active` | Forces active appearance. |
| `Inactive` | Forces inactive appearance. |
| `Count` | Enum range sentinel. Passing it as a state raises `ArgumentError`. |

### Query backdrop support

`Window::BackdropSupport::effect` identifies the selected implementation. Each boolean reports whether it can apply the corresponding `Backdrop` field, even if the requested value is false. Accessibility or power settings can suppress the visible effect.

| `Window` member | Behavior |
| --- | --- |
| `BackdropSupport GetBackdropSupport() const` | Reports the selected native `effect` and a support flag for each of the seven other backdrop fields. |

| `Window::BackdropSupport::Effect` | Supported fields (all other flags are false) |
| --- | --- |
| `None` | Default. No material or supported fields. |
| `VisualEffect` | AppKit supports `within_window`, `state`, `emphasized` and `corner_radius`. |
| `LiquidGlass` | Supports `corner_radius`, `clear_glass` and `tint`. `interactive` requires macOS 27 or later and a supporting SDK. |
| `Mica`, `DesktopAcrylic` | Windows DWM controls both effects. All seven flags are false. |

On Windows 11 build 22621 and later, the DWM system backdrop uses Desktop Acrylic for `Glass`, `Menu`, `Popover` and `ToolTip`, and Mica for the other enabled materials. DWM controls activation, mask shape, tint and interaction. An unavailable DWM backdrop raises `WindowError` and preserves the previous request.

### Request window closure

Handle `CloseRequested` in the target window’s event loop. The close button targets one window. The macOS Quit command (⌘Q) requests closure of every open window. The application decides which windows to close and whether its loop should end.

| `Window` member | Behavior |
| --- | --- |
| `void RequestClose()` | Requests closure and wakes the event loop. If the queue already ends in `CloseRequested`, that event covers both requests. The caller decides whether to hide or destroy the window. |

## Input

Each window has an event queue and an input snapshot. Read the queue when the order of clicks, keystrokes or close requests matters. Read the snapshot to find out which controls are held during the current iteration.

[application.hpp](../../include/vk_window_lib/application.hpp) · [input.hpp](../../include/vk_window_lib/input.hpp)

### Read the event queue

`Input` is the noncopyable, nonmovable interface borrowed from `Window::GetInput()`. Native callbacks enqueue notifications during `Application::PumpEvents()`, `WaitEvents()` or window operations. `PumpEvents()` publishes a separate snapshot of keys, buttons, text, relative pointer motion and scroll for each window. Draining the queue does not consume the snapshot.

| `Input` member | Behavior |
| --- | --- |
| `std::optional<Event> NextEvent()` | Removes and returns the next event, or returns empty. |
| `bool NextEvent(Event& event)` | Removes the next event into the output argument. Returns false and leaves it unchanged if the queue is empty. |
| `std::size_t GetDroppedEventCount() const noexcept` | Cumulative number of events lost to capacity limits. A full queue evicts the oldest event unless it is `CloseRequested`, in which case it drops the incoming event. |

Consecutive events of the same type coalesce before the capacity check. `PointerMove`, `Moved`, `Resized`, `FramebufferResized` and `ContentScaleChanged` keep the latest payload. Repeated `Refresh` or `CloseRequested` keeps one notification. Coalescing leaves the drop count unchanged.

### Event types and fields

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
| `KeyPress`, `KeyRelease` | `key` identifies the physical key, `position` is the pointer location sampled when the key callback runs, and `shift`, `control`, `alt`, `super` hold the modifier flags. `repeat` marks a system auto-repeat press. |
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

Track a contact by the pair `(event.touch.surface, event.touch.id)` from `TouchBegan` through `TouchEnded` or `TouchCancelled`. Losing focus cancels the window’s active contacts. Hardware that produces only pointer or scroll events and gestures reserved by the OS may yield no touch events.

`Input::TouchPoint` holds a `std::uint64_t id` (default 0), `TouchSurface surface` (default `Screen`) and `Point position` (default origin). Read `event.touch.position` for a contact and `event.position` for a gesture anchor.

| `Input::TouchSurface` | Meaning of `event.touch.position` |
| --- | --- |
| `Screen` | Windows touchscreen position in logical points from the top left of the window’s content area. |
| `Trackpad` | Indirect touch position on the trackpad surface, normalized to [0, 1] on both axes from the top left. |

For `Magnify`, multiply the current zoom by `1 + event.gesture_delta`. To rotate a `Camera2D` with the gesture, subtract the `Rotate` event’s counterclockwise delta from `rotation_degrees`. Both gestures use `event.position` as the anchor in window logical points. Windows touchscreen gestures use the midpoint of two active screen contacts. Trackpad gestures use the pointer location.

When the Windows precision touchpad APIs are available, the window registers for native two-finger input. The recognizer can emit precise scrolling, magnification and rotation. Contact positions require device bounds. System-reserved gestures may be unavailable. Compatibility wheel messages, including fractional steps, stay in `wheel_steps` when native handling is unavailable.

### Read the input snapshot

After `PumpEvents()`, read the keyboard, pointer and committed text for this iteration from the same snapshot.

| `Input` member | Behavior |
| --- | --- |
| `const Input::Snapshot& GetSnapshot() const` | Borrows the window’s latest snapshot on the main thread. Before the first pump it contains defaults. The next pump overwrites the same object. Copy it to preserve a round, including its text. |

### Keys and mouse buttons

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

On the main thread, these calls query the native pointer immediately, including inside a live-resize callback. [Pointer state for the current event loop iteration](#pointer-and-scrolling)

| `Input` member | Behavior |
| --- | --- |
| `Point QueryMousePositionNow() const` | Reads the current pointer position in logical points relative to the content area’s top left. |
| `bool QueryHoveredNow() const` | Queries whether the pointer currently hovers over the content area. |

### Set the cursor shape and mode

Use `SetCursorShape` to show a text cursor over an editing area or a resize cursor over a divider. For unbounded relative movement, set the mode to `Locked` and read `input.GetSnapshot().GetMouseDelta()` each iteration.

| `Input` member | Behavior |
| --- | --- |
| `void SetCursorShape(CursorShape shape)` | Selects a standard system cursor. An unavailable shape raises `WindowError`. |
| `void SetCursorMode(CursorMode mode)` | `Normal` shows the system cursor. `Hidden` hides it over the window. `Locked` hides and captures it while the window has focus. |
| `CursorMode GetCursorMode() const` | Returns the selected mode. |

`Input::CursorShape` accepts `Arrow`, `Text`, `Crosshair`, `Hand`, `ResizeHorizontal`, `ResizeVertical`, `ResizeNWSE`, `ResizeNESW`, `ResizeAll` and `NotAllowed`. Invalid shape or mode values raise `ArgumentError`.

### Read committed text

Append `input.GetSnapshot().GetTextInput()` once per event pump, for example in the `Application::Run` callback before drawing. A window can skip a draw or render more than once during one input round.

| `Input::Snapshot` member | Behavior |
| --- | --- |
| `std::string_view GetTextInput() const noexcept` | Borrows committed UTF-8 text from the last published snapshot, including repeated input. `size()` counts bytes. Copy or append the text before the next `PumpEvents()` or window destruction. Individual `TextInput` events carry one `char32_t` code point. |

In the `NextEvent()` loop that handles keys and clicks, read `event->codepoint` when `event->type` is `Input::Event::Type::TextInput`. A committed character can reach the application through either interface. Choose one source for appending text so that a character is inserted once.

### Check input capabilities

Check which input features the platform and window support before enabling optional controls. These calls do not detect connected devices.

| `Input` member | Behavior |
| --- | --- |
| `bool IsRawMouseMotionSupported() const` | Reports whether locked mode can use unaccelerated motion. The library enables it automatically when available. |
| `bool IsMouseButtonSupported(MouseButton button) const` | Checks backend support, independent of connected hardware. Windows supports `Left`, `Right`, `Middle`, `Button4` and `Button5`. macOS accepts all eight. Invalid identifiers raise `ArgumentError`. |
| `bool IsTrackpadInputSupported() const` | Reports whether the native trackpad observer is installed for this window. Hardware presence is independent. |

### Gamepad input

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

Points, rectangles, colors and transforms are values you can prepare before opening a window. For example, a button can use the same rectangle for layout and pointer hit testing.

[types.hpp](../../include/vk_window_lib/types.hpp) · [color_palette.hpp](../../include/vk_window_lib/color_palette.hpp) · [scene2d.hpp](../../include/vk_window_lib/scene2d.hpp)

### Points, rectangles and pixels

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

Set `Camera2D::target` to the world point you want to see at `offset` on the canvas. Both points default to the origin. `rotation_degrees` defaults to zero and positive angles rotate clockwise. `zoom` defaults to one and must be finite and positive.

| `Camera2D` member | Behavior |
| --- | --- |
| `Transform2D GetTransform() const` | Returns the world-to-canvas transform. Pass it to `Frame::PushTransform` before drawing the scene and call `PopTransform` afterward. |
| `Point WorldToScreen(Point world) const` | Converts a world position into canvas logical points. |
| `Point ScreenToWorld(Point screen) const` | Converts a position such as `Input::Snapshot::GetMousePosition()` into world coordinates. Raises `ArgumentError` if the inverse transform cannot be represented. |

### Test intersections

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

Use the same endpoints and control points to place an object along the curve or draw its path. [Draw the curve on a frame](#draw-cubic-bézier-curves)

| Function | Behavior |
| --- | --- |
| `Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t)` | Evaluates the curve from `start` at zero to `end` at one. A parameter outside [0, 1] raises `ArgumentError`. |

## Frame submission and redraw

Borrow the window’s canvas and pass a drawing function to `Render`. A dirty region restricts a draw to part of the last valid window image.

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Submit a frame with `Render`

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

`Frame&` is a noncopyable, nonmovable borrow that expires when the synchronous callback returns. Each frame starts with identity transform, a clip equal to the redraw region and `Canvas::BlendMode::Alpha`.

| `Frame` member | Behavior |
| --- | --- |
| `PixelSize GetPixelSize() const` | Returns the physical pixel size of the active window or offscreen target. |
| `void Cancel()` | Discards the recording immediately. Repeating `Cancel()` is harmless. Other frame operations then raise `StateError`. Return normally to get `FrameResult::Cancelled`. |
| `void ClearTargetRegion(Rect rect)` | Writes transparent black to the intersection of the rectangle and the redraw region. The rectangle uses target coordinates and ignores the transform and user clip. |

`ClearTargetRegion` uses logical points. It bypasses the blend mode, transform and scissor. A zero extent clears nothing. Negative extents or nonfinite edges here or in `WindowFrameOptions::region` raise `ArgumentError`.

### Handle frame results

Keep simulation and input processing outside `draw` so a skipped or retried callback cannot change the simulation rate.

| `FrameResult` | Meaning and next step |
| --- | --- |
| `Submitted` | Clear the request. Submission has succeeded. GPU completion and display can follow later. |
| `Empty` | No callback ran. The requested window region has zero extent or covers no pixels after rounding and clipping. |
| `Retry` | Retry later. A hidden or minimized window or unavailable presentation target can skip the callback. On Windows, DirectComposition can also report occlusion after drawing. |
| `NeedsFullRedraw` | Clear `options.region` and redraw the full window. A partial request skips the callback if the base image is invalid after creation, size or scale changes, cancellation or failed presentation. A swapchain can also become out of date after the callback. |
| `Cancelled` | The frame was discarded. A cancelled window recording invalidates the base for partial redraw and readback. An offscreen target keeps its last submission. |

### Partial redraw

Set `WindowFrameOptions::region` to the damaged rectangle in window logical points. The canvas clears that region and clips drawing to it. Repaint every visible element in the region, including the background beneath an object that moved. For motion, cover both the old and new bounds.

Leave `region` empty for the initial full frame. Keep the request for `Retry`. On `NeedsFullRedraw`, reset `region` and draw the whole window. Presentation can still copy the entire canvas.

To reuse submitted pixels in another frame, render into a `RenderTexture`. [Offscreen targets](#rendertexture-offscreen-targets)

Example · [Partial redraw for a blinking caret](examples/partial-redraw.md)

### Read window pixels

Read window pixels after presenting a frame, while the canvas is idle. Bound the region by `Canvas::GetCanvasSize()`. `Window::GetFramebufferSize()` reports the native framebuffer extent, which can differ from the canvas.

| `Canvas` member | Behavior |
| --- | --- |
| `PixelSize GetCanvasSize() const` | Physical extent of the window canvas. Within a draw, `frame.GetPixelSize()` reports the active target extent. |
| `Image ReadPixels(PixelRegion region) const` | Reads a nonempty, fully contained region of the last valid window canvas on the owner thread while idle. The image owns its size and straight sRGB RGBA8. An invalid region raises `ArgumentError` and an unavailable frame raises `StateError`. |
| `Image ReadPixels() const` | Reads the entire valid window image with the same representation and preconditions. |

### Read draw and presentation counters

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

Use `Frame` inside the drawing callback to draw shapes and change the drawing state. See also [Fonts and text](#fonts-and-text) · [Textures and offscreen drawing](#textures-and-offscreen-drawing) · [`Shader` pipelines and GLSL](#shader-pipelines-and-glsl).

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [scene2d.hpp](../../include/vk_window_lib/scene2d.hpp)

### Shapes and outlines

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

To draw a cubic Bézier curve, supply its two endpoints and two control points in logical points. The same curve can supply positions along a path.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness = 1, int segments = 32)` | Draws a round-capped stroke with a single opacity contribution at joins and crossings. Zero thickness skips drawing. Negative thickness or `segments < 1` raises `ArgumentError`. The renderer estimates the subdivision needed for a chord error of 1/64 pixel, capped by both `segments` and 2048. A small cap can yield a larger error. |

All segments of one curve form a single drawing operation for validation and rollback.

To evaluate a position along the same curve, call `CubicBezierPoint`. [Curve evaluation](#evaluate-a-cubic-bézier-curve)

### Triangle meshes

Use a triangle mesh for shapes with vertex colors or custom texture coordinates. Each `Canvas::Vertex2D` contains a logical-point `position`, normalized texture coordinates `uv`, and a straight sRGB `color` that defaults to white. The canvas interpolates vertex colors in linear space.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices = {}, const std::optional<TextureView>& texture = std::nullopt)` | Draws triangles under the current transform and clip. Each triple of indices selects three vertices. An empty index span uses consecutive vertices. The draw copies the geometry and retains the optional texture, which uses linear filtering and edge clamping. Omitting the texture uses white. |

The element count must be divisible by three. Vertex and index counts must each fit in an `int`, and every index must refer to a vertex. Violations raise `ArgumentError`. A supplied texture must be sampleable on the canvas device.

### Blend modes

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

A transform maps subsequent drawing from local coordinates onto the canvas. The clip rectangle always uses the drawing target’s logical coordinates. For example, you can keep a list’s clip fixed while translating its rows as the list scrolls.

| `Frame` member | Behavior |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | Saves the current transform and right-multiplies it by the supplied transform. Translations are in logical points. |
| `Transform2D GetTransform() const` | Returns the current transform, initially identity in each frame. |
| `void PopTransform()` | Restores the last saved transform. An empty stack raises `StateError`. |
| `void ResetTransform()` | Restores identity at the current level. `PopTransform` can still restore each saved transform. |

### Scissor rectangles

For nested panels, call `PushScissor` before drawing each panel and `PopScissor` afterwards. Each child stays within its parent’s clip.

| `Frame` member | Behavior |
| --- | --- |
| `void SetScissor(Rect rect)` | Replaces the current clip within the frame’s redraw region. The rectangle uses target logical coordinates, independent of the transform. An empty clip excludes all drawing. |
| `void PushScissor(Rect rect)` | Saves the current clip and intersects it with the supplied target-coordinate rectangle. |
| `void PopScissor()` | Restores the last saved clip. An empty stack raises `StateError`. |
| `void ClearScissor()` | Restores the frame’s redraw region as the current clip and retains saved clips on the stack. |

Scissors use the same pixel rounding and clipping as the redraw region. A zero extent clips out all ordinary draws. Negative extents or nonfinite bounds raise `ArgumentError`. `ClearTargetRegion` ignores the scissor.

## Fonts and text

Text rendering has two steps. Prepare the glyphs on an idle canvas with `CacheText`, then draw the text in an active frame with `DrawText`. Each window keeps the glyph cache for its default font.

[drawing.hpp](../../include/vk_window_lib/drawing.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Configure the default font

Set `Window::Options::font` before constructing the window. Leave the path empty to use the system UI font.

| `Canvas::Font` field and default | Description |
| --- | --- |
| `std::string path` | Optional font file path. An empty path selects the system UI font. An explicit path that fails to load raises `FontLoadError` when the font is loaded. NUL is invalid. |
| `int atlas_size = 1024` | Edge length of one square, single-channel atlas page in pixels. Minimum 16. |
| `bool eager = false` | Set true to load the font when constructing the window. Otherwise the font loads when first needed. |

### Load and share a font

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

Use the same `TextFont` for caching, measuring and drawing a run of text. Set `face` to select a loaded font.

| `TextFont` field and default | Behavior |
| --- | --- |
| `float size = 16` | Logical points. Must be finite and positive and round to 1–16384 pixels at the current scale, or `FontConfigurationError` is thrown. |
| `std::optional<Canvas::FontFace> face{}` | Omit to use the window font. An explicit face must belong to the same device. |

The cache key uses `floor(font.size × display_scale + 0.5)`. Size validation applies even to empty text. Check the cache again after a scale change.

### Cache and remove glyphs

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

Pass the prepared text and `TextFont` to `frame.DrawText`. [Cache and remove glyphs](#cache-and-remove-glyphs) · [Text measurement](#measure-text-with-measuretext)

| `Frame` member | Behavior |
| --- | --- |
| `void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font, Canvas::Align align = Canvas::Align::Left, float line_spacing = 1)` | Checks all lines before recording, even when clipped or transparent. A missing cached glyph raises `GlyphCacheMissError`. Draws from `top_left` with explicit line breaks only. `alignment_width` determines horizontal placement in logical points. Use a scissor to clip overflow. |

`Canvas::Align` sets horizontal placement for each line independently. `Left` aligns to the left boundary, `Center` centers the line and `Right` aligns to the right boundary.

The first baseline is `top_left.y + ascent`. Subsequent baselines advance by `(ascent + descent + line_gap) × line_spacing` and round individually to physical pixels. A negative alignment width or nonfinite spacing raises `ArgumentError`. Invalid alignment or finite spacing ≤ 0 raises `FontConfigurationError`.

Example · [Cache and draw committed text](examples/text-input.md)

## CPU images

An `Image` owns editable pixels in CPU memory. Upload them to a `Texture` to draw the same image across frames. Each draw call sets its position, size and sampling on the canvas.

[image.hpp](../../include/vk_window_lib/image.hpp)

### Load and decode images

Use `Image` to edit pixels in CPU memory before uploading a texture. The `PixelSize size{}` field gives the width and height in physical pixels. The `std::vector<std::uint8_t> rgba8` buffer owns tightly packed rows starting at the top left. Each pixel holds straight sRGB red, green and blue followed by linear alpha. Copying an image copies its pixels. These operations can run without a window or graphics device.

| `Image` member | Behavior |
| --- | --- |
| `static Image Load(std::string_view path)` | Opens the file and decodes its first image with the platform decoder, applying orientation metadata. An empty path or embedded NUL raises `ArgumentError`. |
| `static LoadTask LoadAsync(std::string path)` | Takes ownership of the path and runs `Image::Load` on a worker. Path validation and decoding errors surface when taking the result. |
| `static Image Decode(std::span<const std::uint8_t> encoded)` | Decodes the first image from encoded bytes in memory with the same orientation rules. Empty input raises `ArgumentError`. The result owns its pixels independently of the byte span. |

### Decode images in the background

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

`Crop` and `ResizeNearest` each return a new image. Use `EncodePng` for an in-memory result or `SavePng` to write a file.

| `Image` member | Behavior |
| --- | --- |
| `Image Crop(PixelRegion region) const` | Copies a nonempty rectangle from the source image into a new image of the region’s size. An empty or out-of-bounds region raises `ArgumentError`. |
| `Image ResizeNearest(PixelSize destination) const` | Returns a new image of the requested size, sampling the nearest source pixel at each destination pixel center. |
| `std::vector<std::uint8_t> EncodePng() const` | Encodes the pixels as PNG and returns the bytes. |
| `void SavePng(std::string_view path) const` | Writes a temporary PNG in the destination directory, then replaces the destination after the temporary file closes successfully. An empty path or embedded NUL raises `ArgumentError`. |

Cropping, resizing and encoding require positive dimensions with `width × height × 4 ≤ INT_MAX` and exactly `width × height × 4` bytes of pixel storage. Invalid dimensions or a mismatched buffer raise `ImageFormatError`. File and codec failures raise `ImageError` or a subclass. Upload the result with `device.CreateTexture(image)`.

## Graphics devices

A `GraphicsDevice` owns GPU resources. Windows on the same device can share textures, shaders and font faces.

[graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [window.hpp](../../include/vk_window_lib/window.hpp)

### Obtain and share a device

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

Check ownership with `device.IsSameDevice(resource.GetDevice())` for textures, views, compiled shaders and font faces. To check a texture’s sampling readiness on the device thread use `CanSample`. Drawing checks again when recording the sample.

A recorded sample prevents writes through every alias until all reading frames submit or cancel, including on other windows. This applies to meshes, textures, nine-patches and shader draws. A conflicting `Texture::Update` or offscreen write raises `StateError`. Use separate textures for two versions in one frame.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `bool CanSample(const TextureView& texture) const` | True for committed pixels on this usable device with no active writer. Returns false for empty handles or a foreign device. |

### Read upload counters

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

Upload pixels to a `Texture` or draw into a `RenderTexture`. Both can supply a `TextureView` for sampling.

[texture.hpp](../../include/vk_window_lib/texture.hpp) · [graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [drawing.hpp](../../include/vk_window_lib/drawing.hpp)

### Create and upload textures

Use `CreateTexture` for pixels already in memory and `LoadTexture` for an image file. Include `<vk_window_lib/texture.hpp>` when creating or receiving a `Texture`. Uploads run on the device’s owning thread. Texture dimensions and update regions use physical pixels.

Color textures use premultiplied linear RGBA16 on the GPU. Filtering and mipmap generation weight colors by opacity, so transparent pixels do not add a colored fringe. The base level takes 8 bytes per pixel on the GPU and the original RGBA8 copy takes 4 bytes per pixel on the CPU, excluding staging and mip levels.

Creating or loading a GPU resource requires the owning thread (`ThreadError`), a nonempty handle (`StateError`) and a usable device (`DeviceUnavailableError`). Invalid texture dimensions or upload byte counts raise `TextureUsageError`.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | Uploads tightly packed straight sRGB RGBA8 from the top left. Dimensions must be positive and the byte count must equal `width × height × 4`. Set the last argument to generate mipmaps. Requires a usable device and its owning thread. |
| `Texture CreateTexture(const Image& image, bool generate_mipmaps = false) const` | Uploads the size and RGBA8 data of an image under the same validation and threading rules. |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | Decodes an image file synchronously and uploads it. The decoder takes the first image, applies its orientation metadata and converts to straight sRGB RGBA8. Requires a usable device and its owning thread. |
| `RenderTexture CreateRenderTexture(PixelSize size) const` | Allocates a single-level target on the owner thread. Width and height must be positive and within device limits. |

### Update texture pixels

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

Both `ReadPixels` overloads return a copy of the uploaded bytes. [Readback rules](#read-pixels-from-textures-and-views)

### `RenderTexture` offscreen targets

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

A `TextureView` keeps an uploaded texture or offscreen target alive. Pass it to texture, mesh or shader draws. Changes to the shared resource are visible through existing views.

| `TextureView` member | Behavior |
| --- | --- |
| `TextureView() noexcept` | Creates an empty view. Assign a `Texture` or `RenderTexture` to acquire a reference. |
| `bool IsValid() const noexcept` | Checks for a resource. A target awaiting its first submission still has a valid view. |
| `PixelSize GetSize() const` | Returns base-level pixel dimensions or `{0, 0}` for an empty view. |
| `GraphicsDevice GetDevice() const noexcept` | Returns a shared handle to the creating device or an empty device for an empty view. |

### Texture sampling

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

`NinePatchOptions` defaults to the full texture (`source_pixels = std::nullopt`), zero borders (`PatchInsets insets{}`) and `tint = color_white`. The corners keep their size when space permits. The edges stretch along one axis and the center stretches along both.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)` | Draws in the active frame. The source rectangle and its `left`, `top`, `right` and `bottom` insets are in texture pixels. The insets must be nonnegative and fit within the source, which must fit within the texture. Each border uses the same numeric width in destination logical points. If the destination is too small, opposite borders shrink proportionally along that axis. |

For both texture draws, a zero source or destination extent skips drawing after validation. Negative extents, out-of-bounds sources or invalid insets raise `ArgumentError`. The texture must still be sampleable.

### Read pixels from textures and views

Read back on the device thread. Reading a canvas or render texture waits for the copy fence. Uploaded textures return the original bytes from a CPU copy, including RGB under zero alpha. Every result owns its pixels.

| `Texture` / `RenderTexture` / `TextureView` member | Behavior |
| --- | --- |
| `Image ReadPixels() const` | Reads the whole base mip in physical pixels. Uploaded RGBA8 is returned as stored. Rendered pixels are converted from premultiplied linear color to straight sRGB RGBA8. |
| `Image ReadPixels(PixelRegion region) const` | Reads a nonempty rectangle from the base mip. The origin is the top left of the texture. The returned image has the dimensions of the region. |

An invalid pixel region raises `ArgumentError`. An empty handle, active writer or missing first submission raises `StateError`. An unusable device raises `DeviceUnavailableError`.

Example · [Save a render texture as PNG](examples/readback.md)

## `Shader` pipelines and GLSL

Load a file once with `LoadShader`, or pass the same source text to `CreateShader`. Copies of a `Shader` share the compiled pipeline on that device.

[shader.hpp](../../include/vk_window_lib/shader.hpp) · [graphics_device.hpp](../../include/vk_window_lib/graphics_device.hpp) · [drawing.hpp](../../include/vk_window_lib/drawing.hpp)

### Compile and load shaders

Use `CreateShader` for GLSL source strings and `LoadShader` for a fragment shader file. Supply custom vertex code through `CreateShader`.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | Compiles GLSL with a `shade`, `main` or `mainImage` entry point on the device’s owning thread. An empty vertex source selects the standard vertex transformation. |
| `Shader CreateShader(std::string_view fragment, Shader::Format format, std::string_view vertex = {}) const` | Selects the fragment format explicitly. A mismatched entry point raises `ShaderError`. |
| `Shader LoadShader(std::string_view path, Shader::Format format = Shader::Format::Auto) const` | Reads a UTF-8 fragment file (optional BOM) and calls `CreateShader`. Empty paths and embedded NULs in paths raise `ArgumentError`. File or compilation failures raise `ShaderError` with the path. |

Empty fragment source, embedded NUL in GLSL or compilation errors raise `ShaderError`. An unknown format value raises `ArgumentError`.

### Select a shader format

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

An `AudioDevice` mixes sounds on the default output device. Playback continues independently of the window event loop.

[audio.hpp](../../include/vk_window_lib/audio.hpp)

### Load and mix sounds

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

Link the CMake target `vk_window_lib::vk_window_lib` from a C++20 project. [Build and installation](../../README.md#install-and-link)

[version.hpp](../../include/vk_window_lib/version.hpp)

### Platform dependencies

The default macOS build links MoltenVK directly. Configuring with `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` selects the Vulkan loader and requires an installed MoltenVK ICD at runtime. Windows uses the Vulkan loader and the installed GPU driver. [Build dependencies](../../README.md#run-game-of-life)

On Windows, if you need `windows.h` or `windowsx.h`, include them before the library headers. The library undefines `DrawText`, `IsMinimized` and `IsMaximized` so these macros cannot rewrite member calls. If Win32 headers define them later, undefine them again. Native code can call `DrawTextW`, `DrawTextA`, `IsIconic` and `IsZoomed`.

### Check the library version

Use `kVersionString` in an About dialog or a log. For a compile-time check, compare `kVersion` or use the individual version macros in a preprocessor condition.

| Symbol | Meaning |
| --- | --- |
| `kVersionString` | Compile-time `std::string_view` in `major.minor.patch` form. |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | Compile-time integer version components for preprocessor checks. |
| `kVersion` | Compile-time `std::uint32_t` encoded as `major * 10000 + minor * 100 + patch`. |

## Errors and recovery

Catch `vk_window_lib::Error` to handle library exceptions. Use the derived type to decide whether a resource can be reused.

[errors.hpp](../../include/vk_window_lib/errors.hpp)

### Recognize library exceptions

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

After `DeviceLostError`, stop submitting work on that device. Destroy its windows, create a window with an empty `Window::Options::device` and recreate textures, render targets, shaders and font faces. Prepare glyphs again. For `CompositionDeviceLostError`, check `GetDevice().GetStatus()`. If it is `Ready`, recreate the affected window and reuse resources on the shared device.
