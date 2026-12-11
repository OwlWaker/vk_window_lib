# vk_window_lib API

English · [中文](#中文)

## English

A `Window` owns its `Canvas` and `Input`. Pass a drawing function to `Canvas::Render` and record commands on the `Frame&` it receives. `Application` dispatches events for all open windows. Link your C++20 application to the CMake target `vk_window_lib::vk_window_lib`.

C++ types and functions belong to the `vk_window_lib` namespace. Tables show member signatures in the scope of their class. [Build and installation](../README.md#install-and-link)

### Component tree

- [**Runtime and windows**](#runtime-and-windows)
    - [`Application` runtime services](#application-runtime-services)
        - [Ownership and threads](#ownership-and-threads)
        - [Run the event loop](#run-the-event-loop) · `Run`, `PumpEvents`
        - [Clock and displays](#clock-and-displays) · `Now`, `GetDisplays`
        - [Read and write clipboard text](#read-and-write-clipboard-text) · `GetClipboardText`, `SetClipboardText`
    - [`Window` native windows](#window-native-windows)
        - [Create and configure a window](#create-and-configure-a-window) · `Window::Options`
        - [Position, size and scale](#position-size-and-scale) · `Resize`, `SetLiveResizeCallback`
        - [Choose a display and enter fullscreen](#choose-a-display-and-enter-fullscreen) · `SetDisplay`, `SetFullscreen`
        - [Visibility and focus](#visibility-and-focus) · `Show`, `Focus`
        - [Title bar and native backdrop](#title-bar-and-native-backdrop) · `SetTitlebarRegion`, `SetBackdrop`
        - [Request window closure](#request-window-closure) · `RequestClose`
- [**Input**](#input)
    - [`Input` events and cursor control](#input-events-and-cursor-control) · from `Window::GetInput()`
        - [Read the event queue](#read-the-event-queue) · `NextEvent`
        - [Track touch contacts and gestures](#track-touch-contacts-and-gestures)
        - [Query the live pointer](#query-the-live-pointer) · `QueryMousePositionNow`, `QueryHoveredNow`
        - [Set the cursor shape and mode](#set-the-cursor-shape-and-mode) · `SetCursorShape`, `SetCursorMode`
    - [`Input::Snapshot` per-window state](#inputsnapshot-per-window-state) · from `Input::GetSnapshot()`
        - [Keys and mouse buttons](#keys-and-mouse-buttons) · `GetState`
        - [Pointer and scrolling](#pointer-and-scrolling) · `GetMousePosition`, `GetScrollDelta`
        - [Read committed text](#read-committed-text) · `GetTextInput`
    - [`Application::GamepadSnapshot` gamepad input](#applicationgamepadsnapshot-gamepad-input) · from `Application::GetGamepadSnapshots()` · `GetState`, `GetAxis`
- [**Geometry and colors**](#geometry-and-colors)
    - [`Point`, `Rect` and pixel coordinates](#point-rect-and-pixel-coordinates) · `PixelRegion`
    - [`Color` and the palette](#color-and-the-palette) · `MakeColor`
    - [`Transform2D` affine transforms](#transform2d-affine-transforms)
    - [`Camera2D` world and screen coordinates](#camera2d-world-and-screen-coordinates) · `WorldToScreen`, `ScreenToWorld`
    - [`Rect`, `Circle2D` and `Segment2D` intersection checks](#rect-circle2d-and-segment2d-intersection-checks) · `Contains`, `Intersects`
    - [`CubicBezierPoint` curve evaluation](#cubicbezierpoint-curve-evaluation)
- [**2D drawing**](#2d-drawing)
    - [`Canvas` frame submission and text preparation](#canvas-frame-submission-and-text-preparation) · from `Window::GetCanvas()`
        - [Submit a frame with `Render`](#submit-a-frame-with-render)
        - [Choose a font and prepare glyphs](#choose-a-font-and-prepare-glyphs) · `CacheText`
        - [Measure text with `MeasureText`](#measure-text-with-measuretext)
        - [Window readback and draw counters](#window-readback-and-draw-counters) · `ReadPixels`, `GetStats`
    - [`Frame` drawing commands](#frame-drawing-commands) · passed to the `Canvas::Render` callback
        - [Inspect the target size or cancel a frame](#inspect-the-target-size-or-cancel-a-frame) · `GetPixelSize`, `Cancel`
        - [Shapes, outlines and Bézier curves](#shapes-outlines-and-bézier-curves) · `DrawRect`, `DrawCubicBezier`
        - [Draw meshes and set blending](#draw-meshes-and-set-blending) · `DrawMesh2D`, `SetBlendMode`
        - [Transform coordinates and clip drawing](#transform-coordinates-and-clip-drawing) · `PushTransform`, `PushScissor`
        - [Draw cached text](#draw-cached-text) · `DrawText`
        - [Texture sampling and nine-patch drawing](#texture-sampling-and-nine-patch-drawing) · `DrawTexture`, `DrawNinePatch`
        - [Draw with a shader](#draw-with-a-shader) · `DrawShader`
        - [Pointer drawing example](#pointer-drawing-example)
- [**Images and GPU resources**](#images-and-gpu-resources)
    - [`Image` CPU pixels](#image-cpu-pixels)
        - [Edit and save an image](#edit-and-save-an-image)
        - [Background decoding with `Image::LoadTask`](#background-decoding-with-imageloadtask)
    - [`GraphicsDevice` shared GPU device](#graphicsdevice-shared-gpu-device) · from `Window::GetDevice()`
        - [Obtain and share a device](#obtain-and-share-a-device)
        - [Create textures and shaders](#create-textures-and-shaders) · `CreateTexture`, `CreateShader`, `LoadShader`
        - [Resource ownership and upload counters](#resource-ownership-and-upload-counters) · `CanSample`, `GetUploadStats`
    - [`Texture` pixel updates](#texture-pixel-updates) · `Update`
    - [`RenderTexture` offscreen targets](#rendertexture-offscreen-targets) · from `GraphicsDevice::CreateRenderTexture`
    - [`TextureView` and texture readback](#textureview-and-texture-readback) · `ReadPixels`
    - [`Shader` pipelines and GLSL](#shader-pipelines-and-glsl) · from `GraphicsDevice::CreateShader`
- [**Audio playback**](#audio-playback)
    - [`AudioDevice` sound loading and mixing](#audiodevice-sound-loading-and-mixing) · `LoadSound`, `OpenMusic`
    - [`Sound` playback controls](#sound-playback-controls) · `Play`, `Seek`
- [**Version and error conventions**](#version-and-error-conventions)
    - [`kVersion` and version constants](#kversion-and-version-constants)
    - [`Error` exception hierarchy](#error-exception-hierarchy)
        - [Recognize library exceptions](#recognize-library-exceptions)
        - [Identify failures and recover from device loss](#identify-failures-and-recover-from-device-loss)
        - [Read diagnostics and native codes](#read-diagnostics-and-native-codes) · `GetCode`, `GetResult`

### Runtime and windows

[application.hpp](../include/vk_window_lib/application.hpp) · [window.hpp](../include/vk_window_lib/window.hpp)

#### `Application` runtime services

`Application` also publishes gamepad input for the whole application. [`GetGamepadSnapshots()`](#applicationgamepadsnapshot-gamepad-input)

##### Ownership and threads

`Application` and `Window` each hold a reference to the native runtime. Constructing the first owner initializes it, and destroying the last owner releases it. A window can start the runtime on its own.

Create, use and destroy these objects on the main thread. Both classes disable copying and moving. If a native callback requests closure, destroy the window after event dispatch returns.

| Relationship | Description |
| --- | --- |
| `Application` / `Window` | Each holds the shared native runtime. `Window` can acquire it independently. `Application::PumpEvents()` pumps events and publishes snapshots for all registered windows. The runtime shuts down after the last such owner releases it. |
| `Window` → `Canvas`, `Input` | The window owns both objects. References returned by `GetCanvas()` and `GetInput()` expire with that window. Each window has its own event queue, drawing target and default font cache. |
| `Canvas::Render` → `Frame&` | The callback borrows its frame for one recording. The owning window and canvas outlive the callback. |
| `Window` → `GraphicsDevice` → GPU resources | Uploaded textures, render textures, sampling views, shaders and font faces retain their device and expose it through `GetDevice()`. Pass the device in another window’s options to use its resources across both windows. |
| `Image::LoadTask` → `Image` | Background decode needs only an owned path. Taking the CPU result and uploading it are separate operations. |

| `Application` member | Behavior |
| --- | --- |
| `Application()` | Acquires the runtime on the main thread, initializing it if needed. |
| `~Application()` | Releases its runtime reference. Destruction on another thread or during native dispatch terminates the process. |

The default macOS build links MoltenVK directly. Configuring with `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` selects the Vulkan loader and requires an installed MoltenVK ICD at runtime. Windows uses the Vulkan loader and the installed GPU driver. [Build dependencies](../README.md#run-game-of-life)

##### Run the event loop

`Application::Run` publishes input for all windows, then calls your frame callback. Return `false` to end the loop. In a loop you write yourself, call `PumpEvents()` once per iteration. With no windows, the caller supplies the stop condition.

| `Application` member | Behavior |
| --- | --- |
| `void Run(const std::function<bool()>& frame)` | Runs a frame callback on the main thread after each `PumpEvents()` call. The callback decides when to stop by returning false. An empty callback raises `ArgumentError`. Use one callback for all windows. Drawing, skipping a redraw or presenting another window leaves the current input snapshot available until the next `PumpEvents()` call. |
| `void PumpEvents()` | Pumps native events, publishes snapshots for all windows and synchronizes drawing sizes. Callback exceptions are rethrown after publication. Dispatching from native event dispatch or a `Render` callback raises `StateError`. |
| `void WaitEvents() const` | Blocks until native events arrive. Call outside dispatch. A subsequent `PumpEvents()` publishes the snapshot. |
| `void WaitEvents(double seconds) const` | Timed wait with the same publication behavior. The timeout must be finite and positive, in seconds. |
| `static void Wake() noexcept` | Static, nonthrowing wake-up for a running event loop. May be called from a worker thread. |

Pump or wait between drawing callbacks. Calling either operation inside `Render` raises `StateError`, including after `frame.Cancel()`. Waiting can enqueue native events. Pump again to publish the next input snapshot.

##### Clock and displays

Once the runtime is initialized, subtract two `Now()` readings to measure elapsed seconds. Use `application.GetPrimaryDisplay()` for the primary screen’s current work area, scale and mode.

| `Application` member | Behavior |
| --- | --- |
| `static double Now()` | Static query of the initialized runtime clock in seconds, suitable for interval measurements. |
| `std::optional<Application::Display> GetPrimaryDisplay() const` | Returns the first entry from the same source as `GetDisplays()`, or `nullopt` if none exists. Unknown `refresh_rate` is `nullopt`. Native failures raise `WindowError`. |
| `std::vector<Application::Display> Application::GetDisplays() const` | Returns an owned list of connected displays, primary first. Each `Display` contains a UTF-8 `name`, full `bounds` and usable `work_area` in desktop logical points, two-axis content `scale` and `refresh_rate` in hertz (an empty optional when unknown). |

##### Read and write clipboard text

For a paste command, read the clipboard through `Application` on the main thread. An empty string means text is available and contains zero characters. An empty optional means the clipboard has no text.

| `Application` member | Behavior |
| --- | --- |
| `std::optional<std::string> GetClipboardText() const` | Returns an owned copy of the clipboard’s UTF-8 text when available. |
| `void SetClipboardText(std::string_view text) const` | Writes UTF-8 text to the system clipboard. Invalid UTF-8 or an embedded NUL raises `ArgumentError`. |

Native clipboard failures raise `WindowError`.

#### `Window` native windows

Each window owns its canvas and input and can share its graphics device with other windows. [`GetCanvas()`](#canvas-frame-submission-and-text-preparation) · [`GetInput()`](#input-events-and-cursor-control) · [`GetDevice()`](#obtain-and-share-a-device)

##### Create and configure a window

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

**`Window::Options` at construction**

An ordinary window shows its native background before the first frame. Setting `transparent = true` gives it a clear native background.

Windows follows the app color preference for the title bar and the default background. Dark mode uses `#202020`. Light mode, high contrast and unavailable settings use `COLOR_WINDOW`. Theme changes request a repaint. An explicit frame background takes precedence.

For a clear overlay, set `transparent = true` and leave the backdrop at its default, `None`. On Windows, Vulkan draws the canvas and shares a GPU texture with Direct3D 11 on the same adapter through `VK_KHR_external_memory_win32` and `VK_KHR_win32_keyed_mutex`. DirectComposition blends the premultiplied DXGI swapchain with the desktop. This path also works when the Vulkan window surface reports only `OPAQUE`.

If the native composition path is unavailable at startup, the library falls back to the Vulkan window surface. That surface must support `PRE_MULTIPLIED` or `INHERIT` for a transparent window. Missing transparent presentation support raises `SurfaceError` during window creation or frame acquisition.

| Field and default | Description |
| --- | --- |
| `int width = 800`, `int height = 450` | Initial content size in logical points. Both must be positive and within `size_limits`. |
| `std::string title = "VK Window Lib Demo"` | Initial system title. Embedded NUL is invalid. |
| `std::optional<Point> position = std::nullopt` | Optional screen logical top-left of the content area. When set, components must be finite and representable as integers and are truncated toward zero. When empty, the system chooses the position. |
| `SizeLimits size_limits{}` | Size constraints for interactive and programmatic resizing. |
| `bool resizable = true` | Enables resizing from the window edges. |
| `bool allow_fullscreen = true` | Allows programmatic fullscreen and the fullscreen action on supported system window buttons. |
| `bool mouse_passthrough = false` | When enabled, directs pointer input to windows below. |
| `bool visible = true` | Shows the window once resources and styling are ready. |
| `bool focus_on_show = true` | Activates the window when initially shown. |
| `bool floating = false` | When enabled, places the window above ordinary windows. |
| `bool maximized = false` | Starts maximized when enabled. Requires `resizable`. |
| `bool decorated = true` | Enables the system title bar and borders. |
| `bool title_visible = true` | Shows the title text on a decorated window. |
| `bool titlebar_transparent = false` | Makes the system title bar background transparent on a decorated window. |
| `bool window_controls_visible = true` | Shows the native window buttons on decorated windows. |
| `bool full_size_content = false` | Extends content into the title bar. Requires `decorated = true`. |
| `Rect titlebar_region{}` | Initial custom title bar hit region in content coordinates. Coordinates and edges must be finite. A zero width or height disables it. A negative extent raises `ArgumentError`. |
| `bool shadow = true` | Enables the native outer window shadow. |
| `bool transparent = false` | Lets transparent framebuffer pixels reveal what is behind the content. |
| `Backdrop backdrop{}` | Initial native backdrop configuration. The default material is `None`. Any other material requires `transparent = true` or construction raises `ArgumentError`. |
| `bool vsync = true` | DirectComposition uses a DXGI sync interval of 1 when enabled and 0 when disabled. Vulkan window surfaces use FIFO when enabled and prefer immediate presentation when disabled, with FIFO as fallback. |
| `Canvas::Font font{}` | Per-window font settings. An empty path selects the system UI font. The font fields and defaults follow the options table. |
| `GraphicsDevice device{}` | Explicit shared device. An empty handle lets the runtime reuse a usable device or create one. |
| `std::size_t event_queue_capacity = 4096` | Maximum number of pending events for this window. Must be positive. The default holds 4096 events. |

See the font fields and glyph preparation rules when setting `Window::Options::font`. [Font configuration and glyph caching](#choose-a-font-and-prepare-glyphs)

##### Position, size and scale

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
| `void SetResizable(bool enabled)` | While idle and windowed, changes whether edges can be dragged to resize. Disabling restores a maximized window first. |
| `bool IsResizable() const` | Reports whether edge dragging can resize the window. |
| `void SetSizeLimits(const SizeLimits& limits)` | While idle, validates and applies `SizeLimits`. In windowed mode it also clamps the current size. |
| `SizeLimits GetSizeLimits() const` | Returns the currently configured logical bounds. |
| `void SetLiveResizeCallback(std::function<void()> callback)` | Sets a synchronous native interactive-resize callback. Pass an empty function to clear it. Call `canvas.Render(draw)` to paint at the new size. Exceptions escaping the resize callback are reported by `Application::PumpEvents()`. Replacing a running callback affects subsequent events. |

On Windows, client coordinates use the current window DPI divided by 96. For example, 800 logical points correspond to 1200 framebuffer pixels at 150%. Screen coordinates use the primary monitor scale across the virtual desktop so that `Move`, `GetPosition` and move notifications use one continuous coordinate system. A maximized Win32 window remains windowed. Call `SetFullscreen(true)` to enter fullscreen.

**`Window::SizeLimits`**

| Field | Description |
| --- | --- |
| `std::optional<Extent> minimum` | Optional minimum content size, specified as a width and height in whole logical points. |
| `std::optional<Extent> maximum` | Optional maximum content size in the same units. |

Each optional `Window::SizeLimits::Extent` specifies both width and height as positive integers in logical points. With both bounds set, each maximum must be at least its corresponding minimum. Invalid bounds raise `ArgumentError`.

For example, `window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});` sets both bounds. Passing `{}` clears them.

##### Choose a display and enter fullscreen

To open a window fullscreen on a particular display, first choose an index from `application.GetDisplays()`. Call `window.SetDisplay(index)` while windowed, then `window.SetFullscreen(true)`. Refresh the display list after a monitor is connected or disconnected.

| `Window` member | Behavior |
| --- | --- |
| `std::size_t Window::GetDisplayIndex() const` | Returns the index of the display with the largest overlap with the content area. Ties select the first match. A window outside all displays selects the primary display. An empty list raises `WindowError`. |
| `void Window::SetDisplay(std::size_t index)` | While idle and windowed, centers the window in the selected work area. Restores a minimized window and preserves maximization. An out-of-range index raises `ArgumentError`. |
| `void Window::SetFullscreen(bool enabled)` | While idle, enters fullscreen on the current display or returns to windowed mode. Requesting entry when `Options::allow_fullscreen` is false raises `StateError`. |
| `bool Window::IsFullscreen() const` | Reports whether the window is in system fullscreen mode. |

Windows uses the current display mode and restores the window placement on exit. On macOS the system animates the transition to a fullscreen Space. Continue pumping events and check `IsFullscreen()` before requesting another transition or moving or resizing the window.

##### Visibility and focus

Call `ShowWithoutActivating()` to show a tool window without taking keyboard focus. A later `Focus()` can activate it while it is visible.

| `Window` member | Behavior |
| --- | --- |
| `void Show()` | Shows the idle window and requests focus, restoring it first if minimized. |
| `void ShowWithoutActivating()` | Shows the idle window without requesting focus. |
| `void Hide()` | While idle, hides the window. |
| `bool IsVisible() const` | Reports whether the window is shown. |
| `void Focus()` | Requests focus for a visible window. A hidden window raises `StateError`. |
| `bool IsFocused() const` | Reports whether the window has keyboard focus. |
| `void RequestAttention()` | Requests a one-time system attention prompt. |
| `void Minimize()` | While idle, minimizes the window. |
| `bool IsMinimized() const` | Reports whether the window is minimized. |
| `void Maximize()` | While idle, maximizes a resizable window in windowed mode. |
| `bool IsMaximized() const` | Reports whether the window is maximized. |
| `void Restore()` | While idle, restores the window from minimized or maximized state. An ordinary hidden window stays hidden. |
| `void SetFloating(bool enabled)` | Switches between normal and floating window levels. |
| `bool IsFloating() const` | Reports whether the window is at the floating level. |
| `void SetMousePassthrough(bool enabled)` | Chooses whether pointer input reaches the windows below. |
| `bool IsMousePassthrough() const` | Reports whether pointer input passes through the window. |

##### Title bar and native backdrop

For a custom title bar, pass the draggable part of the content area to `SetTitlebarRegion`. The system handles native dragging and title-bar double clicks inside that rectangle.

| `Window` member | Behavior |
| --- | --- |
| `void SetTitle(std::string_view title)` | Copies the system title. Raises `ArgumentError` on embedded NUL. |
| `void SetTitlebarRegion(Rect region)` | Updates the custom title bar hit region in logical content coordinates for native dragging and title bar double-click actions. A zero extent disables it. Negative extents or nonfinite bounds raise `ArgumentError`. |
| `Rect GetTitlebarRegion() const` | Returns the current custom title bar hit region. |

At window construction, set `transparent = true` to allow a native material behind the content. `Window::Options::backdrop` sets the initial material. The methods below change it on an existing window.

| `Window` member | Behavior |
| --- | --- |
| `void SetBackdrop(const Backdrop& options)` | While idle, changes the native backdrop. Non-`None` requires a transparent framebuffer enabled when the window was created. Failed native creation keeps the previous effect. |
| `Backdrop GetBackdrop() const` | Returns the current requested backdrop configuration. |
| `BackdropSupport GetBackdropSupport() const` | Reports the selected native `effect` and a support flag for each of the seven other backdrop fields. |

**`Window::Backdrop`**

| Field and default | Description |
| --- | --- |
| `Material material = Material::None` | Selects the native effect. |
| `bool within_window = false` | For AppKit visual-effect materials, enables compositing within the window when true and behind the window when false. |
| `State state = State::FollowsWindowActiveState` | Selects the activation appearance of AppKit visual-effect materials. |
| `bool emphasized = false` | Enables the emphasized appearance for AppKit visual-effect materials. |
| `float corner_radius = 0.0f` | Finite nonnegative masking radius in logical points. Zero leaves the bounds square. The native effect applies up to 1024 points. `GetBackdrop()` returns the requested radius. |
| `bool clear_glass = false` | Selects the clearer style for Liquid Glass when available. |
| `std::optional<Color> tint = std::nullopt` | Optional Liquid Glass tint as a `Color` with finite components. |
| `bool interactive = false` | Enables Liquid Glass interactive feedback on macOS 27 and later when built with a supporting SDK. |

**`Window::Backdrop::Material`**

On Windows 11 build 22621 and later, the DWM system backdrop uses Desktop Acrylic for `Glass`, `Menu`, `Popover` and `ToolTip`, and Mica for the other enabled materials. DWM controls activation, mask shape, tint and interaction. An unavailable DWM backdrop raises `WindowError` and preserves the previous request.

`BackdropSupport::Effect` is `None`, `VisualEffect`, `LiquidGlass`, `Mica` or `DesktopAcrylic`. On Windows, `within_window`, `state`, `emphasized`, `corner_radius`, `clear_glass`, `tint` and `interactive` all report false. The OS can still suppress effects for accessibility or power settings. On macOS the flags reflect the selected AppKit implementation and SDK availability.

| Material | Description |
| --- | --- |
| `None` | Disables the effect. |
| `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | Native materials for title bars, selections, menus, popovers and sidebars, respectively. |
| `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | Native header/footer, sheet, window background and HUD materials. |
| `FullScreenUI`, `ToolTip`, `ContentBackground` | Native fullscreen UI, tooltip and content area materials. |
| `UnderWindowBackground`, `UnderPageBackground` | Native materials beneath a window background and document page, respectively. |
| `Glass` | On macOS, uses `NSGlassEffectView` on version 26 and later when built with a supporting SDK. Otherwise uses `UnderWindowBackground`. |
| `Count` | Enum range sentinel. Passing it as a material raises `ArgumentError`. |

**`Window::Backdrop::State`**

| State | Description |
| --- | --- |
| `FollowsWindowActiveState` | Tracks the window’s activation state. |
| `Active` | Forces active appearance. |
| `Inactive` | Forces inactive appearance. |
| `Count` | Enum range sentinel. Passing it as a state raises `ArgumentError`. |

##### Request window closure

Handle `CloseRequested` in the target window’s event loop. The close button targets one window. The macOS Quit command (⌘Q) requests closure of every open window. The application decides which windows to close and whether its loop should end.

| `Window` member | Behavior |
| --- | --- |
| `void RequestClose()` | Requests closure and wakes the event loop. If the queue already ends in `CloseRequested`, that event covers both requests. The caller decides whether to hide or destroy the window. |

### Input

Each window has an event queue and an input snapshot. Read the queue when the order of clicks, keystrokes or close requests matters. Read the snapshot to find out which controls are held during the current iteration.

[application.hpp](../include/vk_window_lib/application.hpp) · [input.hpp](../include/vk_window_lib/input.hpp)

#### `Input` events and cursor control

`Input` is the noncopyable, nonmovable interface borrowed from `Window::GetInput()`. Native callbacks enqueue notifications during `Application::PumpEvents()`, `WaitEvents()` or window operations. `PumpEvents()` publishes a separate snapshot of keys, buttons, text, relative pointer motion and scroll for each window. Draining the queue does not consume the snapshot.

##### Read the event queue

| `Input` member | Behavior |
| --- | --- |
| `std::optional<Event> NextEvent()` | Removes and returns the next event, or returns empty. |
| `bool NextEvent(Event& event)` | Removes the next event into the output argument. Returns false and leaves it unchanged if the queue is empty. |
| `std::size_t GetDroppedEventCount() const noexcept` | Returns the cumulative overflow count. When full, the queue normally evicts its oldest event. If the head is `CloseRequested`, the incoming event is dropped. Adjacent move and size updates can coalesce. Consecutive `Refresh` events coalesce into one, as do consecutive `CloseRequested` events. Coalescing does not increase the overflow count. |

`Input::Event::type` selects the payload to read. A default-constructed `Input::Event` has type `None`.

| Payload | Fields and defaults |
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

| Type | Description |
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

##### Track touch contacts and gestures

Track a contact by the pair `(event.touch.surface, event.touch.id)` from `TouchBegan` through `TouchEnded` or `TouchCancelled`. Losing focus cancels the window’s active contacts. Hardware that produces only pointer or scroll events and gestures reserved by the OS may yield no touch events.

| `Input::TouchSurface` | Meaning of `event.touch.position` |
| --- | --- |
| `Screen` | Windows touchscreen position in logical points from the top left of the window’s content area. |
| `Trackpad` | Indirect touch position on the trackpad surface, normalized to [0, 1] on both axes from the top left. |

For `Magnify`, multiply the current zoom by `1 + event.gesture_delta`. To rotate a `Camera2D` with the gesture, subtract the `Rotate` event’s counterclockwise delta from `rotation_degrees`. Both gestures use `event.position` as the anchor in window logical points. Windows touchscreen gestures use the midpoint of two active screen contacts. Trackpad gestures use the pointer location.

When the Windows precision touchpad APIs are available, the window registers for native two-finger input. The recognizer can emit precise scrolling, magnification and rotation. Contact positions require device bounds. System-reserved gestures may be unavailable. Compatibility wheel messages, including fractional steps, stay in `wheel_steps` when native handling is unavailable.

##### Query the live pointer

On the main thread, these calls query the native pointer immediately, including inside a live-resize callback. [Pointer state for the current event loop iteration](#pointer-and-scrolling)

| `Input` member | Behavior |
| --- | --- |
| `Point QueryMousePositionNow() const` | Reads the current pointer position in logical points relative to the content area’s top left. |
| `bool QueryHoveredNow() const` | Queries whether the pointer currently hovers over the content area. |

##### Set the cursor shape and mode

Use `SetCursorShape` to show a text cursor over an editing area or a resize cursor over a divider. For unbounded relative movement, set the mode to `Locked` and read `input.GetSnapshot().GetMouseDelta()` each iteration.

| `Input` member | Behavior |
| --- | --- |
| `void SetCursorShape(CursorShape shape)` | Selects a standard system cursor. An unavailable shape raises `WindowError`. |
| `void SetCursorMode(CursorMode mode)` | `Normal` shows the system cursor. `Hidden` hides it over the window. `Locked` hides and captures it while the window has focus. |
| `CursorMode GetCursorMode() const` | Returns the selected mode. |
| `bool IsRawMouseMotionSupported() const` | Reports whether locked mode can use unaccelerated motion. The library enables it automatically when available. |
| `bool IsMouseButtonSupported(MouseButton button) const` | Checks backend support. The Windows mouse path supports Left, Right, Middle, Button4 and Button5. |
| `bool IsTrackpadInputSupported() const` | Reports whether the native trackpad observer is installed for this window. Hardware presence is independent. |

`Input::CursorShape` accepts `Arrow`, `Text`, `Crosshair`, `Hand`, `ResizeHorizontal`, `ResizeVertical`, `ResizeNWSE`, `ResizeNESW`, `ResizeAll` and `NotAllowed`. Invalid shape or mode values raise `ArgumentError`.

#### `Input::Snapshot` per-window state

| `Input` member | Behavior |
| --- | --- |
| `const Input::Snapshot& Input::GetSnapshot() const` | Borrows the last publication on the main thread. A copy owns its state, including text. Before the first pump it contains default values. |

##### Keys and mouse buttons

Use `input.GetSnapshot().GetState(key).pressed` for a shortcut or `.down` for continuous movement. The same call accepts a mouse button.

| Type | Description |
| --- | --- |
| `Input::Key` | Physical key positions named for the standard US keyboard layout, covering A–Z, `Zero` through `Nine`, F1–F12, navigation, editing, punctuation, lock and system keys, the numeric keypad and separate left/right modifier keys. Use them for shortcuts and state. Use committed text for characters. `Count` is a range sentinel. |
| `Input::MouseButton` | Buttons include `Left`, `Right`, `Middle` and `Button4` through `Button8`. `Count` is a range sentinel. |
| `ButtonState` | `down` reports whether the control is held at publication. `pressed` and `released` report edges since the prior publication and can both be true in the same snapshot. All three default to false. |

`Input::Key::None` and `Input::MouseButton::None` mark absent event payloads. Both `None` and `Count` are invalid for state queries.

| `Input::Snapshot` member | Behavior |
| --- | --- |
| `ButtonState Input::Snapshot::GetState(Input::Key key) const` | Reads the held state and edges of a physical key. |
| `ButtonState Input::Snapshot::GetState(Input::MouseButton button) const` | Reads the same flags for a mouse button. |

| Key group | Identifiers |
| --- | --- |
| Letters | `A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `I`, `J`, `K`, `L`, `M`, `N`, `O`, `P`, `Q`, `R`, `S`, `T`, `U`, `V`, `W`, `X`, `Y`, `Z` |
| Digits | `Zero`, `One`, `Two`, `Three`, `Four`, `Five`, `Six`, `Seven`, `Eight`, `Nine` |
| Function keys | `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12` |
| Control and navigation | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| Modifiers | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| Locks and system keys | `CapsLock`, `ScrollLock`, `NumLock`, `PrintScreen`, `Pause`, `Menu` |
| Numeric keypad | `Keypad0` through `Keypad9`, `KeypadDecimal`, `KeypadDivide`, `KeypadMultiply`, `KeypadSubtract`, `KeypadAdd`, `KeypadEnter`, `KeypadEqual` |
| Punctuation | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

##### Pointer and scrolling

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

##### Read committed text

Read `input.GetSnapshot().GetTextInput()` to collect committed UTF-8 text, including characters entered through an input method. A text field can keep a `std::string value` between iterations and call `value.append(window.GetInput().GetSnapshot().GetTextInput());` in the frame callback.

| `Input::Snapshot` member | Behavior |
| --- | --- |
| `std::string_view GetTextInput() const noexcept` | Borrows committed UTF-8 text from the last published snapshot, including repeated input. `size()` counts bytes. Copy or append the text before the next `PumpEvents()` or window destruction. Individual `TextInput` events carry one `char32_t` code point. |

In the `NextEvent()` loop that handles keys and clicks, read `event->codepoint` when `event->type` is `Input::Event::Type::TextInput`. A committed character can reach the application through either interface. Choose one source for appending text so that a character is inserted once.

#### `Application::GamepadSnapshot` gamepad input

Each `PumpEvents()` samples mapped gamepads once for the whole runtime. A native sampling failure is reported by `PumpEvents()` and preserves the last successfully published gamepad list. `app.GetGamepadSnapshots()` borrows the resulting list until the next pump or runtime destruction. Each entry carries its slot `id`, mapping `name`, `buttons` and `axes`. Copy an entry to keep it. A newly connected device reports its held state with both edges clear. Reusing a disconnected slot starts a fresh baseline. A press and release entirely between two samples can be missed.

| Member | Behavior |
| --- | --- |
| `std::span<const Application::GamepadSnapshot> Application::GetGamepadSnapshots() const` | Returns the published list on the main thread. It is empty before the first pump and when no mapped device was sampled. |
| `ButtonState Application::GamepadSnapshot::GetState(GamepadButton button) const` | Reads the held state and edges from the same sample as the axes. |
| `bool Application::GamepadSnapshot::IsButtonMapped(GamepadButton button) const` | Reports whether the active mapping has a source for this button. The built-in Windows XInput mapping omits Guide. |
| `float Application::GamepadSnapshot::GetAxis(GamepadAxis axis) const` | Returns an axis value in [−1, 1]. A released trigger reads −1. |

`Application::GamepadButton` includes `A`, `B`, `X`, `Y`, `LeftBumper`, `RightBumper`, `Back`, `Start`, `Guide`, `LeftThumb`, `RightThumb`, `DpadUp`, `DpadRight`, `DpadDown` and `DpadLeft`. `Application::GamepadAxis` includes `LeftX`, `LeftY`, `RightX`, `RightY`, `LeftTrigger` and `RightTrigger`. Passing `Count` or another invalid value to either accessor raises `ArgumentError`.

### Geometry and colors

Points, rectangles, colors and transforms are values you can prepare before opening a window. For example, a button can use the same rectangle for layout and pointer hit testing.

[types.hpp](../include/vk_window_lib/types.hpp) · [color_palette.hpp](../include/vk_window_lib/color_palette.hpp) · [scene2d.hpp](../include/vk_window_lib/scene2d.hpp)

#### `Point`, `Rect` and pixel coordinates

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

#### `Color` and the palette

Pass a named color for a basic fill, or use `MakeColor` to set the RGB components and opacity yourself. For example, `MakeColor(0.0f, 0.0f, 1.0f, 0.5f)` gives you blue at half opacity.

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

#### `Transform2D` affine transforms

`Transform2D` defaults to the identity transform. `m00`, `m01`, `m10`, `m11` form the linear matrix and `tx`, `ty` are translations. For a column vector the output is `(m00*x + m01*y + tx, m10*x + m11*y + ty)`.

In `translation * scale`, the point is scaled first and translated second. Given a transform from local to canvas coordinates, its inverse maps a point on the canvas back to local coordinates.

| `Transform2D` member | Behavior |
| --- | --- |
| `static Transform2D Translation(float x, float y)` | Creates a horizontal and vertical translation. |
| `static Transform2D Rotation(float degrees)` | Rotates around the origin in degrees. Positive angles are clockwise in Y-down coordinates. |
| `static Transform2D Scale(float x, float y)` | Scales each axis independently. Zero makes the transform singular and a negative factor reflects that axis. |
| `Point ToTransformed(Point point) const` | Maps a point through the matrix. Throws `UsageError` if the result cannot be represented by finite floats. |
| `Transform2D operator*(const Transform2D& other) const` | Composes transforms. The right-hand operand acts on the point first. Throws `UsageError` if the product cannot be represented by finite floats. |
| `bool TryInvert(Transform2D& inverse) const noexcept` | Returns true and writes the inverse when it can be represented with finite floats. On failure, returns false and leaves `inverse` unchanged. |
| `bool IsIdentity() const noexcept` | Compares all six components with identity exactly. |

#### `Camera2D` world and screen coordinates

Set `Camera2D::target` to the world point you want to see at `offset` on the canvas. Both points default to the origin. `rotation_degrees` defaults to zero and positive angles rotate clockwise. `zoom` defaults to one and must be finite and positive.

| `Camera2D` member | Behavior |
| --- | --- |
| `Transform2D GetTransform() const` | Returns the world-to-canvas transform. Pass it to `Frame::PushTransform` before drawing the scene and call `PopTransform` afterward. |
| `Point WorldToScreen(Point world) const` | Converts a world position into canvas logical points. |
| `Point ScreenToWorld(Point screen) const` | Converts a position such as `Input::Snapshot::GetMousePosition()` into world coordinates. Raises `ArgumentError` if the inverse transform cannot be represented. |

#### `Rect`, `Circle2D` and `Segment2D` intersection checks

Keep both shapes in the same coordinate space. A `Circle2D` has a `Point center` and a `float radius`. A `Segment2D` has `Point start` and `end`. Coordinates must be finite, and circle radii and rectangle spans must be nonnegative. Invalid geometry raises `ArgumentError`.

| Function | Behavior |
| --- | --- |
| `bool Circle2D::Contains(Point point) const` | Includes the interior and the circumference. |
| `bool Overlaps(Rect a, Rect b)` | Requires positive overlap on both axes. Rectangles that only touch at an edge or corner return false. |
| `bool Intersects(Rect a, Rect b)` | Includes edge and corner contact between nonempty rectangles. An empty rectangle returns false. |
| `bool Intersects(Circle2D a, Circle2D b)` | Includes contact at a single point. |
| `bool Intersects(Circle2D circle, Rect rect)` | Includes contact with any edge or corner of a nonempty rectangle. An empty rectangle returns false. |
| `bool Intersects(Circle2D circle, Segment2D segment)` | Includes tangency and contact at either endpoint. Coincident endpoints are treated as a point. |

The circle/rectangle and circle/segment overloads accept either argument order.

#### `CubicBezierPoint` curve evaluation

Use the same endpoints and control points to place an object along the curve or draw its path. [Draw the curve on a frame](#shapes-outlines-and-bézier-curves)

| Function | Behavior |
| --- | --- |
| `Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t)` | Evaluates the curve from `start` at zero to `end` at one. A parameter outside [0, 1] raises `ArgumentError`. |

### 2D drawing

[drawing.hpp](../include/vk_window_lib/drawing.hpp) · [window.hpp](../include/vk_window_lib/window.hpp) · [scene2d.hpp](../include/vk_window_lib/scene2d.hpp)

#### `Canvas` frame submission and text preparation

Borrow the window’s canvas and pass a drawing function to `Render`. A dirty region restricts a draw to part of the last valid window image.

##### Submit a frame with `Render`

A frame is the interval during which the canvas records drawing commands. The canvas is idle immediately after window creation and between frames.

A `Canvas` belongs to its window. All four overloads return `FrameResult`. Supply a callable accepting `Frame&`. The frame is a main-thread, noncopyable borrow for that callback only. A canvas can have one active callback. Destroy the owning window after its callback returns.

| `Canvas` call | Target and background |
| --- | --- |
| `Render(draw)` | The full window. Uses its native background in the current appearance, or transparent for a transparent window. |
| `Render(WindowFrameOptions{.region = dirty, .background = color}, draw)` | Both fields are optional. The region uses window logical points. Pixels outside it are preserved. |
| `Render(layer, draw)` or `Render(layer, background, draw)` | The entire `RenderTexture`. The default background is transparent. A hidden window can render offscreen. |

`Render` invokes the callback synchronously at most once. Returning normally submits the frame. `frame.Cancel()` discards the recording and disallows further drawing. An exception escaping the callback cancels and propagates. Within a callback, a `UsageError` from a drawing command rolls back that command. Other recording failures can cancel the frame. Commands execute in paint order with premultiplied alpha blending in linear space.

| `FrameResult` | Handling |
| --- | --- |
| `Submitted` | Clear the request. Submission has succeeded. GPU completion and display can follow later. |
| `Empty` | Drop the empty or fully clipped window region. |
| `Retry` | Keep the original request until the window can draw. |
| `NeedsFullRedraw` | Schedule a full-window draw. A partial frame needs a valid base after window creation, resize or a cancelled window recording. An out-of-date presentation can return this result after the callback ran. |
| `Cancelled` | The callback discarded its frame. The caller decides whether to request another. |

For a partial update, keep `bool dirty` and `WindowFrameOptions request` across iterations. Set `request.region` to the damaged rectangle. Here `draw` can paint the whole scene and cancellation drops this request.

```cpp
if (dirty)
{
    const auto result = canvas.Render(request, draw);

    if (result == vk_window_lib::FrameResult::NeedsFullRedraw) request.region.reset();

    else if (result != vk_window_lib::FrameResult::Retry) dirty = false;
}
```

Keep simulation and input processing outside the drawing callback. `frame.GetPixelSize()` gives the active target’s physical extent. `canvas.IsDrawingUsable()` reports backend health.

To reuse submitted pixels in another frame, render into a `RenderTexture`. [Offscreen targets](#rendertexture-offscreen-targets)

##### Choose a font and prepare glyphs

Text rendering has two steps. Prepare the glyphs on an idle canvas with `CacheText`, then draw the text in an active frame with `DrawText`. Each window keeps the glyph cache for its default font.

Set `Window::Options::font` before constructing the window to choose the default font path, atlas size and eager loading. Prepare a `TextFont` with a logical `float size` (default 16) and optional `Canvas::FontFace face`. Leaving `face` empty selects the window font. For an additional font call `canvas.LoadFont(path)` while idle and pass `{.size = size, .face = face}` to the same cache, measure and draw operations. `face.GetDevice()` returns its shared device.

| `Canvas::Font` field and default | Description |
| --- | --- |
| `std::string path` | Optional font file path. An empty path selects the system UI font. An explicit path that fails to load raises `FontLoadError` when the font is loaded. NUL is invalid. |
| `int atlas_size = 1024` | Edge length of one square, single-channel atlas page in pixels. Minimum 16. |
| `bool eager = false` | Set true to load the font when constructing the window. Otherwise the font loads when first needed. |

| `Canvas` member | Behavior |
| --- | --- |
| `FontFace LoadFont(std::string_view path, int atlas_size = 1024)` | Loads a font with its own glyph cache while the canvas is idle. An empty path selects the system UI font. A path containing NUL or an atlas page smaller than 16 pixels raises `FontConfigurationError`. A font that cannot be loaded raises `FontLoadError`. |
| `void CacheText(std::string_view text, const TextFont& font)` | While idle, prepares codepoint glyphs, shaped glyphs and subpixel phases for the whole UTF-8 run. Throws `FontCapacityError` if a glyph bitmap cannot fit on a single page or the font face limit is reached. Failed preparation preserves the previously published cache. |
| `bool IsFontCached(std::string_view text, const TextFont& font)` | While idle, checks that all glyphs are prepared for the run. Empty text returns true with a valid size. |
| `void RemoveTextCache(std::string_view text, const TextFont& font)` | While idle, removes the run’s glyph keys at that pixel size. Other runs sharing those keys are affected. Removing all keys for the size releases its atlas pages. Partial removal leaves the page packing intact. |

Cache the complete text at its intended size. The required keys include code points, shaped glyphs and the line-break marker for multiline text. Preparing the whole run also covers ligatures, contextual forms and fallback faces. Text that uses only cached keys can reuse them, as the demo does for decimal digits.

The cache uses a pixel size of `floor(font.size × display_scale + 0.5)`, from 1 through 16384. This size is checked even for empty text. When the display scale changes, check or prepare the run again if its pixel size has changed.

Atlas pages are allocated as needed. Caching another run or pixel font size preserves all existing glyphs. Removing all cached keys at a pixel size releases its atlas pages. The default font’s cache belongs to the window. Copies of a `FontFace` share the same cache and retain its graphics device. The last handle releases that cache. A canvas on the same device can reuse the face at a matching pixel size. Passing a face from another device raises `DeviceMismatchError`.

For an editable field, keep `std::string value` and the logical `font_size` between frames. With `input` and `canvas` borrowed from the window, append the committed text and cache the edited run before starting the next draw.

```cpp
if (const auto typed = input.GetSnapshot().GetTextInput(); !typed.empty())
{
    value.append(typed);
    canvas.CacheText(value, {.size = font_size});
}
```

##### Measure text with `MeasureText`

Measure text while the canvas is idle and draw the prepared run during a frame. Use the advance width to position the next label. When alignment depends on the visible glyphs, cache them first and pass `include_ink = true` to `MeasureText`.

| `Canvas` member | Behavior |
| --- | --- |
| `Canvas::TextMetrics Canvas::MeasureText(std::string_view text, const TextFont& font, bool include_ink = false)` | While idle, measures one line in logical points. Set `include_ink` to request ink bounds after caching the glyphs. |

| `Canvas::TextMetrics` field | Description |
| --- | --- |
| `float width = 0.0f` | Advance width of the line in logical points. |
| `float ascent = 0.0f` | Ascender distance above the baseline. |
| `float descent = 0.0f` | Descender distance below the baseline. |
| `float line_gap = 0.0f` | Additional spacing between lines. |
| `float ink_top = 0.0f` | Top of visible ink relative to the baseline, positive downward. |
| `float ink_bottom = 0.0f` | Bottom of visible ink in the same coordinates. Both ink fields are zero when ink bounds are omitted or the line has no ink. |

For `CacheText`, `IsFontCached`, `RemoveTextCache` and `DrawText`, LF (`\n`) and CRLF (`\r\n`) each count as one line break and share a cache key. A standalone `\r` stays in the line. Invalid UTF-8 decodes to `U+FFFD`, which has the same explicit caching requirement as other characters. `MeasureText` measures one line.

##### Window readback and draw counters

Read window pixels after presenting a frame, while the canvas is idle. Bound the region by `Canvas::GetCanvasSize()`. `Window::GetFramebufferSize()` reports the native framebuffer extent, which can differ from the canvas.

| `Canvas` member | Behavior |
| --- | --- |
| `PixelSize GetCanvasSize() const` | Physical extent of the window canvas. Within a draw, `frame.GetPixelSize()` reports the active target extent. |
| `Image ReadPixels(PixelRegion region) const` | Reads a nonempty, fully contained region of the last valid window canvas on the owner thread while idle. The image owns its size and straight sRGB RGBA8. An invalid region raises `ArgumentError` and an unavailable frame raises `StateError`. |
| `Image ReadPixels() const` | Reads the entire valid window image with the same representation and preconditions. |
| `Stats GetStats() const` | Returns this window’s cumulative drawing and presentation counters. |

**`Canvas::Stats`**

These counters start at zero for each window. Subtract two readings from the same canvas to measure an interval.

| Field | Description |
| --- | --- |
| `uint64_t recorded_draws = 0` | Window and offscreen draw commands recorded after batching. |
| `uint64_t presentation_copy_pixels = 0` | Canvas pixels converted for presentation. Each recorded conversion counts the full canvas once, including after a partial redraw with `WindowFrameOptions::region`. |

For an offscreen target use `layer.ReadPixels()`. The device reports upload counters shared across windows. [Texture readback](#textureview-and-texture-readback) · [Device upload counters](#resource-ownership-and-upload-counters)

#### `Frame` drawing commands

The `Frame&` passed to the callback records commands for the window or offscreen texture selected by `Canvas::Render`.

##### Inspect the target size or cancel a frame

| `Frame` member | Behavior |
| --- | --- |
| `PixelSize GetPixelSize() const` | Returns the physical pixel size of the active window or offscreen target. |
| `void Cancel()` | Discards this recording. If the callback then returns normally, `Canvas::Render` returns `FrameResult::Cancelled`. |

##### Shapes, outlines and Bézier curves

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

| Parameter (other arguments valid) | Zero | Negative |
| --- | --- | --- |
| Width or height for `DrawRect`, `DrawRoundedRect` and `DrawRoundedOutline` | Skips drawing | Throws `ArgumentError` |
| Rectangle border width / corner radius | Omits the border / makes the corner square | Throws `ArgumentError` |
| Line thickness | Skips drawing | Throws `ArgumentError` |
| Circle radius / circle outline thickness | Skips drawing | Throws `ArgumentError` |

To draw a cubic Bézier curve, supply its two endpoints and two control points in logical points. The same curve can supply positions along a path.

| `Frame` member | Behavior |
| --- | --- |
| `void Frame::DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness = 1, int segments = 32)` | Draws one round-capped stroke. Joints and self-intersections receive the stroke opacity once. Thickness is in logical points. `segments` is an upper bound. A nonpositive count raises `ArgumentError`. Subdivision stops at a chord error of 1/64 target pixel or 2048 segments. |

All segments of one curve form a single drawing operation for validation and rollback.

To evaluate a position along the same curve, call `CubicBezierPoint`. [Curve evaluation](#cubicbezierpoint-curve-evaluation)

##### Draw meshes and set blending

Use a triangle mesh for shapes with vertex colors or custom texture coordinates. Each `Canvas::Vertex2D` contains a logical-point `position`, normalized texture coordinates `uv`, and a straight sRGB `color` that defaults to white. The canvas interpolates vertex colors in linear space.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices = {}, const std::optional<TextureView>& texture = std::nullopt)` | Draws triangles under the current transform and clip. Each triple of indices selects three vertices. An empty index span uses consecutive vertices. The draw copies the geometry and retains the optional texture, which uses linear filtering and edge clamping. Omitting the texture uses white. |
| `void SetBlendMode(Canvas::BlendMode mode)` | Selects the mode for subsequent draws in the active frame. Invalid modes raise `ArgumentError`. |
| `Canvas::BlendMode GetBlendMode() const` | Returns the active frame's blend mode. Every frame starts in `BlendMode::Alpha`. |

The element count must be divisible by three, and every index must refer to a vertex. Violations raise `ArgumentError`. A supplied texture must be sampleable on the canvas device.

| `Canvas::BlendMode` | Effect in linear color space |
| --- | --- |
| `Alpha` | Composites the source over the destination using premultiplied alpha. |
| `Additive` | Adds premultiplied colors and alpha, clamping the result to one. |
| `Multiply` | Modulates destination color by source color and opacity. Destination alpha is preserved. |

##### Transform coordinates and clip drawing

A transform maps subsequent drawing from local coordinates onto the canvas. The clip rectangle always uses the drawing target’s logical coordinates. For example, you can keep a list’s clip fixed while translating its rows as the list scrolls.

| `Frame` member | Behavior |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | Saves the current transform and right-multiplies it by the supplied transform. Translations are in logical points. |
| `Transform2D GetTransform() const` | Returns the current transform, initially identity in each frame. |
| `void PopTransform()` | Restores the last saved transform. An empty stack raises `StateError`. |
| `void ResetTransform()` | Restores identity at the current level. `PopTransform` can still restore each saved transform. |
| `void SetScissor(Rect rect)` | Replaces the current clip within the frame’s redraw region. The rectangle uses target logical coordinates, independent of the transform. An empty clip excludes all drawing. |
| `void PushScissor(Rect rect)` | Saves the current clip and intersects it with the supplied target-coordinate rectangle. |
| `void PopScissor()` | Restores the last saved clip. An empty stack raises `StateError`. |
| `void ClearScissor()` | Restores the frame’s redraw region as the current clip and retains saved clips on the stack. |
| `void ClearTargetRegion(Rect rect)` | Writes transparent black to the intersection of the rectangle and the redraw region. The rectangle uses target coordinates and ignores the transform and user clip. |

| Parameter (other arguments valid) | Zero | Negative |
| --- | --- | --- |
| Width or height for `ClearTargetRegion` / `WindowFrameOptions::region` | Clears no pixels / returns `Empty` | Throws `ArgumentError` |
| Width or height for `SetScissor` / `PushScissor` | Sets an empty clip | Throws `ArgumentError` |

##### Draw cached text

Pass the prepared text and `TextFont` to `frame.DrawText`. [Font configuration and glyph caching](#choose-a-font-and-prepare-glyphs) · [Text measurement](#measure-text-with-measuretext)

| `Frame` member | Behavior |
| --- | --- |
| `void Frame::DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font, Canvas::Align align = Canvas::Align::Left, float line_spacing = 1)` | Draws prepared UTF-8 in the active frame. Checks every line before recording any part of the run and raises `FontUsageError` for missing glyphs, even for transparent or clipped text. Drawing never rasterizes or caches missing glyphs. `top_left` is the origin of the first line’s alignment span. Each line aligns within `alignment_width` logical points. Only explicit newlines start a new line. Use the scissor to clip text. Newlines advance by `(ascent + descent + line_gap) × line_spacing`. Spacing must be finite and positive. |

`Canvas::Align` sets horizontal placement for each line independently. `Left` aligns to the left boundary, `Center` centers the line and `Right` aligns to the right boundary.

Include `windows.h` and `windowsx.h` before the library headers. The library undefines `DrawText`, `IsMinimized` and `IsMaximized` so these macros cannot rewrite member calls. If Win32 headers define them later, undefine them again. Native code can call `DrawTextW`, `DrawTextA`, `IsIconic` and `IsZoomed`.

##### Texture sampling and nine-patch drawing

In an active frame, `DrawTexture(destination, texture)` draws the whole image into a rectangle in logical points. The texture must belong to the window’s device. By default the canvas uses linear filtering and a white tint.

| `Frame` member | Behavior |
| --- | --- |
| `void DrawTexture(Rect destination, const TextureView& texture, const Canvas::TextureOptions& options = {})` | Draws the entire source with default options. Pass named options such as `{.filter = vk_window_lib::Canvas::Filter::Nearest}` to override sampling. |

For a sprite sheet, set `source_pixels` to the frame you want in texture pixels. For pixel art, choose `Canvas::Filter::Nearest` to keep the edges sharp when scaling up.

For both textures and nine-patches, a cropped source samples mip level zero so lower levels cannot introduce adjacent tiles. Linear sampling clamps to the first and last texel centers inside the crop. An axis narrower than one texel samples its midpoint. Full-image draws can use the generated mip chain.

| Field | Meaning |
| --- | --- |
| `std::optional<PixelRect> source_pixels{}` | Floating source bounds in texture pixels. Omit for the entire image. The source rectangle must fit within the texture. Zero extent skips drawing and negative extent raises `ArgumentError`. |
| `float rotation_degrees = 0.0f` | Clockwise rotation around the destination center. Defaults to zero. |
| `Filter filter = Filter::Linear` | Defaults to `Canvas::Filter::Linear`. Use `Canvas::Filter::Nearest` for nearest-neighbor sampling. Other enum values raise `ArgumentError`. |
| `Color tint = color_white` | Straight sRGB multiplier for color and opacity. Defaults to `color_white`. |

Once a draw records a texture sample, every alias of that resource is protected against `Update` and offscreen writes until all reading frames submit or cancel, including frames on other windows. A conflicting write raises `StateError` immediately. Use separate textures to show two different versions within a frame. Recorded mesh geometry and shader parameters are copied. GPU work retains all required resources until completion.

To preserve the corners of a resizable panel use `frame.DrawNinePatch(destination, texture, options)`. `NinePatchOptions` contains an optional `PixelRect source_pixels`, `PatchInsets insets` and `Color tint` (white by default).

| Function | Behavior |
| --- | --- |
| `void Frame::DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)` | Draws in the active frame. The source rectangle and its `left`, `top`, `right` and `bottom` insets are in texture pixels. The insets must be nonnegative and fit within the source, which must fit within the texture. Each border uses the same numeric width in destination logical points. If the destination is too small, opposite borders shrink proportionally along that axis. |

##### Draw with a shader

Pass a compiled `Shader` to `frame.DrawShader` with parameters and any source textures. [Shader compilation and GLSL](#shader-pipelines-and-glsl)

| `Frame` member | Behavior |
| --- | --- |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Parameters& parameters = {})` | Draws a procedural shader with no source images. Supply parameters directly as the third argument. |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Inputs& inputs)` | Supplies named inputs for `main` or `mainImage`. The draw copies the values and retains the textures in `inputs.sources`. |
| `void DrawShader(Rect destination, const Shader& shader, const TextureView& source, const Shader::Parameters& parameters = {})` | Shades the destination rectangle in the active frame, respecting the current transform and clip. The draw copies its parameters and retains the shader and optional source until GPU completion. An empty shader raises `StateError`. A foreign device raises `DeviceMismatchError`. Source textures obey the sampling rules of `DrawTexture`. Zero spans skip drawing after handle validation. |
| `void DrawShader(Rect destination, const Shader& shader, std::span<const TextureView> sources, const Shader::Parameters& parameters = {})` | Binds textures in span order under the same drawing and lifetime rules as `DrawShader`. All sources must be sampleable on the canvas device. Passing more than `Shader::max_sources` (four) raises `ArgumentError`. |

`Shader::Parameters` is `std::array<std::array<float, 4>, 4>`. An omitted parameter block is zero-initialized.

Draw the submitted `layer` with the `grayscale` shader and its `parameters` when the window is dirty. [Offscreen layer and redraw flag](#rendertexture-offscreen-targets) · [Grayscale shader and parameters](#shader-pipelines-and-glsl)

```cpp
if (dirty)
{
    const auto result = canvas.Render([&](vk_window_lib::Frame& frame) {
        frame.DrawShader({0, 0, 200, 120}, grayscale, layer, parameters);
    });
    dirty = result != vk_window_lib::FrameResult::Submitted;
}
```

##### Pointer drawing example

Hold the left mouse button to draw a circle at the pointer. The position from `GetMousePosition()` goes straight into `DrawCircle` because both use logical points. Escape or a close request exits the program. If drawing is temporarily unavailable, the loop waits briefly before retrying.

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    vk_window_lib::Application application;
    vk_window_lib::Window window;
    application.Run([&] {
        auto& input = window.GetInput();
        const auto& snapshot = input.GetSnapshot();

        if (snapshot.GetState(vk_window_lib::Input::Key::Escape).pressed) return false;

        while (const auto event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        const auto result = window.GetCanvas().Render([&](vk_window_lib::Frame& frame) {
            if (snapshot.GetState(vk_window_lib::Input::MouseButton::Left).down)
            {
                frame.DrawCircle(snapshot.GetMousePosition(), 10, vk_window_lib::color_blue);
            }
        });

        if (result != vk_window_lib::FrameResult::Submitted) application.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

### Images and GPU resources

An `Image` owns editable pixels in CPU memory. Upload them to a `Texture` to draw the same image across frames. Each draw call sets its position, size and sampling on the canvas.

[image.hpp](../include/vk_window_lib/image.hpp) · [graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp) · [shader.hpp](../include/vk_window_lib/shader.hpp)

#### `Image` CPU pixels

##### Edit and save an image

Use `Image` to edit pixels in CPU memory before uploading a texture. The `size` field gives the width and height in physical pixels. The `rgba8` vector owns tightly packed rows starting at the top left. Each pixel holds straight sRGB red, green and blue followed by linear alpha. Copying an image copies its pixels. These operations can run without a window or graphics device.

| `Image` member | Behavior |
| --- | --- |
| `static Image Load(std::string_view path)` | Opens the file and decodes its first image with the platform decoder, applying orientation metadata. An empty path or embedded NUL raises `ArgumentError`. |
| `static Image Decode(std::span<const std::uint8_t> encoded)` | Decodes the first image from encoded bytes in memory with the same orientation rules. Empty input raises `ArgumentError`. The result owns its pixels independently of the byte span. |
| `Image Crop(PixelRegion region) const` | Copies a nonempty rectangle from the source image into a new image of the region’s size. An empty or out-of-bounds region raises `ArgumentError`. |
| `Image ResizeNearest(PixelSize destination) const` | Returns a new image of the requested size, sampling the nearest source pixel at each destination pixel center. |
| `std::vector<std::uint8_t> EncodePng() const` | Encodes the pixels as PNG and returns the bytes. |
| `void SavePng(std::string_view path) const` | Writes a temporary PNG in the destination directory, then replaces the destination after the temporary file closes successfully. An empty path or embedded NUL raises `ArgumentError`. |

Cropping, resizing and encoding require positive, supported dimensions and exactly `width × height × 4` bytes of pixel storage. Invalid dimensions or a mismatched buffer raise `ImageFormatError`. File and codec failures raise `ImageError` or a subclass. Upload the result with `device.CreateTexture(image)`.

##### Background decoding with `Image::LoadTask`

`Image::LoadAsync(path)` starts a move-only CPU decode task. Take its `Image` once, then pass it to `device.CreateTexture(image, generate_mipmaps)` on the device thread. The image remains available if an upload fails. Releasing a running task may block until its decode finishes.

| `Image::LoadTask` member | Behavior |
| --- | --- |
| `LoadTask() noexcept` | Creates an empty task. |
| `LoadTask(LoadTask&& other) noexcept` | Transfers ownership from `other` and leaves it empty. |
| `LoadTask& operator=(LoadTask&& other) noexcept` | Replaces the current task by transferring ownership from `other`. Releasing an unfinished current task can block. |
| `~LoadTask()` | Releases the task. Destroying the last owner of an unfinished background decode can block until that decode finishes. |
| `static Image::LoadTask Image::LoadAsync(std::string path)` | Starts decoding an owned path on a background thread. |
| `bool IsValid() const noexcept` | Reports whether the task still holds a decode result that can be taken, including a pending decode. |
| `bool IsReady() const` | Returns true when decoding has completed, including failed decoding. An empty or consumed task raises `StateError`. The query does not wait or rethrow decode errors. |
| `Image Wait()` | Waits for and consumes the result. A decode error propagates and consumes the task. An empty or consumed task raises `StateError`. |
| `std::optional<Image> TryTake()` | Returns `nullopt` while decoding. Once ready, follows `Wait()`. |

#### `GraphicsDevice` shared GPU device

##### Obtain and share a device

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

To share textures or shaders with a second window, set `options.device = first.GetDevice();` before constructing it with `options`. Leaving the option empty lets the runtime reuse a usable device or create one.

##### Create textures and shaders

Use `CreateTexture` for pixels already in memory and `LoadTexture` for an image file. Include `<vk_window_lib/texture.hpp>` when creating or receiving a `Texture`. Uploads run on the device’s owning thread. Texture dimensions and update regions use physical pixels.

Color textures use premultiplied linear RGBA16 on the GPU. Filtering and mipmap generation weight colors by opacity, so transparent pixels do not add a colored fringe. The base level takes 8 bytes per pixel on the GPU and the original RGBA8 copy takes 4 bytes per pixel on the CPU, excluding staging and mip levels.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | Uploads tightly packed straight sRGB RGBA8 from the top left. Dimensions must be positive and the byte count must equal `width × height × 4`. Set the last argument to generate mipmaps. Requires a usable device and its owning thread. |
| `Texture CreateTexture(const Image& image, bool generate_mipmaps = false) const` | Uploads the size and RGBA8 data of an image under the same validation and threading rules. |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | Decodes an image file synchronously and uploads it. The decoder takes the first image, applies its orientation metadata and converts to straight sRGB RGBA8. Requires a usable device and its owning thread. |
| `RenderTexture CreateRenderTexture(PixelSize size) const` | Allocates a single-level target on the owner thread. Width and height must be positive and within device limits. |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | Compiles GLSL with a `shade`, `main` or `mainImage` entry point on the device’s owning thread. An empty vertex source selects the standard vertex transformation. |
| `Shader CreateShader(std::string_view fragment, Shader::Format format, std::string_view vertex = {}) const` | Selects the fragment format explicitly. A mismatched entry point raises `ShaderError`. |
| `Shader LoadShader(std::string_view path, Shader::Format format = Shader::Format::Auto) const` | Reads a UTF-8 fragment file (optional BOM) and calls `CreateShader`. Empty paths and embedded NULs in paths raise `ArgumentError`. File or compilation failures raise `ShaderError` with the path. |

##### Resource ownership and upload counters

Check ownership with `device.IsSameDevice(resource.GetDevice())` for textures, views, compiled shaders and font faces. To check a texture’s sampling readiness on the device thread use `CanSample`. Drawing checks again when recording the sample.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `bool CanSample(const TextureView& texture) const` | True for committed pixels on this usable device with no active writer. Returns false for empty handles or a foreign device. |
| `UploadStats GetUploadStats() const` | Reads cumulative uploads on the device’s owning thread, including after device loss. An empty handle raises `StateError`. |

**`GraphicsDevice::UploadStats`**

Handles for the same device share these counters. Subtract two readings to measure uploads across its windows, glyph atlases and textures.

| Field | Description |
| --- | --- |
| `std::uint64_t texture_upload_bytes = 0` | Bytes written to upload staging, including alignment padding. |
| `std::uint64_t upload_submissions = 0` | Submitted upload batches. |
| `double upload_wait_ms = 0` | Time waiting for upload fences, in milliseconds. |

#### `Texture` pixel updates

`Texture` is a shared handle to GPU pixels and their creating device. Copying shares both the pixels and later updates. Moving transfers the handle. `Reset()` and destruction release that handle’s references. Pending drawing work can retain the resources until it completes.

| `Texture` member | Behavior |
| --- | --- |
| `Texture() noexcept` | Creates an empty handle. |
| `bool IsValid() const noexcept` | Checks whether this handle holds a texture resource. To inspect its device, call `GetDevice()` and query the device status. |
| `explicit operator bool() const noexcept` | Equivalent to `IsValid()`. |
| `PixelSize GetSize() const` | Returns texture dimensions in pixels. Returns a zero size for an empty handle. |
| `GraphicsDevice GetDevice() const noexcept` | Returns a shared device handle by value. An empty texture yields an empty device. The returned handle can outlive the texture. |
| `void Update(PixelRegion region, std::span<const std::uint8_t> rgba8)` | On the device thread, replaces a nonempty region with exactly width × height × 4 packed bytes and rebuilds existing mipmaps. An empty handle or outstanding sampling recording raises `StateError`. Invalid bounds or byte count raise `ArgumentError`. The shared queue orders updates after submitted draws. Uploads can wait for a busy staging slot when reusing it. |
| `void Reset() noexcept` | Releases this handle’s texture and device references and leaves it empty. |

#### `RenderTexture` offscreen targets

To reuse a static grid or background, draw it into a texture and sample it in later frames. The same texture can serve as the input to a shader when you want to adjust its colors.

Use the window’s device to allocate a `RenderTexture` in physical pixels. Within `canvas.Render(layer, draw)`, positions use the window’s logical-point scale, and text uses the same font caches. A transparent background clears the target by default. Supply `canvas.Render(layer, background, draw)` for another color.

```cpp
void DrawPanel(vk_window_lib::Frame& frame)
{
    frame.DrawCircle({32, 32}, 16, vk_window_lib::color_white);
}

vk_window_lib::FrameResult PaintPanel(vk_window_lib::Canvas& canvas, const vk_window_lib::RenderTexture& layer)
{
    const auto result = canvas.Render(layer, DrawPanel);

    if (result != vk_window_lib::FrameResult::Submitted) return result;

    return canvas.Render(DrawPanel);
}
```

An offscreen call returns `Submitted` or `Cancelled`, or propagates an exception. A submitted offscreen frame replaces the layer’s previous pixels. After cancellation, the previous committed image is available again. A newly created layer needs its first submission before sampling or readback. Sampling an active writer, starting a second writer, or writing to a resource sampled by an unsubmitted frame raises `StateError`. A foreign device raises `DeviceMismatchError`.

Create the layer with `window.GetDevice().CreateRenderTexture({256, 256})`. To display its cached contents, keep a `bool dirty = true` across iterations and clear it after a successful window submission.

```cpp
if (dirty)
{
    const auto result = canvas.Render([&](vk_window_lib::Frame& frame) { frame.DrawTexture({0, 0, 128, 128}, layer); });
    dirty = result != vk_window_lib::FrameResult::Submitted;
}
```

Read back the submitted pixels on the device thread or pass the layer to another drawing command. [Texture readback](#textureview-and-texture-readback) · [Draw a texture](#texture-sampling-and-nine-patch-drawing)

#### `TextureView` and texture readback

`Texture` and `RenderTexture` both expose size, device, reset and readback operations. Each converts implicitly to a read-only `TextureView` that keeps the pixels and device alive. The view exposes `IsValid`, `GetSize`, `GetDevice` and both `ReadPixels` overloads.

After submitting an offscreen frame, call `layer.ReadPixels().SavePng("layer.png")` on its device thread. The same chain works on a presented idle window canvas. Reading a canvas or render texture waits for the copy fence. Uploaded textures return the original bytes from a CPU copy, including RGB under zero alpha. Every result owns its pixels.

| `Texture` / `RenderTexture` / `TextureView` member | Behavior |
| --- | --- |
| `Image ReadPixels() const` | Reads the whole base mip in physical pixels. Uploaded RGBA8 is returned as stored. Rendered pixels are converted from premultiplied linear color to straight sRGB RGBA8. |
| `Image ReadPixels(PixelRegion region) const` | Reads a nonempty rectangle from the base mip. The origin is the top left of the texture. The returned image has the dimensions of the region. |

An invalid pixel region raises `ArgumentError`. An empty handle, active writer or missing first submission raises `StateError`. An unusable device raises `DeviceUnavailableError`.

#### `Shader` pipelines and GLSL

Load a file once with `LoadShader`, or pass the same source text to `CreateShader`. Copies of a `Shader` share the compiled pipeline on that device.

`Shader::Format::Auto` checks active function definitions after macro expansion and conditional compilation. It prefers `shade` (Native), then `main` (Raylib), then `mainImage` (Shadertoy). Check the selected format with `effect.GetFormat()`. For files with several entry points, select one with `device.LoadShader(path, Shader::Format::Raylib)` or `device.CreateShader(source, Shader::Format::Shadertoy)`. Use `Shader::Format::Native` to bypass detection for a canvas function.

| `Shader` member | Behavior |
| --- | --- |
| `Shader() noexcept` | Creates an empty handle. |
| `bool IsValid() const noexcept` | Reports whether the handle holds a compiled pipeline. |
| `Shader::Format GetFormat() const noexcept` | Returns the resolved format, or `Auto` for an empty handle. |
| `GraphicsDevice GetDevice() const noexcept` | Returns the creating device by value, or an empty device for an empty shader. |

Use `Shader::Parameters` for native shaders and `Shader::Inputs` for imported effects. Passing nonzero raw parameters to an effect or supplying a mouse position, nonzero time or frame to a native shader raises `ArgumentError`. All formats allow omitted parameters and texture sources.

##### Use a raylib or Shadertoy effect

With your own `shaders/auroras.fs` file, load the shader before the render loop.

```cpp
auto effect = window.GetDevice().LoadShader("shaders/auroras.fs");
// Call this for each frame. Supply elapsed seconds and the frame number.
auto draw = [&](vk_window_lib::Frame& frame, float seconds, int index) {
    frame.DrawShader({0, 0, 640, 360}, effect, {.time = seconds, .frame = index});
};
```

To try the same draw without a file, replace the `LoadShader` line with this animated gradient.

```cpp
auto effect = window.GetDevice().CreateShader(R"(
void mainImage(out vec4 color, in vec2 coord) {
    vec2 uv = coord / iResolution.xy;
    color = vec4(uv, 0.5 + 0.5 * sin(iTime), 1.0);
}
)");
```

The library recognizes raylib-style `void main()` writing `finalColor` and single-pass Shadertoy `void mainImage(out vec4 color, in vec2 coord)`. An optional `#version 330` or `#version 450` may include `core`. The file extension is unrestricted.

| Input | raylib | Shadertoy |
| --- | --- | --- |
| Destination size in physical pixels before canvas transforms | `vec2 resolution` | `vec3 iResolution` with Z = 1 |
| Pixel position from the bottom left of the rectangle | `gl_FragCoord.xy` | Second argument of `mainImage` |
| `Shader::Inputs::time` in seconds and integer `frame`, both default to zero | `float time`, `int frame` | `float iTime`, `int iFrame` |
| `mouse` as a local `Point` from the top left in logical units, converted to bottom-left pixels. Omit for (0, 0). | `vec2 mouse` | `iMouse.xy`, with Z and W zero |
| `sources` as a span of up to four `TextureView`s | `texture(texture0, fragTexCoord)` uses the first source with top-left UVs | `texture(iChannel0, uv)` through `iChannel3` use bottom-left UVs |

Both forms use straight sRGB for texture reads and output. The canvas clamps the output to [0, 1] and converts RGB to linear before blending. `fragColor`, `colDiffuse` and missing textures are opaque white. Use simple individual declarations and two-argument `texture` calls. Custom uniforms, additional passes and other sampler operations require manual adaptation. An optional `vertex` function can read `canvas.time`, `canvas.frame`, `canvas.mouse`, `canvas.resolution` and `canvas.targetSize`.

##### Write a native canvas shader

Implement `shade(vec2 uv)` for direct access to the four parameter vectors and linear color.

| GLSL interface | Meaning |
| --- | --- |
| `vec4 shade(vec2 uv)` | Required fragment function. UV runs from `(0, 0)` at top left to `(1, 1)` at bottom right. Return straight linear RGBA. The canvas premultiplies before blending. |
| `vec4 sampleSource(vec2 uv)` | Fragment helper for linear-filtered sampling in straight linear RGBA. Accepts an uploaded texture or a submitted render texture. An omitted source samples as opaque white. |
| `vec4 sampleSource(int index, vec2 uv)` | Samples a source bound by `DrawShader`. Slots are numbered 0 through 3, and unbound slots return opaque white. `sampleSource(uv)` reads slot zero. |
| `vec2 vertex(vec2 position, vec2 uv)` | Optional vertex function. Receives the transformed position in target pixels, with Y increasing downward. Return the new position in the same space. Omitting the function preserves the position. |
| `canvas.targetSize`, `canvas.params[0..3]` | Both stages receive the target dimensions in physical pixels and four `vec4` parameter values. In C++, `Shader::Parameters` is a 4 × 4 array of floats. Omitted parameters are zero. |

Supply function definitions and any helper functions. The library supplies GLSL 450, `main`, stage inputs and outputs, texture bindings and the push constant block. The supported SPIR-V capabilities are `Shader`, `Matrix`, `ImageQuery` and `DerivativeControl`. Source or interface errors and unsupported capabilities raise `ShaderError` with stage diagnostics.

The `grayscale` shader mixes a sampled layer’s color and its grayscale value according to `canvas.params[0].x`. Compile it before entering the draw callback. [Draw the shader on a frame](#draw-with-a-shader)

```cpp
auto grayscale = window.GetDevice().CreateShader(R"(
vec4 shade(vec2 uv)
{
    vec4 color = sampleSource(uv);
    float gray = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
    return vec4(mix(color.rgb, vec3(gray), canvas.params[0].x), color.a);
}
)");
vk_window_lib::Shader::Parameters parameters{};
parameters[0][0] = 0.75f;
```

### Audio playback

An `AudioDevice` mixes sounds on the default output device. Playback continues independently of the window event loop.

[audio.hpp](../include/vk_window_lib/audio.hpp)

#### `AudioDevice` sound loading and mixing

Use `LoadSound` for a short effect you play repeatedly. For a longer track, `OpenMusic` streams the file during playback. Both accept UTF-8 paths to WAV, FLAC or MP3 files.

| `AudioDevice` member | Behavior |
| --- | --- |
| `static AudioDevice OpenDefault()` | Opens the default output device. Copies share this device and its mixer. |
| `Sound LoadSound(std::string_view path) const` | Decodes the whole file into memory and returns a voice ready to play. |
| `Sound OpenMusic(std::string_view path) const` | Opens a streaming voice. Keep the source file available during playback. |
| `void SetVolume(float volume)` | Sets the master gain for all voices on this device. |

A `Sound` keeps its device alive. Copies share the playback position, volume and loop setting. To overlap two plays of the same effect, load a separate voice for each. Empty paths and paths containing NUL raise `ArgumentError`. Device, file and playback failures raise `Error`.

#### `Sound` playback controls

| `Sound` member | Behavior |
| --- | --- |
| `void Play()` | Starts or resumes playback. Calling it after the end restarts the track. |
| `void Pause()` | Pauses playback at the current position. |
| `void Stop()` | Stops playback and returns the cursor to the beginning. |
| `void Seek(float seconds)` | Sets the cursor to a finite time from zero to the track duration, inclusive. Other values raise `ArgumentError`. |
| `void SetLooping(bool looping)` | Sets whether playback repeats at the end of the track. |
| `void SetVolume(float volume)` | Sets this voice’s gain. Both master and voice gain must be finite and nonnegative. A value of 1 preserves the original volume. Invalid values raise `ArgumentError`. |
| `bool IsPlaying() const` | Reports whether the voice is playing. |
| `float GetPosition() const`<br>`float GetDuration() const` | Returns the current playback position or the track duration in seconds. |

### Version and error conventions

The headers identify the version you are compiling against. Library exceptions share the `Error` base class, so one handler can report failures from different calls.

[version.hpp](../include/vk_window_lib/version.hpp) · [errors.hpp](../include/vk_window_lib/errors.hpp)

#### `kVersion` and version constants

Use `kVersionString` in an About dialog or a log. For a compile-time check, compare `kVersion` or use the individual version macros in a preprocessor condition.

| Symbol | Meaning |
| --- | --- |
| `kVersionString` | Compile-time `std::string_view` in `major.minor.patch` form. |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | Compile-time integer version components for preprocessor checks. |
| `kVersion` | Compile-time `std::uint32_t` encoded as `major * 10000 + minor * 100 + patch`. |

#### `Error` exception hierarchy

##### Recognize library exceptions

Catch `const vk_window_lib::Error&` for a library failure and read its `what()` message. Standard exceptions such as allocation failures can also propagate. The arrow points from an exception to its direct base.

| Error type and direct base | Description |
| --- | --- |
| `Error` → `std::runtime_error` | Common library exception base. |
| `UsageError` → `Error` | The call violates an API precondition on arguments, state, call order or the calling thread. |
| `ArgumentError` → `UsageError` | General error for invalid argument values or combinations, such as `maximized = true` with `resizable = false`. |
| `StateError` → `UsageError` | The current object or frame state prevents the operation, as when calling `Maximize()` on a non-resizable window. |
| `ThreadError` → `UsageError` | The call must run on the thread that owns the relevant window runtime or graphics device. |

In `Window::Options`, an embedded NUL in `title` raises `ArgumentError`. The same character in `font.path` raises `FontConfigurationError`,
which derives from [`FontUsageError`](#identify-failures-and-recover-from-device-loss). Catch `const vk_window_lib::UsageError&` to handle both.

##### Identify failures and recover from device loss

A call’s description gives the condition that raises each exception. To handle several failures together, catch their common base. The arrow points to the direct base class.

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
| `ImageOpenError` → `ImageError` | The image source could not be opened. |
| `ImageDecodeError` → `ImageError` | Image decoding or conversion failed. |
| `ImageFormatError` → `ImageError` | The image dimensions cannot be represented within the supported range. |
| `VulkanError` → `GraphicsError` | A Vulkan operation failed with a raw result code. |
| `DeviceLostError` → `VulkanError` | Vulkan reported that the graphics device was lost. Its resources can no longer submit work. |

After `DeviceLostError`, destroy the affected windows and create a window with an empty device option. Recreate textures and shaders on the new device and prepare glyphs again on each new canvas.

##### Read diagnostics and native codes

For a log entry, start with the message from `what()`. When tracing a native failure, `WindowError::GetCode()` supplies the GLFW code and `VulkanError::GetResult()` supplies the Vulkan result.

| Interface | Behavior |
| --- | --- |
| `const char* Error::what() const noexcept` | Returns the diagnostic message. It includes cleanup context when available. |
| `WindowError(const std::string& message, int code = 0)` | Constructs an error with an optional raw GLFW code stored as `int`. |
| `int WindowError::GetCode() const noexcept` | Returns the stored GLFW code. Zero means no GLFW result was supplied. |
| `VulkanError(const std::string& message, std::int32_t result)` | Constructs an error with a raw `VkResult` stored as `std::int32_t`. |
| `std::int32_t VulkanError::GetResult() const noexcept` | Returns the stored Vulkan result. `DeviceLostError` exposes the same accessor through inheritance. |
| `DeviceLostError(const std::string& message, std::int32_t result)` | Constructs a device-loss error with the supplied message and Vulkan result. |

The message-only exception classes accept `explicit T(const std::string& message)` and `explicit T(const char* message)`, where `T` is the exception type. `ShaderError` declares only `explicit ShaderError(const std::string& message)`.

## 中文

[English](#english) · 中文

每个 `Window` 都拥有自己的 `Canvas` 和 `Input`。将绘制函数传入 `Canvas::Render`，通过回调收到的 `Frame&` 记录绘制命令。多个窗口可以共用一个 `Application` 来分发事件。接入 C++20 项目时，链接 CMake 目标 `vk_window_lib::vk_window_lib`。

C++ 类型和函数均属于 `vk_window_lib` 命名空间，表中成员签名按所属类型书写。[构建与安装](../README.zh-CN.md#安装与链接)

### 组件树

- [**运行环境与窗口**](#运行环境与窗口)
    - [`Application` 运行环境](#application-运行环境)
        - [对象寿命与线程](#对象寿命与线程)
        - [运行事件循环](#运行事件循环) · `Run`、`PumpEvents`
        - [时钟与显示器](#时钟与显示器) · `Now`、`GetDisplays`
        - [读写剪贴板文字](#读写剪贴板文字) · `GetClipboardText`、`SetClipboardText`
    - [`Window` 原生窗口](#window-原生窗口)
        - [创建与配置窗口](#创建与配置窗口) · `Window::Options`
        - [位置、尺寸与缩放](#位置尺寸与缩放) · `Resize`、`SetLiveResizeCallback`
        - [选择显示器与切换全屏](#选择显示器与切换全屏) · `SetDisplay`、`SetFullscreen`
        - [显示与焦点](#显示与焦点) · `Show`、`Focus`
        - [标题栏与原生背景效果](#标题栏与原生背景效果) · `SetTitlebarRegion`、`SetBackdrop`
        - [请求关闭窗口](#请求关闭窗口) · `RequestClose`
- [**输入**](#输入)
    - [`Input` 事件与光标控制](#input-事件与光标控制) · 通过 `Window::GetInput()` 获取
        - [读取事件队列](#读取事件队列) · `NextEvent`
        - [跟踪触点与手势](#跟踪触点与手势)
        - [即时查询指针](#即时查询指针) · `QueryMousePositionNow`、`QueryHoveredNow`
        - [设置光标形状与模式](#设置光标形状与模式) · `SetCursorShape`、`SetCursorMode`
    - [`Input::Snapshot` 窗口输入快照](#inputsnapshot-窗口输入快照) · 通过 `Input::GetSnapshot()` 获取
        - [键盘与鼠标按键](#键盘与鼠标按键) · `GetState`
        - [指针与滚动](#指针与滚动) · `GetMousePosition`、`GetScrollDelta`
        - [读取已提交文字](#读取已提交文字) · `GetTextInput`
    - [`Application::GamepadSnapshot` 手柄输入](#applicationgamepadsnapshot-手柄输入) · 通过 `Application::GetGamepadSnapshots()` 获取 · `GetState`、`GetAxis`
- [**几何与颜色**](#几何与颜色)
    - [`Point`、`Rect` 与像素坐标](#pointrect-与像素坐标) · `PixelRegion`
    - [`Color` 与调色板](#color-与调色板) · `MakeColor`
    - [`Transform2D` 仿射变换](#transform2d-仿射变换)
    - [`Camera2D` 世界与屏幕坐标](#camera2d-世界与屏幕坐标) · `WorldToScreen`、`ScreenToWorld`
    - [`Rect`、`Circle2D` 与 `Segment2D` 相交判断](#rectcircle2d-与-segment2d-相交判断) · `Contains`、`Intersects`
    - [`CubicBezierPoint` 曲线求值](#cubicbezierpoint-曲线求值)
- [**二维绘制**](#二维绘制)
    - [`Canvas` 帧提交与文字准备](#canvas-帧提交与文字准备) · 通过 `Window::GetCanvas()` 获取
        - [用 `Render` 提交一帧](#用-render-提交一帧)
        - [选择字体与准备字形](#选择字体与准备字形) · `CacheText`
        - [用 `MeasureText` 测量文字](#用-measuretext-测量文字)
        - [读回窗口像素与绘制计数](#读回窗口像素与绘制计数) · `ReadPixels`、`GetStats`
    - [`Frame` 绘制命令](#frame-绘制命令) · 作为 `Canvas::Render` 的回调参数
        - [查询目标尺寸与取消录制](#查询目标尺寸与取消录制) · `GetPixelSize`、`Cancel`
        - [图形、轮廓与贝塞尔曲线](#图形轮廓与贝塞尔曲线) · `DrawRect`、`DrawCubicBezier`
        - [绘制网格与设置混合模式](#绘制网格与设置混合模式) · `DrawMesh2D`、`SetBlendMode`
        - [变换坐标与裁剪绘制区域](#变换坐标与裁剪绘制区域) · `PushTransform`、`PushScissor`
        - [绘制已缓存的文字](#绘制已缓存的文字) · `DrawText`
        - [采样纹理与绘制九宫格](#采样纹理与绘制九宫格) · `DrawTexture`、`DrawNinePatch`
        - [用着色器绘制](#用着色器绘制) · `DrawShader`
        - [在指针位置画圆的示例](#在指针位置画圆的示例)
- [**图像与 GPU 资源**](#图像与-gpu-资源)
    - [`Image` CPU 像素](#image-cpu-像素)
        - [编辑与保存图像](#编辑与保存图像)
        - [用 `Image::LoadTask` 在后台解码图像](#用-imageloadtask-在后台解码图像)
    - [`GraphicsDevice` 共享图形设备](#graphicsdevice-共享图形设备) · 通过 `Window::GetDevice()` 获取
        - [取得与共享设备](#取得与共享设备)
        - [创建纹理与着色器](#创建纹理与着色器) · `CreateTexture`、`CreateShader`、`LoadShader`
        - [资源归属与上传计数](#资源归属与上传计数) · `CanSample`、`GetUploadStats`
    - [`Texture` 像素更新](#texture-像素更新) · `Update`
    - [`RenderTexture` 离屏绘制目标](#rendertexture-离屏绘制目标) · 通过 `GraphicsDevice::CreateRenderTexture` 获取
    - [`TextureView` 与纹理读回](#textureview-与纹理读回) · `ReadPixels`
    - [`Shader` 管线与 GLSL](#shader-管线与-glsl) · 通过 `GraphicsDevice::CreateShader` 获取
- [**音频播放**](#音频播放)
    - [`AudioDevice` 音频加载与混音](#audiodevice-音频加载与混音) · `LoadSound`、`OpenMusic`
    - [`Sound` 播放控制](#sound-播放控制) · `Play`、`Seek`
- [**版本与错误约定**](#版本与错误约定)
    - [`kVersion` 与版本常量](#kversion-与版本常量)
    - [`Error` 异常体系](#error-异常体系)
        - [识别库异常](#识别库异常)
        - [区分故障与处理设备丢失](#区分故障与处理设备丢失)
        - [读取诊断与原生错误码](#读取诊断与原生错误码) · `GetCode`、`GetResult`

### 运行环境与窗口

[application.hpp](../include/vk_window_lib/application.hpp) · [window.hpp](../include/vk_window_lib/window.hpp)

#### `Application` 运行环境

所有窗口共享的手柄输入也由 `Application` 发布。[`GetGamepadSnapshots()`](#applicationgamepadsnapshot-手柄输入)

##### 对象寿命与线程

`Application` 和 `Window` 各自持有原生运行环境的引用。创建第一个对象时初始化环境，最后一个对象销毁时释放。单独创建一个窗口也能启动运行环境。

这两种对象都在主线程上创建、使用和销毁，并且都禁止复制和移动。如果原生回调触发了关闭请求，要等事件分发返回后再销毁窗口。

| 对象关系 | 说明 |
| --- | --- |
| `Application` / `Window` | 两者都持有共享原生运行环境。`Window` 可以独立取得该环境。`Application::PumpEvents()` 处理所有已注册窗口的事件并发布输入快照。最后一个持有者释放后，运行环境关闭。 |
| `Window` → `Canvas`, `Input` | 窗口拥有这两个对象，`GetCanvas()` 和 `GetInput()` 返回的引用随窗口销毁而失效。每个窗口分别持有事件队列、绘制目标和默认字体的字形缓存。 |
| `Canvas::Render` → `Frame&` | 回调在一次录制期间借用该帧，所属窗口和画布的寿命覆盖整个回调。 |
| `Window` → `GraphicsDevice` → GPU 资源 | 上传纹理、渲染纹理、采样视图、着色器和字体句柄都持有创建设备，可通过 `GetDevice()` 取得。将设备传入另一窗口的选项，即可跨窗口复用这些资源。 |
| `Image::LoadTask` → `Image` | 后台解码只需持有文件路径。取出 CPU 像素后，可独立选择设备上传。 |

| `Application` 成员 | 调用说明 |
| --- | --- |
| `Application()` | 在主线程取得运行环境，必要时初始化。 |
| `~Application()` | 释放运行环境引用。在其他线程或原生事件分发期间销毁会终止进程。 |

macOS 默认直接链接 MoltenVK。配置时设置 `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` 可改用 Vulkan 加载器，此时运行环境须安装 MoltenVK ICD。Windows 使用 Vulkan 加载器及已安装的显卡驱动。[构建依赖](../README.zh-CN.md#运行生命游戏)

##### 运行事件循环

`Application::Run` 先为所有窗口发布输入，再执行帧回调。回调返回 `false` 时循环结束。手写主循环时，每轮调用一次 `PumpEvents()`。没有窗口时，由调用方决定何时退出。

| `Application` 成员 | 调用说明 |
| --- | --- |
| `void Run(const std::function<bool()>& frame)` | 每次 `PumpEvents()` 返回后，在主线程调用帧回调。由回调决定何时返回 false 结束循环。空回调会抛出 `ArgumentError`。所有窗口共用一次帧回调。绘制、跳过重绘或提交另一个窗口后，仍可读取同一份输入快照，直到下一次 `PumpEvents()`。 |
| `void PumpEvents()` | 处理原生事件，发布所有窗口的输入快照并同步绘制尺寸。回调异常在快照发布后重新抛出。在原生事件分发或 `Render` 回调中再次分发会抛出 `StateError`。 |
| `void WaitEvents() const` | 阻塞等待原生事件。在事件分发之外调用，之后由 `PumpEvents()` 发布快照。 |
| `void WaitEvents(double seconds) const` | 带超时的等待，快照发布时机相同。超时以秒计，须为有限正数。 |
| `static void Wake() noexcept` | 静态方法，向仍在运行的事件循环发送唤醒事件，可从工作线程调用且不抛异常。 |

在绘制回调之间分发或等待事件。在 `Render` 回调内进行这两项操作都会抛出 `StateError`，即使刚调用过 `frame.Cancel()`。等待期间原生事件可以进入队列，随后再分发一次才会发布下一份输入快照。

##### 时钟与显示器

运行环境初始化后，两次 `Now()` 之差表示经过的秒数。用 `application.GetPrimaryDisplay()` 取得主显示器的可用区域、缩放和模式信息。

| `Application` 成员 | 调用说明 |
| --- | --- |
| `static double Now()` | 静态查询已初始化运行环境的时钟，单位为秒，适合测量时间间隔。 |
| `std::optional<Application::Display> GetPrimaryDisplay() const` | 与 `GetDisplays()` 共用数据源，返回首个显示器。列表为空时返回 `nullopt`，刷新率未知时 `refresh_rate` 为 `nullopt`。原生查询失败抛 `WindowError`。 |
| `std::vector<Application::Display> Application::GetDisplays() const` | 返回独立的显示器列表，主显示器排在首位。每个 `Display` 包含 UTF-8 名称 `name`、以桌面逻辑点表示的完整区域 `bounds` 和可用区域 `work_area`、两轴缩放比 `scale`，以及以赫兹表示的刷新率 `refresh_rate`（未知时为空可选值）。 |

##### 读写剪贴板文字

处理粘贴命令时，在主线程通过 `Application` 读取剪贴板。空字符串表示剪贴板提供的文字长度为零。剪贴板没有文字时则得到空可选值。

| `Application` 成员 | 调用说明 |
| --- | --- |
| `std::optional<std::string> GetClipboardText() const` | 剪贴板有文字时返回一份独立的 UTF-8 字符串。 |
| `void SetClipboardText(std::string_view text) const` | 将 UTF-8 文字写入系统剪贴板。编码无效或包含 NUL 时抛出 `ArgumentError`。 |

原生剪贴板操作失败时抛出 `WindowError`。

#### `Window` 原生窗口

每个窗口拥有自己的画布与输入对象，图形设备可以跨窗口共享。[`GetCanvas()`](#canvas-帧提交与文字准备) · [`GetInput()`](#input-事件与光标控制) · [`GetDevice()`](#取得与共享设备)

##### 创建与配置窗口

直接构造 `Window` 即可使用默认设置。需要指定初始尺寸、标题或样式时，给构造函数传入 `Window::Options`。窗口拥有自己的 `Canvas` 和 `Input`，从窗口借用的引用只在该窗口存活期间有效。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `Window()` | 使用默认 `Options` 创建窗口。 |
| `explicit Window(const Options& options)` | 验证选项并创建原生窗口和绘制资源。无效选项抛出 `UsageError` 的派生异常。 |
| `~Window()` | 先释放绘制资源，再销毁原生窗口。在自身绘制回调中、原生分发期间或其他线程销毁会终止进程。 |
| `Canvas& GetCanvas() noexcept`<br>`const Canvas& GetCanvas() const noexcept` | 借用窗口的绘制接口。const 重载返回 `const Canvas&`。 |
| `Input& GetInput() noexcept`<br>`const Input& GetInput() const noexcept` | 借用窗口的输入接口。const 重载返回 `const Input&`。 |
| `GraphicsDevice GetDevice() const` | 返回共享的图形设备句柄。该设备管理此窗口使用的 GPU 资源。 |
| `void* GetNativeHandle() const` | 以 `void*` 返回借用的原生句柄，macOS 为 `NSWindow*`，Windows 为 `HWND`，其有效期受窗口生命周期限制。 |
| `Color GetDefaultBackground() const` | 返回下一帧未指定背景色时将使用的窗口清屏色。 |

**创建窗口时的 `Window::Options`**

首帧呈现前，普通窗口显示原生系统背景色。设置 `transparent = true` 时，原生背景为透明。

Windows 标题栏和默认背景跟随应用颜色模式。深色模式使用 `#202020`，浅色模式、高对比度或无法读取设置时使用 `COLOR_WINDOW`。主题变化会请求重绘。单帧显式指定的背景色优先。

要创建纯透明叠加窗口，设置 `transparent = true`，背景材质保留默认值 `None`。在 Windows 上，Vulkan 绘制画布，通过 `VK_KHR_external_memory_win32` 和 `VK_KHR_win32_keyed_mutex` 与同一显卡上的 Direct3D 11 共享 GPU 纹理。DirectComposition 按预乘 alpha 将 DXGI 交换链中的画面与桌面合成。即使 Vulkan 窗口表面只报告 `OPAQUE`，也可以使用这条路径。

如果创建窗口时无法使用原生合成，库会回退到 Vulkan 窗口表面。此时透明窗口要求表面支持 `PRE_MULTIPLIED` 或 `INHERIT`。缺少透明呈现能力时，会在创建窗口或获取绘制帧时抛出 `SurfaceError`。

| 字段与默认值 | 说明 |
| --- | --- |
| `int width = 800`, `int height = 450` | 初始内容区尺寸，以逻辑点计。两者都须为正数且满足 `size_limits`。 |
| `std::string title = "VK Window Lib Demo"` | 初始系统标题，不得包含 NUL。 |
| `std::optional<Point> position = std::nullopt` | 可选的内容区左上角屏幕逻辑坐标。设置时分量须有限且可用整数表示，并向零截断。空值由系统决定位置。 |
| `SizeLimits size_limits{}` | 交互式和程序化调整尺寸时的限制。 |
| `bool resizable = true` | 允许从窗口边缘拖动调整尺寸。 |
| `bool allow_fullscreen = true` | 允许通过程序及支持该操作的系统窗口按钮进入全屏。 |
| `bool mouse_passthrough = false` | 启用后，指针输入传给下方窗口。 |
| `bool visible = true` | 资源和样式就绪后显示窗口。 |
| `bool focus_on_show = true` | 初次显示时激活窗口。 |
| `bool floating = false` | 启用后，窗口位于普通窗口上方。 |
| `bool maximized = false` | 启用后以最大化状态启动，要求 `resizable` 为 true。 |
| `bool decorated = true` | 启用系统标题栏与边框。 |
| `bool title_visible = true` | 在有系统装饰的窗口上显示标题文字。 |
| `bool titlebar_transparent = false` | 使有系统装饰的窗口使用透明的标题栏背景。 |
| `bool window_controls_visible = true` | 在有系统装饰的窗口中显示系统窗口按钮。 |
| `bool full_size_content = false` | 将内容延伸到标题栏。要求 `decorated = true`。 |
| `Rect titlebar_region{}` | 自定义标题栏的初始命中区域，使用内容区坐标。坐标及边界须有限。任一边长为零时禁用，为负时抛出 `ArgumentError`。 |
| `bool shadow = true` | 启用系统窗口外阴影。 |
| `bool transparent = false` | 允许透过帧缓冲中的透明像素看到内容区后方。 |
| `Backdrop backdrop{}` | 初始原生背景配置，默认材质为 `None`。使用其他材质须显式设置 `transparent = true`，否则构造函数抛出 `ArgumentError`。 |
| `bool vsync = true` | DirectComposition 在启用时使用 DXGI 同步间隔 1，关闭时使用 0。Vulkan 窗口表面在启用时使用 FIFO，关闭时优先使用即时呈现，必要时回退到 FIFO。 |
| `Canvas::Font font{}` | 本窗口的字体设置。路径留空时使用系统界面字体。字体字段及默认值列在选项表之后。 |
| `GraphicsDevice device{}` | 显式指定的共享设备。空句柄由运行环境复用可用设备或创建新设备。 |
| `std::size_t event_queue_capacity = 4096` | 此窗口可保存的待处理事件上限，须为正数，默认容纳 4096 条。 |

设置 `Window::Options::font` 时，可查阅字体字段与字形准备规则。[字体配置与字形缓存](#选择字体与准备字形)

##### 位置、尺寸与缩放

`Move` 设置内容区左上角在屏幕上的位置，`Resize` 按逻辑点设置内容区宽高。要取得物理像素尺寸，调用 `GetFramebufferSize()`。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void Move(int x, int y)` | 在窗口模式下将内容区左上角移动到指定的整数屏幕逻辑坐标。 |
| `void Move(Point position)` | 使用整数范围内的有限屏幕逻辑坐标移动窗口，与 `Options::position` 一样向零截断。 |
| `Point GetPosition() const` | 返回内容区左上角的屏幕逻辑坐标。 |
| `void Resize(int width, int height)` | 在画布空闲且处于窗口模式时设置内容区逻辑尺寸。两个参数都须为正并满足当前限制。 |
| `void Resize(Size size)` | 将整数范围内的有限逻辑尺寸向零截断，再按同一规则检查结果为正数且符合尺寸限制。 |
| `Size GetSize() const` | 返回当前内容区逻辑尺寸。 |
| `PixelSize GetFramebufferSize() const` | 返回原生帧缓冲的物理像素尺寸。 |
| `float GetDisplayScale() const` | 返回当前将逻辑点转换成物理像素的原生缩放比。 |
| `void SetResizable(bool enabled)` | 在画布空闲且处于窗口模式时，设置能否拖动边缘调整尺寸。禁用时先还原已最大化的窗口。 |
| `bool IsResizable() const` | 返回是否可以拖动边缘调整窗口尺寸。 |
| `void SetSizeLimits(const SizeLimits& limits)` | 在画布空闲时验证并应用 `SizeLimits`。窗口模式下同时将当前尺寸约束到新范围内。 |
| `SizeLimits GetSizeLimits() const` | 返回当前配置的逻辑尺寸限制。 |
| `void SetLiveResizeCallback(std::function<void()> callback)` | 设置原生窗口交互式调整尺寸时同步执行的回调。传空函数可清除。在回调内用 `canvas.Render(draw)` 按新尺寸绘制。离开调整尺寸回调的异常由 `Application::PumpEvents()` 报告。替换正在运行的回调会影响后续事件。 |

在 Windows 上，客户区的缩放比为当前窗口 DPI 除以 96。例如，150% 缩放下的 800 个逻辑点对应 1200 个帧缓冲像素。整个虚拟桌面的屏幕坐标统一使用主显示器的缩放比，使 `Move`、`GetPosition` 和窗口移动通知采用连续的坐标系。Win32 窗口最大化后仍处于窗口模式，调用 `SetFullscreen(true)` 可进入全屏。

**`Window::SizeLimits`**

| 字段 | 说明 |
| --- | --- |
| `std::optional<Extent> minimum` | 可选的最小内容区尺寸，宽和高以整数逻辑点为单位。 |
| `std::optional<Extent> maximum` | 可选的最大内容区尺寸，单位相同。 |

每个可选的 `Window::SizeLimits::Extent` 都同时给出以逻辑点计的正整数宽和高。若同时设置上下限，最大宽和高须分别大于等于对应的最小值。无效限制抛出 `ArgumentError`。

例如，`window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});` 同时设置上下限，传入 `{}` 可清除两项限制。

##### 选择显示器与切换全屏

要让窗口在指定显示器上全屏，先从 `application.GetDisplays()` 返回的列表中选一个索引，在窗口模式下调用 `window.SetDisplay(index)`，再调用 `window.SetFullscreen(true)`。接入或断开显示器后，重新取得列表。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `std::size_t Window::GetDisplayIndex() const` | 返回与窗口内容区重叠面积最大的显示器索引。面积相同时取列表中靠前的一项。窗口完全位于所有显示器之外时取主显示器。列表为空时抛出 `WindowError`。 |
| `void Window::SetDisplay(std::size_t index)` | 在画布空闲且处于窗口模式时，将窗口居中到所选显示器的可用区域。最小化的窗口会恢复，最大化的窗口会保留最大化状态。索引越界抛出 `ArgumentError`。 |
| `void Window::SetFullscreen(bool enabled)` | 在画布空闲时，让窗口在当前显示器上全屏或回到窗口模式。`Options::allow_fullscreen` 为 false 时请求进入全屏会抛出 `StateError`。 |
| `bool Window::IsFullscreen() const` | 查询窗口是否处于系统全屏模式。 |

Windows 使用当前显示模式，退出全屏时恢复窗口原先的位置和状态。macOS 通过系统动画切换到全屏空间。继续分发事件并用 `IsFullscreen()` 确认切换结果，再发起下一次切换、移动窗口或调整尺寸。

##### 显示与焦点

显示一个工具窗口但不想抢走键盘焦点时，可以调用 `ShowWithoutActivating()`。之后需要让这个窗口接收键盘输入，再调用 `Focus()`。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void Show()` | 在画布空闲时显示窗口并请求焦点。最小化窗口会先恢复。 |
| `void ShowWithoutActivating()` | 在画布空闲时显示窗口，不请求焦点。 |
| `void Hide()` | 在画布空闲时隐藏窗口。 |
| `bool IsVisible() const` | 返回窗口是否已显示。 |
| `void Focus()` | 为可见窗口请求焦点。窗口隐藏时抛出 `StateError`。 |
| `bool IsFocused() const` | 返回窗口是否具有键盘焦点。 |
| `void RequestAttention()` | 向系统请求一次注意力提示。 |
| `void Minimize()` | 在画布空闲时最小化窗口。 |
| `bool IsMinimized() const` | 返回窗口是否最小化。 |
| `void Maximize()` | 在画布空闲时最大化处于窗口模式且可调整尺寸的窗口。 |
| `bool IsMaximized() const` | 返回窗口是否最大化。 |
| `void Restore()` | 在画布空闲时将窗口从最小化或最大化状态恢复。处于普通状态的隐藏窗口会保持隐藏。 |
| `void SetFloating(bool enabled)` | 在普通和浮动窗口层级间切换。 |
| `bool IsFloating() const` | 返回窗口是否位于浮动层级。 |
| `void SetMousePassthrough(bool enabled)` | 设置指针输入是否传给下方窗口。 |
| `bool IsMousePassthrough() const` | 返回指针输入是否穿透窗口。 |

##### 标题栏与原生背景效果

自绘标题栏时，把内容区中可拖动的矩形传给 `SetTitlebarRegion`。系统会处理这个区域内的窗口拖动和标题栏双击。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void SetTitle(std::string_view title)` | 复制并设置系统标题。包含 NUL 时抛出 `ArgumentError`。 |
| `void SetTitlebarRegion(Rect region)` | 设置自定义标题栏命中区，使用内容区逻辑坐标，用于原生拖动与标题栏双击操作。任一边长为零时禁用。边长为负或边界不是有限数时抛出 `ArgumentError`。 |
| `Rect GetTitlebarRegion() const` | 返回当前自定义标题栏命中区域。 |

创建窗口时设置 `transparent = true`，内容后方才能显示原生材质。初始效果由 `Window::Options::backdrop` 指定，窗口创建后可调用以下接口修改。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void SetBackdrop(const Backdrop& options)` | 在画布空闲时更换原生背景效果。非 `None` 材质要求窗口创建时已启用透明帧缓冲。原生效果创建失败时保留原效果。 |
| `Backdrop GetBackdrop() const` | 返回当前请求的背景配置。 |
| `BackdropSupport GetBackdropSupport() const` | 返回所选原生效果 `effect`，以及其余七个背景参数各自的支持标志。 |

**`Window::Backdrop`**

| 字段与默认值 | 说明 |
| --- | --- |
| `Material material = Material::None` | 选择原生效果。 |
| `bool within_window = false` | 对 AppKit 视觉效果材质，true 在窗口内合成，false 在窗口背后合成。 |
| `State state = State::FollowsWindowActiveState` | 选择 AppKit 视觉效果材质的激活外观。 |
| `bool emphasized = false` | 为 AppKit 视觉效果材质启用强调外观。 |
| `float corner_radius = 0.0f` | 以逻辑点计的有限非负遮罩半径。零表示保持直角。原生效果最多应用 1024 个逻辑点，`GetBackdrop()` 返回请求的半径。 |
| `bool clear_glass = false` | 在支持 Liquid Glass 时使用更清透的样式。 |
| `std::optional<Color> tint = std::nullopt` | 可选的 Liquid Glass 着色，使用分量有限的 `Color`。 |
| `bool interactive = false` | 用支持该接口的 SDK 构建后，在 macOS 27 及更新版本上启用 Liquid Glass 交互反馈。 |

**`Window::Backdrop::Material`**

在 Windows 11 build 22621 及更新版本上，`Glass`、`Menu`、`Popover` 和 `ToolTip` 映射到 DWM 的 Desktop Acrylic，其余启用的材质映射到 Mica。激活状态、遮罩形状、色调和交互由 DWM 管理。DWM 无法应用背景时抛出 `WindowError` 并保留之前的请求。

`BackdropSupport::Effect` 取值为 `None`、`VisualEffect`、`LiquidGlass`、`Mica` 或 `DesktopAcrylic`。Windows 上 `within_window`、`state`、`emphasized`、`corner_radius`、`clear_glass`、`tint` 和 `interactive` 的支持标志均为假。系统仍可因辅助功能或电源设置关闭效果。macOS 根据实际选用的 AppKit 实现和 SDK 可用性返回标志。

| 材质 | 说明 |
| --- | --- |
| `None` | 关闭背景效果。 |
| `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | 分别使用系统标题栏、选区、菜单、弹出框和侧栏材质。 |
| `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | 分别使用系统页眉或页脚、附属面板、窗口背景和 HUD 材质。 |
| `FullScreenUI`, `ToolTip`, `ContentBackground` | 分别使用系统全屏界面、工具提示和内容区材质。 |
| `UnderWindowBackground`, `UnderPageBackground` | 分别使用系统窗口背景下方和文档页面下方的材质。 |
| `Glass` | 在 macOS 上，用支持该接口的 SDK 构建后，26 及更新版本使用 `NSGlassEffectView`。其他 macOS 配置使用 `UnderWindowBackground`。 |
| `Count` | 枚举范围标记，传入时抛出 `ArgumentError`。 |

**`Window::Backdrop::State`**

| 状态 | 说明 |
| --- | --- |
| `FollowsWindowActiveState` | 跟随窗口激活状态。 |
| `Active` | 强制使用激活外观。 |
| `Inactive` | 强制使用未激活外观。 |
| `Count` | 枚举范围标记，传入时抛出 `ArgumentError`。 |

##### 请求关闭窗口

在目标窗口的队列中处理 `CloseRequested`。关闭按钮只针对一个窗口，macOS 的“退出”（⌘Q）会向每个已打开的窗口请求关闭。由应用决定关闭哪些窗口以及是否结束循环。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void RequestClose()` | 请求关闭窗口并唤醒事件循环。若队尾已经是 `CloseRequested`，该事件代表这两次请求。调用方决定是否隐藏或销毁窗口。 |

### 输入

每个窗口都有事件队列和输入快照。处理点击、按键或关闭请求时，队列保留它们的先后顺序。要知道本轮循环中哪些键正按着，则可以直接查快照。

[application.hpp](../include/vk_window_lib/application.hpp) · [input.hpp](../include/vk_window_lib/input.hpp)

#### `Input` 事件与光标控制

`Input` 从 `Window::GetInput()` 借用，不可复制或移动。原生回调会在 `Application::PumpEvents()`、`WaitEvents()` 或窗口操作期间将通知加入队列。`PumpEvents()` 为各窗口发布键盘、鼠标键、文字、指针相对位移和滚动快照。读取队列不消耗快照。

##### 读取事件队列

| `Input` 成员 | 调用说明 |
| --- | --- |
| `std::optional<Event> NextEvent()` | 取出并返回下一条事件，队列为空时返回空值。 |
| `bool NextEvent(Event& event)` | 取出下一条事件并写入输出参数。队列为空时返回 false，输出保持原值。 |
| `std::size_t GetDroppedEventCount() const noexcept` | 返回累计溢出丢弃数。队列已满时通常淘汰最旧事件。若队首是 `CloseRequested`，则丢弃新事件。相邻的移动和尺寸更新可能合并。连续的 `Refresh` 只保留一条，连续的 `CloseRequested` 也只保留一条。事件合并不增加溢出计数。 |

`Input::Event::type` 决定应读取哪些字段。默认构造的 `Input::Event` 类型为 `None`。

| 数据 | 字段与默认值 |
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

| 类型 | 说明 |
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

##### 跟踪触点与手势

从 `TouchBegan` 到 `TouchEnded` 或 `TouchCancelled`，用 `(event.touch.surface, event.touch.id)` 跟踪同一个触点。窗口失焦会取消仍然活跃的触点。只生成指针或滚动事件的硬件，以及系统保留的手势，可能不产生触点事件。

| `Input::TouchSurface` | `event.touch.position` 的含义 |
| --- | --- |
| `Screen` | Windows 触摸屏上的位置，以窗口内容区左上角为原点，单位为逻辑点。 |
| `Trackpad` | 触控板上的间接触点位置，以触控板左上角为原点，两轴均归一化到 [0, 1]。 |

收到 `Magnify` 时，将当前缩放倍数乘以 `1 + event.gesture_delta`。要让 `Camera2D` 随手势旋转，从 `rotation_degrees` 中减去 `Rotate` 事件报告的逆时针角度增量。两种手势的锚点都在 `event.position` 中，以窗口逻辑点表示。Windows 触摸屏手势以两个活跃屏幕触点的中点为锚点。触控板手势以指针位置为锚点。

Windows 精确式触控板接口可用时，窗口会注册原生双指输入。手势识别器可报告精确滚动、缩放和旋转。触点位置需要设备提供边界，系统保留的手势可能不可用。原生处理不可用时，兼容滚轮消息（包括小数步数）仍计入 `wheel_steps`。

##### 即时查询指针

在主线程上，这两个调用直接读取系统当前的指针状态，原生窗口交互式调整尺寸的回调中也可以使用。[读取本轮事件分发的指针状态](#指针与滚动)

| `Input` 成员 | 调用说明 |
| --- | --- |
| `Point QueryMousePositionNow() const` | 读取指针当前位置，以内容区左上角为原点，单位为逻辑点。 |
| `bool QueryHoveredNow() const` | 查询此刻指针是否悬停在内容区。 |

##### 设置光标形状与模式

调用 `SetCursorShape` 可在文字编辑区显示文本光标，或在分隔条上显示调整尺寸光标。需要不受窗口边界限制的相对移动时，将模式设为 `Locked`，然后在每轮循环读取 `input.GetSnapshot().GetMouseDelta()`。

| `Input` 成员 | 调用说明 |
| --- | --- |
| `void SetCursorShape(CursorShape shape)` | 选择标准系统光标。系统无法提供指定形状时抛出 `WindowError`。 |
| `void SetCursorMode(CursorMode mode)` | `Normal` 显示系统光标。`Hidden` 在窗口上方隐藏光标。`Locked` 在窗口获得焦点时隐藏并捕获光标。 |
| `CursorMode GetCursorMode() const` | 返回当前选定的模式。 |
| `bool IsRawMouseMotionSupported() const` | 查询锁定模式能否使用未经加速的指针移动，平台支持时库会自动启用。 |
| `bool IsMouseButtonSupported(MouseButton button) const` | 查询后端按键支持情况。Windows 支持左、右、中键以及 Button4、Button5。 |
| `bool IsTrackpadInputSupported() const` | 查询当前窗口是否成功安装原生触控板监听器。设备是否已连接需另行判断。 |

`Input::CursorShape` 接受 `Arrow`、`Text`、`Crosshair`、`Hand`、`ResizeHorizontal`、`ResizeVertical`、`ResizeNWSE`、`ResizeNESW`、`ResizeAll` 和 `NotAllowed`。形状或模式无效时抛出 `ArgumentError`。

#### `Input::Snapshot` 窗口输入快照

| `Input` 成员 | 调用说明 |
| --- | --- |
| `const Input::Snapshot& Input::GetSnapshot() const` | 在主线程借用上一次发布的快照，复制后独立拥有包括文字在内的状态。首次分发前各项取默认值。 |

##### 键盘与鼠标按键

快捷键读 `input.GetSnapshot().GetState(key).pressed`，连续移动读 `.down`。鼠标按键使用同一个 `GetState`。

| 类型 | 说明 |
| --- | --- |
| `Input::Key` | 按标准美式键盘布局命名的物理键位，涵盖 A–Z、`Zero` 至 `Nine`、F1–F12、导航、编辑、标点、锁定键、系统键、数字小键盘及区分左右的修饰键。用于快捷键和状态查询。字符输入用已提交文本。`Count` 是范围标记。 |
| `Input::MouseButton` | 支持 `Left`、`Right`、`Middle` 和 `Button4` 至 `Button8`。`Count` 是范围标记。 |
| `ButtonState` | `down` 表示发布快照时是否按住。`pressed` 和 `released` 表示从上次发布后发生过按下或释放，两者可以在同一个快照中同时为真。三项默认均为 false。 |

`Input::Key::None` 和 `Input::MouseButton::None` 表示事件没有对应按键。将 `None` 或 `Count` 传给状态查询会抛出 `ArgumentError`。

| `Input::Snapshot` 成员 | 调用说明 |
| --- | --- |
| `ButtonState Input::Snapshot::GetState(Input::Key key) const` | 读取物理键的按住状态及按下、释放标记。 |
| `ButtonState Input::Snapshot::GetState(Input::MouseButton button) const` | 读取鼠标键的相同标记。 |

| 按键组 | 标识符 |
| --- | --- |
| 字母 | `A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `I`, `J`, `K`, `L`, `M`, `N`, `O`, `P`, `Q`, `R`, `S`, `T`, `U`, `V`, `W`, `X`, `Y`, `Z` |
| 数字 | `Zero`, `One`, `Two`, `Three`, `Four`, `Five`, `Six`, `Seven`, `Eight`, `Nine` |
| 功能键 | `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12` |
| 控制与导航 | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| 修饰键 | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| 锁定与系统键 | `CapsLock`、`ScrollLock`、`NumLock`、`PrintScreen`、`Pause`、`Menu` |
| 数字小键盘 | `Keypad0` 至 `Keypad9`、`KeypadDecimal`、`KeypadDivide`、`KeypadMultiply`、`KeypadSubtract`、`KeypadAdd`、`KeypadEnter`、`KeypadEqual` |
| 标点 | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

##### 指针与滚动

点击命中用 `event.position`。每轮分发后的指针位置、悬停、显示缩放和增量都从同一次 `input.GetSnapshot()` 读取，指针位置以内容区左上角为原点，单位为逻辑点。[即时查询指针](#即时查询指针)

| `Input::Snapshot` 成员 | 调用说明 |
| --- | --- |
| `bool IsHovered() const noexcept` | 发布时指针是否位于内容区内。 |
| `Point GetMousePosition() const noexcept` | 发布时的指针逻辑坐标，可以位于内容区之外。 |
| `Point GetMousePixelPosition() const noexcept` | 用同次发布的显示缩放换算指针的物理像素坐标，可带小数。 |
| `float GetDisplayScale() const noexcept` | 与该指针位置一起采集的显示缩放比。 |
| `Point GetMouseDelta() const noexcept` | 返回最近一次 `PumpEvents()` 快照内累计的相对指针位移，单位为客户区逻辑点。 |
| `ScrollDelta GetScrollDelta() const noexcept` | 每次快照分别累计两个方向的 `precise_points`（精确滚动的逻辑点）和 `wheel_steps`（普通滚轮步数）。下一次快照从零开始累计。需要到达顺序时读取各条 `Scroll` 事件。 |

`Input::ScrollDelta` 的 `precise_points` 和 `wheel_steps` 均为 `Point`，分别累计两种单位的滚动量。按到达顺序读取单次增量时使用队列中的 `Scroll` 事件。

##### 读取已提交文字

读取文本框输入时，用 `input.GetSnapshot().GetTextInput()` 取得本轮已提交的 UTF-8 文字，包括用户通过输入法确认的字符。文本框可以跨迭代保存一个 `std::string value`，在帧回调里调用 `value.append(window.GetInput().GetSnapshot().GetTextInput());` 追加内容。

| `Input::Snapshot` 成员 | 调用说明 |
| --- | --- |
| `std::string_view GetTextInput() const noexcept` | 借用最近一次快照中已提交的 UTF-8 文本，包含重复输入。`size()` 以字节计。需要保留时，在下次 `PumpEvents()` 或窗口销毁前复制或追加到自己的字符串。单条 `TextInput` 事件仍携带一个 `char32_t` 码点。 |

在处理按键和点击的 `NextEvent()` 循环里，遇到 `Input::Event::Type::TextInput` 时读取 `event->codepoint`。同一份已提交的文字可以从事件或快照取得。向文本框追加时选取一个来源，即可避免重复插入。

#### `Application::GamepadSnapshot` 手柄输入

每次 `PumpEvents()` 为整个运行环境采集一次已映射的手柄。若原生采集失败，由 `PumpEvents()` 报告错误，上次成功发布的手柄列表仍可读取。`app.GetGamepadSnapshots()` 借用该列表，直到下一次分发或运行环境销毁。每项包含槽位 `id`、映射名称 `name`、`buttons` 和 `axes`，需要保留时可复制。首次连接时只发布按住状态，两个边沿标记为 false。断线重连后重新建立基线。两次采样之间发生并结束的极短按压可能无法捕获。

| 成员 | 调用说明 |
| --- | --- |
| `std::span<const Application::GamepadSnapshot> Application::GetGamepadSnapshots() const` | 在主线程取得已发布的列表。首次分发前或本轮未采集到已映射设备时返回空列表。 |
| `ButtonState Application::GamepadSnapshot::GetState(GamepadButton button) const` | 读取与轴值同次采集的按住状态及两个边沿标记。 |
| `bool Application::GamepadSnapshot::IsButtonMapped(GamepadButton button) const` | 查询当前映射是否提供该按键。Windows 内置 XInput 映射没有 Guide 键。 |
| `float Application::GamepadSnapshot::GetAxis(GamepadAxis axis) const` | 返回 [−1, 1] 范围内的轴值。扳机完全松开时为 −1。 |

`Application::GamepadButton` 包含 `A`、`B`、`X`、`Y`、`LeftBumper`、`RightBumper`、`Back`、`Start`、`Guide`、`LeftThumb`、`RightThumb`、`DpadUp`、`DpadRight`、`DpadDown` 和 `DpadLeft`。`Application::GamepadAxis` 包含 `LeftX`、`LeftY`、`RightX`、`RightY`、`LeftTrigger` 和 `RightTrigger`。向对应查询传入 `Count` 或其他无效值会抛出 `ArgumentError`。

### 几何与颜色

点、矩形、颜色和变换都可以在打开窗口之前准备好。例如，布局时用一个矩形指定按钮的范围，处理输入时可以用同一个矩形判断点击是否命中。

[types.hpp](../include/vk_window_lib/types.hpp) · [color_palette.hpp](../include/vk_window_lib/color_palette.hpp) · [scene2d.hpp](../include/vk_window_lib/scene2d.hpp)

#### `Point`、`Rect` 与像素坐标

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

| `Point` 成员 | 调用说明 |
| --- | --- |
| `Point()` | 构造原点 `(0, 0)`。 |
| `Point(float x, float y)` | 使用给定值设置两个坐标。 |
| `Point operator+(Point o) const` | 返回逐分量相加的结果。 |

| `Rect` 成员 | 调用说明 |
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

#### `Color` 与调色板

填色时可以直接传入 `color_blue` 等命名颜色。需要自己设定透明度时，`MakeColor(0.0f, 0.0f, 1.0f, 0.5f)` 表示半透明的蓝色。

| 类型或函数 | 调用说明 |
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

#### `Transform2D` 仿射变换

`Transform2D` 默认为单位变换。`m00`、`m01`、`m10`、`m11` 构成线性矩阵，`tx`、`ty` 为平移。对列向量的作用为 `(m00*x + m01*y + tx, m10*x + m11*y + ty)`。

组合变换时，`translation * scale` 会先缩放点，再平移。已知从局部坐标到画布坐标的变换时，用它的逆变换就能把画布上的点映回局部坐标。

| `Transform2D` 成员 | 调用说明 |
| --- | --- |
| `static Transform2D Translation(float x, float y)` | 构造分别沿 X、Y 轴平移的矩阵。 |
| `static Transform2D Rotation(float degrees)` | 围绕原点旋转，单位为度。Y 向下时，正角度为顺时针。 |
| `static Transform2D Scale(float x, float y)` | 分别缩放两个轴。零值使矩阵不可逆，负值使对应轴翻转。 |
| `Point ToTransformed(Point point) const` | 对点应用变换。结果无法用有限浮点数表示时抛出 `UsageError`。 |
| `Transform2D operator*(const Transform2D& other) const` | 组合变换，先对点应用右操作数。乘积无法用有限浮点数表示时抛出 `UsageError`。 |
| `bool TryInvert(Transform2D& inverse) const noexcept` | 逆矩阵可表示为有限浮点数时，写入 `inverse` 并返回 true。失败时返回 false，保留原输出值。 |
| `bool IsIdentity() const noexcept` | 对六个分量逐一做精确比较。 |

#### `Camera2D` 世界与屏幕坐标

将想要观察的世界坐标设为 `Camera2D::target`，将它在画布上的位置设为 `offset`。两者默认为原点。`rotation_degrees` 默认为零，正角度表示顺时针旋转。`zoom` 默认为一，须为有限正数。

| `Camera2D` 成员 | 调用说明 |
| --- | --- |
| `Transform2D GetTransform() const` | 返回从世界坐标到画布坐标的变换。绘制场景前将它传给 `Frame::PushTransform`，绘制完成后调用 `PopTransform`。 |
| `Point WorldToScreen(Point world) const` | 将世界坐标转换为画布逻辑点。 |
| `Point ScreenToWorld(Point screen) const` | 将 `Input::Snapshot::GetMousePosition()` 等返回的画布位置转换为世界坐标。逆变换无法表示时抛出 `ArgumentError`。 |

#### `Rect`、`Circle2D` 与 `Segment2D` 相交判断

参与判断的图形使用同一坐标系。`Circle2D` 用 `Point center` 和 `float radius` 表示圆，`Segment2D` 用 `Point start` 和 `end` 表示线段的两个端点。坐标须有限，圆半径和矩形宽高须非负。几何参数无效时抛出 `ArgumentError`。

| 函数 | 调用说明 |
| --- | --- |
| `bool Circle2D::Contains(Point point) const` | 点位于圆内或圆周上时返回 true。 |
| `bool Overlaps(Rect a, Rect b)` | 两个轴上的重叠长度都须大于零。仅边或角接触时返回 false。 |
| `bool Intersects(Rect a, Rect b)` | 两个非空矩形发生边或角接触时也返回 true。空矩形返回 false。 |
| `bool Intersects(Circle2D a, Circle2D b)` | 两圆相切也算相交。 |
| `bool Intersects(Circle2D circle, Rect rect)` | 圆接触非空矩形的任意边或角都算相交。空矩形返回 false。 |
| `bool Intersects(Circle2D circle, Segment2D segment)` | 包含相切以及端点接触的情况。两个端点重合时按一个点判断。 |

圆与矩形、圆与线段的重载均支持两种实参顺序。

#### `CubicBezierPoint` 曲线求值

用同一组端点和控制点，可沿曲线定位物体，也可以在帧内画出轨迹。[绘制贝塞尔曲线](#图形轮廓与贝塞尔曲线)

| 函数 | 调用说明 |
| --- | --- |
| `Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t)` | 求曲线上参数为 `t` 的点。零对应 `start`，一对应 `end`。参数超出 [0, 1] 时抛出 `ArgumentError`。 |

### 二维绘制

[drawing.hpp](../include/vk_window_lib/drawing.hpp) · [window.hpp](../include/vk_window_lib/window.hpp) · [scene2d.hpp](../include/vk_window_lib/scene2d.hpp)

#### `Canvas` 帧提交与文字准备

从窗口借用画布，将绘制函数传给 `Render`。指定脏区可更新上一幅有效窗口画面中的一部分。

##### 用 `Render` 提交一帧

画布记录一批绘制命令的这段时间称为一帧。刚创建窗口时以及两帧之间，画布都处于空闲状态。

`Canvas` 归窗口所有。四个重载都返回 `FrameResult`，绘制函数接收 `Frame&`。该引用只能在主线程的这次回调中借用，不可复制。同一画布同时只允许一个活动回调，所属窗口须在回调返回后销毁。

| `Canvas` 调用 | 目标与背景 |
| --- | --- |
| `Render(draw)` | 绘制整个窗口。背景取当前系统外观下的原生背景色，透明窗口默认透明。 |
| `Render(WindowFrameOptions{.region = dirty, .background = color}, draw)` | 两个字段都可省略。区域使用窗口逻辑点，保留区域外的像素。 |
| `Render(layer, draw)` 或 `Render(layer, background, draw)` | 绘制整张 `RenderTexture`，默认透明背景。窗口隐藏时也可绘制离屏目标。 |

`Render` 同步调用绘制函数，最多一次。正常返回会提交，`frame.Cancel()` 放弃本次录制并结束绘制。异常离开回调时取消本帧并继续向上传播。在回调内捕获某次绘制命令的 `UsageError` 时，只回滚该命令；其他录制故障可能取消整帧。各命令按绘制顺序执行，在线性颜色空间使用预乘 alpha 混合。

| `FrameResult` | 调用方操作 |
| --- | --- |
| `Submitted` | 清除本次请求。提交已成功，GPU 执行和屏幕显示可稍后完成。 |
| `Empty` | 清除空区域或裁剪后没有覆盖像素的局部请求。 |
| `Retry` | 保留原请求，待窗口可以绘制时重试。 |
| `NeedsFullRedraw` | 下次重绘整个窗口。窗口初建、调整尺寸或取消窗口录制后，需要先建立有效底图。若呈现时交换链过期，已执行绘制回调也可能返回这个结果。 |
| `Cancelled` | 回调已放弃该帧，由调用方决定是否再次请求。 |

局部更新时，跨迭代保存 `bool dirty` 和 `WindowFrameOptions request`，将 `request.region` 设为受影响的矩形。下面的 `draw` 可以绘制完整场景，此例选择在主动取消后清除请求。

```cpp
if (dirty)
{
    const auto result = canvas.Render(request, draw);

    if (result == vk_window_lib::FrameResult::NeedsFullRedraw) request.region.reset();

    else if (result != vk_window_lib::FrameResult::Retry) dirty = false;
}
```

输入处理和模拟更新放在绘制回调之外。`frame.GetPixelSize()` 给出当前目标的物理像素尺寸，`canvas.IsDrawingUsable()` 查询绘制后端的状态。

需要在另一帧复用绘制结果时，将内容画进 `RenderTexture`。[离屏绘制目标](#rendertexture-离屏绘制目标)

##### 选择字体与准备字形

文字绘制分两步。先在画布空闲时用 `CacheText` 准备字形，再在活动帧中用 `DrawText` 绘制。每个窗口为其默认字体维护独立的字形缓存。

用 `Window::Options::font` 配置默认字体路径、图集大小和预加载时机。`TextFont` 包含逻辑字号 `float size`（默认 16）和可选的 `Canvas::FontFace face`，省略 `face` 使用窗口字体。需要额外字体时，在画布空闲期间调用 `canvas.LoadFont(path)`，将 `{.size = size, .face = face}` 传给同一套缓存、测量和绘制接口。`face.GetDevice()` 返回共享设备句柄。

| `Canvas::Font` 字段与默认值 | 说明 |
| --- | --- |
| `std::string path` | 可选字体文件路径。空路径选择系统界面字体。显式指定的文件无法加载时，在加载字体时抛出 `FontLoadError`。路径中不得包含 NUL。 |
| `int atlas_size = 1024` | 单通道正方形图集页的边长，单位为像素，最小 16。 |
| `bool eager = false` | 设为 true 时在创建窗口时加载字体，否则首次需要时加载。 |

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `FontFace LoadFont(std::string_view path, int atlas_size = 1024)` | 在画布空闲时加载字体，并为它建立独立的字形缓存。空路径选择系统界面字体。路径含 NUL 或图集页边长小于 16 像素时抛出 `FontConfigurationError`，字体无法加载时抛出 `FontLoadError`。 |
| `void CacheText(std::string_view text, const TextFont& font)` | 在画布空闲时准备整个 UTF-8 文本所需的码点字形、排版字形和亚像素相位。单页放不下一个字形位图或达到字体注册数量上限时抛出 `FontCapacityError`。准备失败时保留先前已发布的缓存。 |
| `bool IsFontCached(std::string_view text, const TextFont& font)` | 在画布空闲时检查整个文本所需的字形是否都已准备。字号有效时，空文本返回 true。 |
| `void RemoveTextCache(std::string_view text, const TextFont& font)` | 在画布空闲时移除该像素字号对应的文本字形键。共享这些键的其他文本也会受影响。移除该字号的所有缓存键后释放其图集页。部分移除保留图集页原有的排布。 |

按实际字号缓存整段文字。绘制需要相应的码点和排版后的字形，多行文本还需要换行标记。整段缓存也能涵盖连字、依上下文变化的字形和回退字体。新文字只用到已有的缓存键时，可以直接复用，示例程序的十进制计数器就是这样绘制的。

缓存按像素字号区分。像素字号取 `floor(font.size × display_scale + 0.5)`，有效范围为 1 到 16384，空文本也要检查。窗口移到缩放比不同的显示器后，如果像素字号改变，就需要重新检查或准备字形。

图集页按需分配。缓存其他文本或像素字号时，已有字形都会保留。移除某个像素字号的全部缓存键会释放该字号的图集页。默认字体的缓存归窗口所有。复制 `FontFace` 会共享同一份缓存并持有图形设备，最后一个句柄释放时也会释放该缓存。同一设备上的其他画布可在像素字号匹配时复用这些字形。传入另一设备上的字体句柄会抛出 `DeviceMismatchError`。

文本框可以跨帧保存 `std::string value` 和逻辑字号 `font_size`。这里的 `input` 和 `canvas` 都从窗口借用。收到已提交的输入后，先追加文字并缓存编辑后的整段内容，再开始绘制。

```cpp
if (const auto typed = input.GetSnapshot().GetTextInput(); !typed.empty())
{
    value.append(typed);
    canvas.CacheText(value, {.size = font_size});
}
```

##### 用 `MeasureText` 测量文字

测量文字在画布空闲时进行，绘制已准备的文字则在活动帧内进行。并排摆放标签时，可以用排版宽度计算下一个标签的起点。需要按字形实际可见的范围对齐时，先缓存字形，再用 `include_ink = true` 调用 `MeasureText`。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `Canvas::TextMetrics Canvas::MeasureText(std::string_view text, const TextFont& font, bool include_ink = false)` | 在画布空闲时测量单行文字，以逻辑点返回。需要墨迹范围时，先缓存字形再将 `include_ink` 设为 true。 |

| `Canvas::TextMetrics` 字段 | 说明 |
| --- | --- |
| `float width = 0.0f` | 一行文字的排版前进宽度，以逻辑点计。 |
| `float ascent = 0.0f` | 基线上方的上升量。 |
| `float descent = 0.0f` | 基线下方的下降量。 |
| `float line_gap = 0.0f` | 行与行之间附加的间隙。 |
| `float ink_top = 0.0f` | 可见字形墨迹上边界相对基线的偏移，向下为正。 |
| `float ink_bottom = 0.0f` | 同一坐标系下的墨迹下边界。不请求墨迹范围或该行无墨迹时，两项均为零。 |

`CacheText`、`IsFontCached`、`RemoveTextCache` 和 `DrawText` 均将 LF（`\n`）和 CRLF（`\r\n`）识别为一次换行，两者共用换行缓存键。单独的 `\r` 保留在行内。非法 UTF-8 解码为 `U+FFFD`，绘制该字符同样须显式准备字形。`MeasureText` 测量单行文字。

##### 读回窗口像素与绘制计数

窗口帧呈现后，等画布空闲即可读回像素。读回区域以 `Canvas::GetCanvasSize()` 为界，原生帧缓冲的 `Window::GetFramebufferSize()` 可能给出不同尺寸。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `PixelSize GetCanvasSize() const` | 取得窗口画布的物理像素尺寸。绘制时用 `frame.GetPixelSize()` 查询当前目标的尺寸。 |
| `Image ReadPixels(PixelRegion region) const` | 在所属线程、画布空闲时，从最近有效窗口画面读取完全位于目标内的非空区域。返回的图像拥有尺寸及非预乘 sRGB RGBA8 像素。区域无效抛 `ArgumentError`，缺少有效帧或正在录制抛 `StateError`。 |
| `Image ReadPixels() const` | 读取整幅有效窗口画面，结果格式与前置条件相同。 |
| `Stats GetStats() const` | 返回此窗口的累计绘制与呈现计数。 |

**`Canvas::Stats`**

每个窗口的计数从零开始。对同一画布的两次读数取差即可得到区间统计。

| 字段 | 说明 |
| --- | --- |
| `uint64_t recorded_draws = 0` | 窗口和离屏绘制在批处理后实际录制的命令数。 |
| `uint64_t presentation_copy_pixels = 0` | 为呈现而转换的画布像素数。每次录制转换时按整张画布计一次，使用 `WindowFrameOptions::region` 局部重绘时也一样。 |

离屏目标用 `layer.ReadPixels()` 读回，跨窗口共享的上传计数从设备取得。[纹理读回](#textureview-与纹理读回) · [设备上传计数](#资源归属与上传计数)

#### `Frame` 绘制命令

回调中的 `Frame&` 负责记录绘制命令，绘制目标是调用 `Canvas::Render` 时选定的窗口或离屏纹理。

##### 查询目标尺寸与取消录制

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `PixelSize GetPixelSize() const` | 返回当前窗口或离屏目标的尺寸，单位为物理像素。 |
| `void Cancel()` | 放弃本次录制。如果随后正常退出回调，`Canvas::Render` 会返回 `FrameResult::Cancelled`。 |

##### 图形、轮廓与贝塞尔曲线

矩形可以填色、向内描边，也可以同时填色和描边。画圆角矩形时，传入一个半径即可让四角同样圆，也可以分别指定四个角。

| `Frame` 成员 | 调用说明 |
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

| 参数（其他参数有效） | 零 | 负值 |
| --- | --- | --- |
| `DrawRect`、`DrawRoundedRect`、`DrawRoundedOutline` 的宽或高 | 跳过绘制 | 抛出 `ArgumentError` |
| 矩形边框宽度 / 圆角半径 | 省略边框 / 使用直角 | 抛出 `ArgumentError` |
| 线段宽度 | 跳过绘制 | 抛出 `ArgumentError` |
| 圆半径 / 圆形描边宽度 | 跳过绘制 | 抛出 `ArgumentError` |

绘制三次贝塞尔曲线时，以逻辑点给出两个端点与两个控制点。也可以在同一条曲线上求点，用作沿路径移动时的位置。

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `void Frame::DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness = 1, int segments = 32)` | 以逻辑点指定线宽。整条曲线使用圆形端点，接缝和自交处只混合一次。`segments` 指定细分段数上限，非正数会抛出 `ArgumentError`。弦误差降至目标像素的 1/64 或达到 2048 段时停止细分。 |

一条曲线的所有线段属于同一次绘制，任一段的参数错误都会回滚整条曲线。

要取得同一条曲线上某个位置的坐标，调用 `CubicBezierPoint`。[曲线求值](#cubicbezierpoint-曲线求值)

##### 绘制网格与设置混合模式

绘制带顶点色或自定义纹理坐标的图形时，可以提交三角形网格。每个 `Canvas::Vertex2D` 包含逻辑点位置 `position`、归一化纹理坐标 `uv` 和默认白色的非预乘 sRGB 颜色 `color`。顶点颜色在线性空间中插值。

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `void DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices = {}, const std::optional<TextureView>& texture = std::nullopt)` | 按当前变换和裁剪绘制三角形。每三个索引指定三个顶点，索引为空时依次使用连续顶点。绘制时复制几何数据并保留可选纹理，采样使用线性过滤和边缘钳制。省略纹理时使用白色。 |
| `void SetBlendMode(Canvas::BlendMode mode)` | 为活动帧中后续的绘制选择混合模式。无效模式抛出 `ArgumentError`。 |
| `Canvas::BlendMode GetBlendMode() const` | 返回活动帧的混合模式。每帧开始时为 `BlendMode::Alpha`。 |

用于组装三角形的元素数须为三的倍数，每个索引都须指向已有顶点，违反要求时抛出 `ArgumentError`。传入的纹理须可在画布设备上采样。

| `Canvas::BlendMode` | 在线性颜色空间中的效果 |
| --- | --- |
| `Alpha` | 使用预乘 alpha 将源颜色覆盖到目标上。 |
| `Additive` | 将预乘颜色与 alpha 分别相加，结果上限为一。 |
| `Multiply` | 依据源颜色与不透明度调制目标颜色，保留目标 alpha。 |

##### 变换坐标与裁剪绘制区域

变换决定后续图形画在哪里，裁剪矩形始终用绘制目标的逻辑坐标。比如绘制滚动列表时，可以固定列表的裁剪区域，只平移里面的各行。

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | 保存当前变换，再将传入变换右乘到当前矩阵上。平移量使用逻辑点。 |
| `Transform2D GetTransform() const` | 返回当前变换，每帧初始为单位变换。 |
| `void PopTransform()` | 恢复最近保存的变换，空栈抛出 `StateError`。 |
| `void ResetTransform()` | 将当前变换恢复为单位矩阵。已保存的各层仍可用 `PopTransform` 恢复。 |
| `void SetScissor(Rect rect)` | 在本帧重绘区内替换当前裁剪。矩形使用目标逻辑坐标，不受当前变换影响。空裁剪区排除所有绘制。 |
| `void PushScissor(Rect rect)` | 保存当前裁剪区，并与传入的目标坐标矩形取交集。 |
| `void PopScissor()` | 恢复最近保存的裁剪区，空栈抛出 `StateError`。 |
| `void ClearScissor()` | 将当前裁剪区恢复成本帧重绘区，裁剪栈中保存的区域仍可恢复。 |
| `void ClearTargetRegion(Rect rect)` | 将给定矩形与重绘区的交集清为透明黑。矩形使用目标坐标，不受变换和用户裁剪影响。 |

| 参数（其他参数有效） | 零 | 负值 |
| --- | --- | --- |
| `ClearTargetRegion` / `WindowFrameOptions::region` 的宽或高 | 不清除像素 / 返回 `Empty` | 抛出 `ArgumentError` |
| `SetScissor` / `PushScissor` 的宽或高 | 设置空裁剪区 | 抛出 `ArgumentError` |

##### 绘制已缓存的文字

将已准备的文字和 `TextFont` 传给 `frame.DrawText`。[字体配置与字形缓存](#选择字体与准备字形) · [文字测量](#用-measuretext-测量文字)

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `void Frame::DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font, Canvas::Align align = Canvas::Align::Left, float line_spacing = 1)` | 在活动帧内绘制已准备的 UTF-8 文本。录制前检查所有行，只要缺字就抛出 `FontUsageError`，透明或被裁掉的文本也一样。绘制时不会栅格化或自动缓存缺失字形。`top_left` 指定首行对齐范围的左上角。每行在 `alignment_width` 个逻辑点的宽度内对齐。显式换行符决定换行位置，需要裁剪文字时使用裁剪区域。换行步长为 `(ascent + descent + line_gap) × line_spacing`。行距倍数须为有限正数。 |

`Canvas::Align` 分别决定每一行的水平位置。`Left` 左对齐，`Center` 居中，`Right` 右对齐。

建议先包含 `windows.h` 和 `windowsx.h`，再包含库头文件。库会取消定义 `DrawText`、`IsMinimized` 和 `IsMaximized`，以免宏改写成员调用。若之后再引入这些宏，需再次取消定义。原生调用可用 `DrawTextW`、`DrawTextA`、`IsIconic` 和 `IsZoomed`。

##### 采样纹理与绘制九宫格

在活动帧内，`DrawTexture(destination, texture)` 会把整张纹理画到目标矩形。目标矩形用逻辑点表示，纹理须属于当前窗口的设备。默认使用线性过滤，按纹理的原色绘制。

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `void DrawTexture(Rect destination, const TextureView& texture, const Canvas::TextureOptions& options = {})` | 默认绘制整个源图。可传具名选项修改采样，例如 `{.filter = vk_window_lib::Canvas::Filter::Nearest}`。 |

绘制精灵图集时，用 `source_pixels` 按纹理像素选出其中一帧。放大像素画时，可以把过滤方式设为 `Canvas::Filter::Nearest`，让像素边缘保持清晰。

绘制纹理或九宫格时，局部源区域只采样第零级 mip，避免低分辨率层混入相邻图块。线性过滤会把采样位置限制在源区域首尾像素的中心之间。某个方向的宽度不足一个纹理像素时，取该方向的中点。绘制整张图片时仍会使用生成的 mip 链。

| 字段 | 含义 |
| --- | --- |
| `std::optional<PixelRect> source_pixels{}` | 纹理像素中的浮点源区域，省略时取整张图像。源区域须完全位于纹理内，零尺寸跳过绘制，负尺寸抛 `ArgumentError`。 |
| `float rotation_degrees = 0.0f` | 绕目标矩形中心顺时针旋转的角度，默认为零。 |
| `Filter filter = Filter::Linear` | 默认为 `Canvas::Filter::Linear`。最近邻采样使用 `Canvas::Filter::Nearest`。其他枚举值抛出 `ArgumentError`。 |
| `Color tint = color_white` | 乘到颜色和不透明度上的非预乘 sRGB 颜色，默认为 `color_white`。 |

一旦绘制命令记录了纹理采样，在所有读取帧提交或取消前，调用 `Update` 或开启新的离屏写入都会立即抛 `StateError`。规则对其他窗口及同一资源的所有句柄副本同样生效。同一帧需要两个版本时使用两张独立纹理。网格几何和着色器参数在录制时复制，GPU 使用的资源保留至工作完成。

绘制保留四角的可缩放面板时调用 `frame.DrawNinePatch(destination, texture, options)`。`NinePatchOptions` 包含可选的 `PixelRect source_pixels`、`PatchInsets insets` 和默认白色的 `Color tint`。

| 函数 | 调用说明 |
| --- | --- |
| `void Frame::DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)` | 在活动帧中绘制九宫格。源矩形及其边距 `left`、`top`、`right`、`bottom` 都以纹理像素计。边距须非负，且各轴边距之和须能放进源矩形，源矩形须位于纹理内。在目标矩形上，各边宽度使用相同数值的逻辑点。空间不足时，该轴上两边的宽度等比缩小。 |

##### 用着色器绘制

将已编译的 `Shader` 传给 `frame.DrawShader`，按需提供参数和源纹理。[着色器编译与 GLSL](#shader-管线与-glsl)

| `Frame` 成员 | 调用说明 |
| --- | --- |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Parameters& parameters = {})` | 绘制无需源图像的程序化着色器。需要着色参数时直接用第三个参数传入。 |
| `void DrawShader(Rect destination, const Shader& shader, const Shader::Inputs& inputs)` | 给 `main` 或 `mainImage` 传入具名参数。绘制时复制参数值并持有 `inputs.sources` 中的纹理。 |
| `void DrawShader(Rect destination, const Shader& shader, const TextureView& source, const Shader::Parameters& parameters = {})` | 在活动帧内对目标矩形着色，遵循当前变换与裁剪。绘制时复制参数并持有着色器及可选源纹理，直至 GPU 完成。空着色器抛出 `StateError`，设备不匹配抛出 `DeviceMismatchError`。源纹理遵循 `DrawTexture` 的采样规则。目标任一边长为零时，在校验句柄后跳过绘制。 |
| `void DrawShader(Rect destination, const Shader& shader, std::span<const TextureView> sources, const Shader::Parameters& parameters = {})` | 按传入顺序绑定源纹理，绘制与资源寿命规则同 `DrawShader`。所有源纹理均须可在画布设备上采样。数量超出 `Shader::max_sources`（四张）时抛出 `ArgumentError`。 |

`Shader::Parameters` 的类型是 `std::array<std::array<float, 4>, 4>`。省略参数块时各分量均为零。

窗口需要重绘时，用 `grayscale` 和 `parameters` 绘制已提交的 `layer`。[离屏图层与重绘标记](#rendertexture-离屏绘制目标) · [灰度着色器与参数](#shader-管线与-glsl)

```cpp
if (dirty)
{
    const auto result = canvas.Render([&](vk_window_lib::Frame& frame) {
        frame.DrawShader({0, 0, 200, 120}, grayscale, layer, parameters);
    });
    dirty = result != vk_window_lib::FrameResult::Submitted;
}
```

##### 在指针位置画圆的示例

按住鼠标左键，程序就在指针位置画一个圆。`GetMousePosition()` 和 `DrawCircle` 都使用逻辑点，坐标可以直接传递。按 Esc 或收到关闭请求时程序退出，暂时无法绘制或呈现时会短暂等待后重试。

```cpp
#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>

int main()
{
    vk_window_lib::Application application;
    vk_window_lib::Window window;
    application.Run([&] {
        auto& input = window.GetInput();
        const auto& snapshot = input.GetSnapshot();

        if (snapshot.GetState(vk_window_lib::Input::Key::Escape).pressed) return false;

        while (const auto event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }
        const auto result = window.GetCanvas().Render([&](vk_window_lib::Frame& frame) {
            if (snapshot.GetState(vk_window_lib::Input::MouseButton::Left).down)
            {
                frame.DrawCircle(snapshot.GetMousePosition(), 10, vk_window_lib::color_blue);
            }
        });

        if (result != vk_window_lib::FrameResult::Submitted) application.WaitEvents(1.0 / 60.0);

        return true;
    });
}
```

### 图像与 GPU 资源

`Image` 在 CPU 内存中保存可编辑的像素。将像素上传到 `Texture` 后，就可以在多帧中复用同一张纹理。每次绘制时再指定它在画布上的位置、大小和采样方式。

[image.hpp](../include/vk_window_lib/image.hpp) · [graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp) · [shader.hpp](../include/vk_window_lib/shader.hpp)

#### `Image` CPU 像素

##### 编辑与保存图像

上传纹理前，可以用 `Image` 在 CPU 内存中编辑像素。`size` 给出物理像素宽高，`rgba8` 向量持有从左上角开始、按行紧密排列的像素。每个像素依次存放非预乘 sRGB 红、绿、蓝和线性 alpha。复制图像会复制像素数据。这些操作无需窗口或图形设备。

| `Image` 成员 | 调用说明 |
| --- | --- |
| `static Image Load(std::string_view path)` | 打开文件，用平台解码器读取第一张图像并应用方向元数据。路径为空或含 NUL 时抛出 `ArgumentError`。 |
| `static Image Decode(std::span<const std::uint8_t> encoded)` | 从内存中的编码字节读取第一张图像，方向处理与文件加载相同。输入为空时抛出 `ArgumentError`。返回值持有独立的像素数据。 |
| `Image Crop(PixelRegion region) const` | 将源图中的非空像素矩形复制到同尺寸的新图像中。区域为空或越界时抛出 `ArgumentError`。 |
| `Image ResizeNearest(PixelSize destination) const` | 按每个目标像素的中心取最近的源像素，返回指定尺寸的新图像。 |
| `std::vector<std::uint8_t> EncodePng() const` | 将像素编码为 PNG 并返回编码字节。 |
| `void SavePng(std::string_view path) const` | 在目标目录写入临时 PNG 文件，成功关闭临时文件后替换目标文件。路径为空或含 NUL 时抛出 `ArgumentError`。 |

裁切、缩放和编码都要求宽高为可支持的正数，像素缓冲恰有 `宽 × 高 × 4` 字节。尺寸无效或缓冲大小不匹配时抛出 `ImageFormatError`。文件或编解码操作失败时抛出 `ImageError` 或其派生异常。上传结果时直接调用 `device.CreateTexture(image)`。

##### 用 `Image::LoadTask` 在后台解码图像

`Image::LoadAsync(path)` 启动只能移动的 CPU 解码任务。取出一次 `Image` 后，可在设备所属线程调用 `device.CreateTexture(image, generate_mipmaps)`。上传失败时仍可复用该图像。释放仍在运行的任务可能阻塞到解码结束。

| `Image::LoadTask` 成员 | 调用说明 |
| --- | --- |
| `LoadTask() noexcept` | 构造空任务。 |
| `LoadTask(LoadTask&& other) noexcept` | 转移 `other` 的任务所有权，使其变为空任务。 |
| `LoadTask& operator=(LoadTask&& other) noexcept` | 转移 `other` 的任务所有权并替换当前任务。释放未完成的当前任务时可能阻塞。 |
| `~LoadTask()` | 释放任务。销毁未完成后台解码的最后一个持有者时，可能阻塞至解码结束。 |
| `static Image::LoadTask Image::LoadAsync(std::string path)` | 在后台线程解码任务持有的路径。 |
| `bool IsValid() const noexcept` | 返回任务是否仍持有可取出的解码结果，尚在解码的任务也返回 true。 |
| `bool IsReady() const` | 解码结束时返回 true，包括解码失败的情况。任务为空或已取走结果时抛出 `StateError`。查询会立即返回，解码错误留到取结果时抛出。 |
| `Image Wait()` | 等待并取走解码结果。解码错误在这里抛出并消耗任务。空任务或已取走的任务抛 `StateError`。 |
| `std::optional<Image> TryTake()` | 仍在解码时返回 `nullopt`，就绪后与 `Wait()` 相同。 |

#### `GraphicsDevice` 共享图形设备

##### 取得与共享设备

`GraphicsDevice` 是可复制、可移动的共享句柄，默认构造得到空句柄。窗口创建完成后，用 `GetDevice()` 按值取得该窗口的设备。有效句柄可以比窗口存活更久。

| `GraphicsDevice` 成员 | 调用说明 |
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

两个窗口要共用纹理或着色器，可以先设 `options.device = first.GetDevice();`，再用这份配置创建第二个窗口。设备选项留空时，运行环境会复用可用设备或创建一个新设备。

##### 创建纹理与着色器

内存中已有 RGBA 像素时，用 `CreateTexture` 上传。图像来自文件时，可以直接用 `LoadTexture`。创建或接收 `Texture` 值需包含 `<vk_window_lib/texture.hpp>`。上传在设备所属线程进行，纹理尺寸和更新区域都以物理像素计。

颜色纹理在 GPU 上使用预乘线性 RGBA16。纹理过滤和 mipmap 生成会按不透明度加权颜色，避免透明像素产生彩边。不计暂存区和其他 mip 层，GPU 基础层每像素占 8 字节，保留原始 RGBA8 的 CPU 副本每像素占 4 字节。

| `GraphicsDevice` 成员 | 调用说明 |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | 上传从左上角开始、紧密排列的非预乘 sRGB RGBA8。尺寸须为正，字节数须等于 `width × height × 4`。末尾参数设为 true 时生成 mipmap。须在可用设备的所属线程调用。 |
| `Texture CreateTexture(const Image& image, bool generate_mipmaps = false) const` | 上传图像的尺寸与 RGBA8 像素，参数校验与线程要求同上。 |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | 同步解码图像文件并上传。解码器读取第一张图像，应用方向元数据，并转为非预乘 sRGB RGBA8。须在可用设备的所属线程调用。 |
| `RenderTexture CreateRenderTexture(PixelSize size) const` | 在设备所属线程创建单级渲染目标。宽高须为正数且在设备支持的范围内。 |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | 在设备所属线程编译以 `shade`、`main` 或 `mainImage` 为入口的 GLSL。省略顶点源码时使用标准顶点变换。 |
| `Shader CreateShader(std::string_view fragment, Shader::Format format, std::string_view vertex = {}) const` | 显式选择片元格式。入口不匹配时抛出 `ShaderError`。 |
| `Shader LoadShader(std::string_view path, Shader::Format format = Shader::Format::Auto) const` | 读取 UTF-8 片元着色器文件（可带 BOM）并调用 `CreateShader`。空路径或路径内含 NUL 时抛出 `ArgumentError`，读取或编译失败时抛出带路径的 `ShaderError`。 |

##### 资源归属与上传计数

纹理、视图、已编译着色器及字体句柄都能用 `device.IsSameDevice(resource.GetDevice())` 检查设备归属。在所属线程用 `CanSample` 查询纹理此刻的可采样状态，实际录制采样时会再次校验。

| `GraphicsDevice` 成员 | 调用说明 |
| --- | --- |
| `bool CanSample(const TextureView& texture) const` | 当且仅当该设备可用、资源属于该设备、像素已经提交且没有活动写入者时返回 true。空句柄或不同设备返回 false。 |
| `UploadStats GetUploadStats() const` | 在设备所属线程读取累计上传计数。设备丢失后仍可读取，空句柄抛出 `StateError`。 |

**`GraphicsDevice::UploadStats`**

引用同一设备的句柄读取同一组计数。对同一设备的两次读数取差，即可统计这段时间内该设备所有窗口、字形图集与纹理的上传工作。

| 字段 | 说明 |
| --- | --- |
| `std::uint64_t texture_upload_bytes = 0` | 写入上传暂存区的字节数，含对齐填充。 |
| `std::uint64_t upload_submissions = 0` | 已提交的上传批次数。 |
| `double upload_wait_ms = 0` | 等待上传栅栏的时间，单位为毫秒。 |

#### `Texture` 像素更新

`Texture` 是 GPU 像素及其创建设备的共享句柄。复制后共享像素和之后的更新。移动会转移句柄。`Reset()` 或析构会释放该句柄持有的引用，尚未完成的绘制可继续持有资源。

| `Texture` 成员 | 调用说明 |
| --- | --- |
| `Texture() noexcept` | 构造空句柄。 |
| `bool IsValid() const noexcept` | 检查句柄是否持有纹理资源。可通过 `GetDevice()` 取得其设备并查询设备状态。 |
| `explicit operator bool() const noexcept` | 等同于 `IsValid()`。 |
| `PixelSize GetSize() const` | 返回纹理像素尺寸。空句柄返回零尺寸。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回共享设备句柄。空纹理返回空设备。返回的句柄可在纹理销毁后继续使用。 |
| `void Update(PixelRegion region, std::span<const std::uint8_t> rgba8)` | 在设备所属线程用恰好宽 × 高 × 4 个紧密排列的字节更新非空区域，并重新生成已有的 mipmap。句柄为空或存在尚未提交的采样录制时抛 `StateError`。区域或字节数无效时抛 `ArgumentError`。共享队列保证更新排在已提交的绘制之后。复用仍在使用的暂存区时才等待对应的上传栅栏。 |
| `void Reset() noexcept` | 释放当前句柄对纹理和设备的引用，使其变为空句柄。 |

#### `RenderTexture` 离屏绘制目标

如果你想复用固定的网格或背景，可以先把它画进纹理，之后每一帧直接采样。需要给图层调色时，同一张纹理也可以作为着色器的输入。

用窗口的设备以物理像素为单位创建 `RenderTexture`。`canvas.Render(layer, draw)` 回调沿用该窗口的逻辑点缩放和字体缓存。每次离屏绘制默认清为透明背景，显式指定背景色用 `canvas.Render(layer, background, draw)`。

```cpp
void DrawPanel(vk_window_lib::Frame& frame)
{
    frame.DrawCircle({32, 32}, 16, vk_window_lib::color_white);
}

vk_window_lib::FrameResult PaintPanel(vk_window_lib::Canvas& canvas, const vk_window_lib::RenderTexture& layer)
{
    const auto result = canvas.Render(layer, DrawPanel);

    if (result != vk_window_lib::FrameResult::Submitted) return result;

    return canvas.Render(DrawPanel);
}
```

离屏调用返回 `Submitted` 或 `Cancelled`，失败时也可以抛出异常。提交成功会替换图层已有的像素。取消后，上一次已提交的图像重新可用。新目标需要先提交一次离屏帧才能采样或读回。从正在写入的目标采样、同时开启第二个写入者、写入尚未提交的帧正在采样的资源，均抛 `StateError`。跨设备使用抛 `DeviceMismatchError`。

用 `window.GetDevice().CreateRenderTexture({256, 256})` 创建图层。要在窗口中显示已缓存的内容，可以跨迭代保留 `bool dirty = true`，成功提交窗口帧后再清除。

```cpp
if (dirty)
{
    const auto result = canvas.Render([&](vk_window_lib::Frame& frame) { frame.DrawTexture({0, 0, 128, 128}, layer); });
    dirty = result != vk_window_lib::FrameResult::Submitted;
}
```

提交后，可以在设备线程读回像素，也可以把图层传给另一条绘制命令。[纹理读回](#textureview-与纹理读回) · [绘制纹理](#采样纹理与绘制九宫格)

#### `TextureView` 与纹理读回

`Texture` 和 `RenderTexture` 都支持尺寸查询、设备查询、重置与读回，也都能隐式转换为只读 `TextureView`。视图持有同一份像素和设备，提供 `IsValid`、`GetSize`、`GetDevice` 和两个 `ReadPixels` 重载。

离屏帧提交后，在设备所属线程调用 `layer.ReadPixels().SavePng("layer.png")`。对已呈现且处于空闲状态的窗口画布也能使用同一写法。读取画布或渲染纹理时会等待复制命令的栅栏。上传纹理从 CPU 副本返回原始字节，包括完全透明像素的 RGB。每次读回都返回独立的像素数据。

| `Texture` / `RenderTexture` / `TextureView` 成员 | 调用说明 |
| --- | --- |
| `Image ReadPixels() const` | 按物理像素读取完整的第零级 mip。上传的 RGBA8 以存储时的值返回。渲染产生的像素会从预乘线性颜色转换为非预乘 sRGB RGBA8。 |
| `Image ReadPixels(PixelRegion region) const` | 读取第零级 mip 中的非空矩形，坐标原点为纹理左上角。返回图像的宽高与该区域相同。 |

像素区域无效时抛 `ArgumentError`，空句柄、活动写入者或缺少首次提交时抛 `StateError`，设备不可用时抛 `DeviceUnavailableError`。

#### `Shader` 管线与 GLSL

用 `LoadShader` 加载一次文件，或将相同的源码字符串传给 `CreateShader`。复制得到的 `Shader` 句柄共享同一设备上的已编译管线。

`Shader::Format::Auto` 在宏展开和条件编译后识别生效的函数定义，依次优先选择 `shade`（Native）、`main`（Raylib）、`mainImage`（Shadertoy）。可用 `effect.GetFormat()` 查看结果。存在多个入口时，可以用 `device.LoadShader(path, Shader::Format::Raylib)` 或 `device.CreateShader(source, Shader::Format::Shadertoy)` 指定格式。传入 `Shader::Format::Native` 可跳过识别，直接编译画布函数。

| `Shader` 成员 | 调用说明 |
| --- | --- |
| `Shader() noexcept` | 创建空着色器句柄。 |
| `bool IsValid() const noexcept` | 检查句柄是否持有已编译的管线。 |
| `Shader::Format GetFormat() const noexcept` | 返回实际使用的格式，空句柄返回 `Auto`。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回创建设备，空着色器返回空设备。 |

原生着色器用 `Shader::Parameters`，导入的特效用 `Shader::Inputs`。向特效传入非零原始参数，或向原生着色器传入鼠标位置、非零时间或帧号时，会抛出 `ArgumentError`。所有格式均可省略参数和源纹理。

##### 使用 raylib 或 Shadertoy 特效

假设你已有 `shaders/auroras.fs` 文件，在渲染循环前加载一次即可。

```cpp
auto effect = window.GetDevice().LoadShader("shaders/auroras.fs");
// 每帧调用，传入经过的秒数和帧序号。
auto draw = [&](vk_window_lib::Frame& frame, float seconds, int index) {
    frame.DrawShader({0, 0, 640, 360}, effect, {.time = seconds, .frame = index});
};
```

手头没有文件时，把上面调用 `LoadShader` 的一行换成下面的渐变动画即可试用。

```cpp
auto effect = window.GetDevice().CreateShader(R"(
void mainImage(out vec4 color, in vec2 coord) {
    vec2 uv = coord / iResolution.xy;
    color = vec4(uv, 0.5 + 0.5 * sin(iTime), 1.0);
}
)");
```

库会识别写入 `finalColor` 的 raylib 风格 `void main()` 和 Shadertoy 单遍着色器 `void mainImage(out vec4 color, in vec2 coord)`。可选的 `#version 330` 或 `#version 450` 声明可带 `core`。文件扩展名不限。

| 输入 | raylib | Shadertoy |
| --- | --- | --- |
| 画布变换前，绘制矩形的物理像素尺寸 | `vec2 resolution` | `vec3 iResolution`，Z 为 1 |
| 相对矩形左下角的像素坐标 | `gl_FragCoord.xy` | `mainImage` 第二个参数 |
| `Shader::Inputs::time`（秒）和整数帧号 `frame`，默认均为零 | `float time`、`int frame` | `float iTime`、`int iFrame` |
| `mouse` 传相对矩形左上角的逻辑坐标 `Point`，库自动转为左下角像素坐标。省略时为 (0, 0) | `vec2 mouse` | `iMouse.xy`，Z 和 W 为零 |
| `sources` 传最多四张 `TextureView` 组成的 span | `texture(texture0, fragTexCoord)` 读取第一张，UV 原点在左上角 | `texture(iChannel0, uv)` 至 `iChannel3`，UV 原点在左下角 |

这两种入口的纹理采样与输出均使用非预乘 sRGB。画布将输出限制在 [0, 1] 范围内，混合前将 RGB 转为线性值。`fragColor`、`colDiffuse` 和未绑定的纹理均为不透明白色。请逐个声明变量，调用双参数 `texture`。自定义 uniform、多遍渲染和其他采样操作需要手动适配。可选的 `vertex` 函数能读取 `canvas.time`、`canvas.frame`、`canvas.mouse`、`canvas.resolution` 和 `canvas.targetSize`。

##### 编写原生画布着色器

需要直接访问四组参数向量或使用线性颜色时，实现 `shade(vec2 uv)`。

| GLSL 接口 | 说明 |
| --- | --- |
| `vec4 shade(vec2 uv)` | 必需的片元函数。UV 从左上角 `(0, 0)` 延伸到右下角 `(1, 1)`。返回线性、非预乘 RGBA，画布在混合前预乘输出。 |
| `vec4 sampleSource(vec2 uv)` | 片元采样函数，返回线性过滤后的线性、非预乘 RGBA。可采样上传的纹理或已提交的渲染纹理。省略源纹理时采样为不透明白色。 |
| `vec4 sampleSource(int index, vec2 uv)` | 采样 `DrawShader` 绑定的指定纹理，槽位从零到三，未绑定的槽位返回不透明白色。`sampleSource(uv)` 读取槽位零。 |
| `vec2 vertex(vec2 position, vec2 uv)` | 可选的顶点函数。输入是经画布变换后的目标像素坐标，Y 向下。返回值使用同一坐标系。省略时沿用传入位置。 |
| `canvas.targetSize`、`canvas.params[0..3]` | 两个阶段均可读取目标的物理像素尺寸和四组 `vec4` 参数。C++ 的 `Shader::Parameters` 是 4 × 4 浮点数组，省略时各分量为零。 |

传入 GLSL 函数定义，可包含辅助函数。库提供 GLSL 450 版本声明、`main`、阶段输入输出、纹理绑定和推送常量块。支持的 SPIR-V 能力有 `Shader`、`Matrix`、`ImageQuery` 和 `DerivativeControl`。源码、接口出错或使用了不支持的能力时会抛出 `ShaderError`，消息会指出出错的阶段。

`grayscale` 采样图层，用 `canvas.params[0].x` 控制原色和灰度之间的混合比例。在进入绘制回调前编译。[在帧内绘制此着色器](#用着色器绘制)

```cpp
auto grayscale = window.GetDevice().CreateShader(R"(
vec4 shade(vec2 uv)
{
    vec4 color = sampleSource(uv);
    float gray = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
    return vec4(mix(color.rgb, vec3(gray), canvas.params[0].x), color.a);
}
)");
vk_window_lib::Shader::Parameters parameters{};
parameters[0][0] = 0.75f;
```

### 音频播放

`AudioDevice` 将声音混合后送到默认音频输出设备。音频播放独立于窗口事件循环。

[audio.hpp](../include/vk_window_lib/audio.hpp)

#### `AudioDevice` 音频加载与混音

需要重复播放短音效时调用 `LoadSound`。较长的音乐可以用 `OpenMusic` 打开，在播放过程中按需读取。两者均接受 WAV、FLAC 或 MP3 文件的 UTF-8 路径。

| `AudioDevice` 成员 | 调用说明 |
| --- | --- |
| `static AudioDevice OpenDefault()` | 打开默认音频输出设备。复制句柄会共享该设备及其混音器。 |
| `Sound LoadSound(std::string_view path) const` | 将整个文件解码到内存，返回可供播放的声音。 |
| `Sound OpenMusic(std::string_view path) const` | 打开流式音乐。播放期间须保持源文件可读。 |
| `void SetVolume(float volume)` | 设置此设备上所有声音的总增益。 |

`Sound` 保持设备存活。复制句柄会共享播放位置、音量和循环状态。同一音效需要重叠播放时，可分别加载两个声音。路径为空或含有 NUL 时抛出 `ArgumentError`。设备、文件或播放操作失败时抛出 `Error`。

#### `Sound` 播放控制

| `Sound` 成员 | 调用说明 |
| --- | --- |
| `void Play()` | 开始播放，或从暂停处继续。已经播完时从头播放。 |
| `void Pause()` | 在当前位置暂停。 |
| `void Stop()` | 停止播放并将位置移回开头。 |
| `void Seek(float seconds)` | 跳转到指定秒数。须为零到音轨时长之间的有限值，含两个端点。其他值抛出 `ArgumentError`。 |
| `void SetLooping(bool looping)` | 设置音轨到达末尾时是否循环。 |
| `void SetVolume(float volume)` | 设置此声音的增益。总增益与单个声音的增益都须为有限非负数。1 表示原始音量，无效值抛出 `ArgumentError`。 |
| `bool IsPlaying() const` | 查询声音当前是否正在播放。 |
| `float GetPosition() const`<br>`float GetDuration() const` | 分别返回当前播放位置和音轨时长，单位为秒。 |

### 版本与错误约定

头文件给出编译时使用的库版本。库抛出的异常都派生自 `Error`，可以在同一处记录来自不同接口的错误。

[version.hpp](../include/vk_window_lib/version.hpp) · [errors.hpp](../include/vk_window_lib/errors.hpp)

#### `kVersion` 与版本常量

在“关于”窗口或日志里可以直接显示 `kVersionString`。编译时判断版本用整数 `kVersion`，写预处理条件则可用主、次、补丁版本宏。

| 标识符 | 含义 |
| --- | --- |
| `kVersionString` | 采用 `major.minor.patch` 格式的编译期 `std::string_view`。 |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | 编译期整数版本分量，可用于预处理条件。 |
| `kVersion` | 编译期 `std::uint32_t`，编码方式为 `major * 10000 + minor * 100 + patch`。 |

#### `Error` 异常体系

##### 识别库异常

库报告的异常可以用 `const vk_window_lib::Error&` 捕获，用 `what()` 读取消息。内存分配失败等标准异常也可能向上传播。表中箭头由异常指向它的直接基类。

| 异常类型与直接基类 | 说明 |
| --- | --- |
| `Error` → `std::runtime_error` | 库异常的共同基类。 |
| `UsageError` → `Error` | 调用未满足 API 对参数、状态、调用顺序或调用线程的前置条件。 |
| `ArgumentError` → `UsageError` | 通用参数错误，指参数值或参数组合无效，例如同时指定 `maximized = true` 和 `resizable = false`。 |
| `StateError` → `UsageError` | 当前对象或帧状态不允许执行此操作，例如对不可调整大小的窗口调用 `Maximize()`。 |
| `ThreadError` → `UsageError` | 调用须在相应窗口运行时或图形设备的所属线程执行。 |

在 `Window::Options` 中，`title` 含 NUL 会抛出 `ArgumentError`，`font.path` 含 NUL 会抛出 `FontConfigurationError`。后者派生自 [`FontUsageError`](#区分故障与处理设备丢失)。捕获 `const vk_window_lib::UsageError&` 可以同时处理这两种错误。

##### 区分故障与处理设备丢失

各调用的说明列出了抛出异常的条件。要集中处理同类故障，可以捕获它们的共同基类。表中箭头指向直接基类。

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
| `ImageOpenError` → `ImageError` | 无法打开图像来源。 |
| `ImageDecodeError` → `ImageError` | 图像解码或转换失败。 |
| `ImageFormatError` → `ImageError` | 图像尺寸超出可支持的表示范围。 |
| `VulkanError` → `GraphicsError` | Vulkan 操作失败，保留原始结果码。 |
| `DeviceLostError` → `VulkanError` | Vulkan 报告图形设备丢失。该设备上的资源已无法提交工作。 |

遇到 `DeviceLostError` 后，先销毁受影响的窗口，再以空设备选项创建窗口。在新设备上重新创建纹理和着色器，并为每个新画布重新准备字形。

##### 读取诊断与原生错误码

记录日志时先取 `what()` 的诊断消息。排查原生调用失败时，还可用 `WindowError::GetCode()` 读取 GLFW 错误码，或用 `VulkanError::GetResult()` 读取 Vulkan 结果码。

| 接口 | 调用说明 |
| --- | --- |
| `const char* Error::what() const noexcept` | 返回诊断消息。有清理过程的补充信息时一并返回。 |
| `WindowError(const std::string& message, int code = 0)` | 构造带可选原始 GLFW 错误码的异常，错误码类型为 `int`。 |
| `int WindowError::GetCode() const noexcept` | 返回保存的 GLFW 错误码。零表示未提供 GLFW 结果。 |
| `VulkanError(const std::string& message, std::int32_t result)` | 构造带原始 `VkResult` 的异常，结果码存为 `std::int32_t`。 |
| `std::int32_t VulkanError::GetResult() const noexcept` | 返回保存的 Vulkan 结果。`DeviceLostError` 通过继承提供同一访问函数。 |
| `DeviceLostError(const std::string& message, std::int32_t result)` | 使用传入的消息和 Vulkan 结果构造设备丢失异常。 |

只保存消息的异常类提供 `explicit T(const std::string& message)` 和 `explicit T(const char* message)`，其中 `T` 为异常类名。`ShaderError` 仅声明 `explicit ShaderError(const std::string& message)`。
