# vk_window_lib API

English · [中文](#中文)

A `Window` owns the `Canvas` you draw on and the `Input` you read. `Application` dispatches events for all open windows. Link your C++20 application to the CMake target `vk_window_lib::vk_window_lib`.

C++ types and functions belong to the `vk_window_lib` namespace. Tables show member signatures in the scope of their class. [Build and installation](../README.md#install-and-link)

`vk_window_lib`<br>
`├──` [Version and error conventions](#version-and-error-conventions)<br>
`│   ├──` [Query the library version](#query-the-library-version) · `kVersion`, `kVersionString`<br>
`│   └──` [Recognize library exceptions](#recognize-library-exceptions) · `Error`, `ArgumentError`, `StateError`<br>
`├──` [Geometry and colors](#geometry-and-colors)<br>
`│   ├──` [Points, rectangles and pixels](#points-rectangles-and-pixels) · `Point`, `Rect`, `PixelRegion`<br>
`│   ├──` [Colors and palette](#colors-and-palette) · `Color`, `MakeColor`<br>
`│   └──` [Build and apply transforms](#build-and-apply-transforms) · `Transform2D`<br>
`├──` [Runtime and windows](#runtime-and-windows)<br>
`│   ├──` [Ownership and threads](#ownership-and-threads) · `Application`, `Window`<br>
`│   ├──` [Clock and primary display](#clock-and-primary-display) · `Now`, `GetPrimaryWorkArea`, `GetPrimaryRefreshRate`<br>
`│   ├──` [Create and configure a window](#create-and-configure-a-window) · `Window::Options`, `GetCanvas`, `GetInput`<br>
`│   ├──` [Position, size and scale](#position-size-and-scale) · `Move`, `Resize`, `GetDisplayScale`<br>
`│   ├──` [Visibility and focus](#visibility-and-focus) · `Show`, `Focus`, `Minimize`<br>
`│   └──` [Title bar and native backdrop](#title-bar-and-native-backdrop) · `SetTitlebarRegion`, `SetBackdrop`<br>
`├──` [Event loop and input](#event-loop-and-input)<br>
`│   ├──` [Run the event loop](#run-the-event-loop) · `Run`, `PumpEvents`, `WaitEvents`<br>
`│   ├──` [Read the event queue](#read-the-event-queue) · `NextEvent`, `RequestClose`, `GetDroppedEventCount`<br>
`│   ├──` [Keys and mouse buttons](#keys-and-mouse-buttons) · `IsKeyDown`, `GetState`<br>
`│   ├──` [Pointer and scrolling](#pointer-and-scrolling) · `GetMousePosition`, `GetScrollDelta`<br>
`│   └──` [Read committed text](#read-committed-text) · `GetTextInput`, `TextInput`<br>
`├──` [Window frames and shapes](#window-frames-and-shapes)<br>
`│   ├──` [Start and finish window frames](#start-and-finish-window-frames) · `Redraw`, `Present`, `RedrawRegion`<br>
`│   ├──` [Fills and outlines](#fills-and-outlines) · `DrawRect`, `DrawRoundedOutline`, `DrawCircle`<br>
`│   ├──` [Transform and clip the canvas](#transform-and-clip-the-canvas) · `PushTransform`, `SetScissor`, `ClearRect`<br>
`│   └──` [Draw at the pointer](#draw-at-the-pointer) · `GetMousePosition`, `DrawCircle`<br>
`├──` [Text rendering](#text-rendering)<br>
`│   ├──` [Choose a font and prepare glyphs](#choose-a-font-and-prepare-glyphs) · `CacheText`, `IsFontCached`, `RemoveTextCache`<br>
`│   └──` [Measure and draw text](#measure-and-draw-text) · `DrawText`, `MeasureText`<br>
`├──` [Graphics devices and textures](#graphics-devices-and-textures)<br>
`│   ├──` [Obtain and share a device](#obtain-and-share-a-device) · `GetDevice`, `IsSameDevice`, `GetStatus`<br>
`│   ├──` [Create, load and update textures](#create-load-and-update-textures) · `CreateTexture`, `LoadTexture`, `Update`<br>
`│   ├──` [Sample a texture](#sample-a-texture) · `DrawTexture`, `TextureOptions`<br>
`│   └──` [Decode images in the background](#decode-images-in-the-background) · `Texture::LoadTask`<br>
`├──` [Render targets and shaders](#render-targets-and-shaders)<br>
`│   ├──` [Render to a texture](#render-to-a-texture) · `CreateRenderTexture`, `RedrawTexture`<br>
`│   └──` [Compile and draw with a shader](#compile-and-draw-with-a-shader) · `CreateShader`, `DrawShader`<br>
`└──` [Inspect frames and diagnose failures](#inspect-frames-and-diagnose-failures)<br>
`    ├──` [Read pixels and draw counters](#read-pixels-and-draw-counters) · `ReadPixels`, `GetStats`<br>
`    ├──` [Check resource ownership and uploads](#check-resource-ownership-and-uploads) · `CanUse`, `GetUploadStats`<br>
`    ├──` [Identify failures and recover from device loss](#identify-failures-and-recover-from-device-loss) · `FontError`, `ImageError`, `DeviceLostError`<br>
`    └──` [Read diagnostics and native codes](#read-diagnostics-and-native-codes) · `what`, `GetCode`, `GetResult`

### Version and error conventions

The headers identify the version you are compiling against. Library exceptions share the `Error` base class, so one handler can report failures from different calls.

[version.hpp](../include/vk_window_lib/version.hpp) · [errors.hpp](../include/vk_window_lib/errors.hpp)

#### Query the library version

Use `kVersionString` in an About dialog or a log. For a compile-time check, compare `kVersion` or use the individual version macros in a preprocessor condition.

| Symbol | Meaning |
| --- | --- |
| `kVersionString` | Compile-time `std::string_view` in `major.minor.patch` form. |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | Compile-time integer version components for preprocessor checks. |
| `kVersion` | Compile-time `std::uint32_t` encoded as `major * 10000 + minor * 100 + patch`. |

#### Recognize library exceptions

Catch `const vk_window_lib::Error&` for a library failure and read its `what()` message. Standard exceptions such as allocation failures can also propagate. The arrow points from an exception to its direct base.

| Error type and direct base | Description |
| --- | --- |
| `Error` → `std::runtime_error` | Common library exception base. |
| `UsageError` → `Error` | Invalid API arguments, state or calling order. |
| `ArgumentError` → `UsageError` | A parameter is invalid or outside its accepted range. |
| `StateError` → `UsageError` | The operation is unavailable in the current object or frame state. |
| `ThreadError` → `UsageError` | The caller is on a thread other than the required owner. |

### Geometry and colors

Points, rectangles, colors and transforms are values you can prepare before opening a window. For example, a button can use the same rectangle for layout and pointer hit testing.

[types.hpp](../include/vk_window_lib/types.hpp) · [color_palette.hpp](../include/vk_window_lib/color_palette.hpp)

#### Points, rectangles and pixels

Content coordinates start at the top left, with X increasing rightward and Y downward. Layout, text and drawing geometry use logical points. The top left of a window uses screen logical coordinates, which can be negative.

The drawing surface converts logical points to physical pixels using the display scale. Framebuffer dimensions, texture regions and pixel readback use physical pixels.

| Value type | Coordinates and defaults |
| --- | --- |
| `Point` | `float x` and `y`. The receiving API determines their units. |
| `Size` | `float width` and `height` in logical points. Both default to zero. |
| `Rect` | Float rectangle with top-left `x`, `y` and spans `w`, `h`. |
| `PixelSize` | `int width` and `height` in physical pixels. Both default to zero. |
| `PixelRegion` | Integer rectangle with `x`, `y`, `width`, `height`, all defaulting to zero. The left and top edges are included and the right and bottom edges are excluded. |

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

#### Colors and palette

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

#### Build and apply transforms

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

### Runtime and windows

A default `Window` opens a native window. Choose its initial size and appearance at construction. Once it is open, you can move, resize, show or hide it through the same object.

[application.hpp](../include/vk_window_lib/application.hpp) · [window.hpp](../include/vk_window_lib/window.hpp)

#### Ownership and threads

`Application` and `Window` each hold a reference to the native runtime. Constructing the first owner initializes it, and destroying the last owner releases it. A window can start the runtime on its own.

Create, use and destroy these objects on the main thread. Both classes disable copying and moving. If a native callback requests closure, destroy the window after event dispatch returns.

| `Application` member | Behavior |
| --- | --- |
| `Application()` | Acquires the runtime on the main thread, initializing it if needed. |
| `~Application()` | Releases its runtime reference. Destruction on another thread or during native dispatch terminates the process. |

The default macOS build links MoltenVK directly. Configuring with `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` selects the Vulkan loader and requires an installed MoltenVK ICD at runtime. Windows uses the Vulkan loader and the installed GPU driver. [Build dependencies](../README.md#run-game-of-life)

#### Clock and primary display

Once the runtime is initialized, subtract two `Now()` readings to measure elapsed seconds. `GetPrimaryWorkArea()` gives you the usable rectangle for placing a window on the primary display.

| `Application` member | Behavior |
| --- | --- |
| `static double Now()` | Static query of the initialized runtime clock in seconds, suitable for interval measurements. |
| `static Rect GetPrimaryWorkArea()` | Static query of the primary screen’s usable rectangle in screen logical points. Throws `WindowError` if unavailable or invalid. |
| `static std::optional<int> GetPrimaryRefreshRate()` | Returns the primary display mode’s refresh rate in hertz. An absent monitor or mode yields an empty value when the backend reports no error. A native query error throws `WindowError`. |

#### Create and configure a window

Construct `Window` with no arguments for the defaults, or pass `Window::Options` to choose the initial settings. The window owns its `Canvas` and `Input`. References borrowed from the window expire when it is destroyed.

A frame is the interval during which the canvas records drawing commands. The canvas is idle immediately after window creation and between frames.

| `Window` member | Behavior |
| --- | --- |
| `Window()` | Creates a window with default `Options`. |
| `explicit Window(const Options& options)` | Validates options and creates native and drawing resources. Invalid options raise `UsageError` subclasses. |
| `~Window()` | Releases drawing resources before the native window. Destruction during native dispatch or on a different thread terminates the process. |
| `Canvas& GetCanvas() noexcept`<br>`const Canvas& GetCanvas() const noexcept` | Borrows the window’s drawing interface. The const overload returns `const Canvas&`. |
| `Input& GetInput() noexcept`<br>`const Input& GetInput() const noexcept` | Borrows the window’s input interface. The const overload returns `const Input&`. |
| `GraphicsDevice GetDevice() const` | Returns a shared handle to the graphics device that owns this window’s GPU resources. |
| `void* GetNativeHandle() const` | Returns a borrowed `NSWindow*` on macOS or `HWND` on Windows as `void*`. Its lifetime is bounded by this window. |

**`Window::Options` at construction**

An ordinary window shows its native background before the first frame. Setting `transparent = true` gives it a clear native background.

| Field and default | Description |
| --- | --- |
| `int width = 800`, `int height = 450` | Initial content size in logical points. Both must be positive and within `size_limits`. |
| `std::string title = "VK Window Lib Demo"` | Initial system title. Embedded NUL is invalid. |
| `std::optional<Point> position = std::nullopt` | Optional screen logical top-left of the content area. When set, components must be finite and representable as integers and are truncated toward zero. When empty, the system chooses the position. |
| `SizeLimits size_limits{}` | Size constraints for interactive and programmatic resizing. |
| `bool resizable = true` | Enables resizing from the window edges. |
| `bool allow_fullscreen = true` | Enables the system window button’s fullscreen action. |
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
| `Rect titlebar_region{}` | Initial custom title bar hit region in content coordinates. All components must be finite. A nonpositive width or height disables it. |
| `bool shadow = true` | Enables the native outer window shadow. |
| `bool transparent = false` | Lets transparent framebuffer pixels reveal what is behind the content. |
| `Backdrop backdrop{}` | Initial native backdrop configuration. The default material is `None`. Any other material requires `transparent = true` or construction raises `ArgumentError`. |
| `bool vsync = true` | Uses FIFO presentation. When false, prefers immediate presentation with FIFO as fallback. |
| `Canvas::Font font{}` | Per-window font settings. An empty path selects the system UI font. The font fields and defaults follow the options table. |
| `GraphicsDevice device{}` | Explicit shared device. An empty handle lets the runtime reuse a usable device or create one. |
| `std::size_t event_queue_capacity = 4096` | Maximum number of pending events for this window. Must be positive. The default holds 4096 events. |

**`Window::SizeLimits`**

| Field | Description |
| --- | --- |
| `std::optional<Extent> minimum` | Optional minimum content size, specified as a width and height in whole logical points. |
| `std::optional<Extent> maximum` | Optional maximum content size in the same units. |

Each optional `Window::SizeLimits::Extent` specifies both width and height as positive integers in logical points. With both bounds set, each maximum must be at least its corresponding minimum. Invalid bounds raise `ArgumentError`.

| `Canvas::Font` field and default | Description |
| --- | --- |
| `std::string path` | Optional font file path. An empty path selects the system UI font. An explicit path that fails to load raises `FontLoadError` when the font is loaded. NUL is invalid. |
| `int atlas_size = 1024` | Edge length of one square, single-channel atlas page in pixels. Minimum 16. |
| `bool eager = false` | Set true to load the font when constructing the window. Otherwise the font loads when first needed. |

#### Position, size and scale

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

On Windows, client coordinates use the current window DPI divided by 96. For example, 800 logical points correspond to 1200 framebuffer pixels at 150%. Screen coordinates use the primary monitor scale across the virtual desktop so that `Move`, `GetPosition` and move notifications use one continuous coordinate system. A maximized Win32 window remains windowed. Its standard caption has no system fullscreen action.

For example, `window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});` sets both bounds. Passing `{}` clears them.

#### Visibility and focus

Call `Show(false)` to show a tool window without taking keyboard focus. A later `Focus()` can activate it while it is visible.

| `Window` member | Behavior |
| --- | --- |
| `void Show(bool activate = true)` | While idle, shows the window. Activating a minimized window restores it first. Pass false to show without requesting focus. |
| `void Hide()` | While idle, hides the window. |
| `bool IsVisible() const` | Reports whether the window is shown. |
| `void Focus()` | Requests focus for a visible window. A hidden window raises `StateError`. |
| `bool IsFocused() const` | Reports whether the window has keyboard focus. |
| `void RequestAttention()` | Requests a one-time system attention prompt. |
| `void Minimize()` | While idle, minimizes the window. |
| `bool IsMinimized() const` | Reports whether the window is minimized. |
| `void Maximize()` | While idle, maximizes a resizable window in windowed mode. |
| `bool IsMaximized() const` | Reports whether the window is maximized. |
| `void Restore()` | While idle, restores the window from minimized or maximized state. |
| `bool IsFullscreen() const` | Reports whether the window is in system fullscreen mode. |
| `void SetFloating(bool enabled)` | Switches between normal and floating window levels. |
| `bool IsFloating() const` | Reports whether the window is at the floating level. |
| `void SetMousePassthrough(bool enabled)` | Chooses whether pointer input reaches the windows below. |
| `bool IsMousePassthrough() const` | Reports whether pointer input passes through the window. |

#### Title bar and native backdrop

For a custom title bar, pass the draggable part of the content area to `SetTitlebarRegion`. The system handles native dragging and title-bar double clicks inside that rectangle.

| `Window` member | Behavior |
| --- | --- |
| `void SetTitle(std::string_view title)` | Copies the system title. Raises `ArgumentError` on embedded NUL. |
| `void SetTitlebarRegion(Rect region)` | Updates the custom title bar hit region in logical content coordinates for native dragging and title bar double-click actions. A nonpositive extent disables it. All components must be finite. |
| `Rect GetTitlebarRegion() const` | Returns the current custom title bar hit region. |

At window construction, set `transparent = true` to allow a native material behind the content. `Window::Options::backdrop` sets the initial material. The methods below change it on an existing window.

| `Window` member | Behavior |
| --- | --- |
| `void SetBackdrop(const Backdrop& options)` | While idle, changes the native backdrop. Non-`None` requires a transparent framebuffer enabled when the window was created. Failed native creation keeps the previous effect. |
| `Backdrop GetBackdrop() const` | Returns the current requested backdrop configuration. |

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

On Windows 11 build 22621 and later, the DWM system backdrop uses Desktop Acrylic for `Glass`, `Menu`, `Popover` and `ToolTip`, and Mica for the other enabled materials. DWM controls activation, mask shape, tint and interaction. An unavailable DWM backdrop raises `WindowError` and preserves the previous request. Transparent presentation requires desktop composition and compatible swapchain alpha support. Missing support raises `SurfaceError` during window creation or frame acquisition.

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

### Event loop and input

Each window has an event queue and an input snapshot. Read the queue when the order of clicks, keystrokes or close requests matters. Read the snapshot to find out which controls are held during the current iteration.

[application.hpp](../include/vk_window_lib/application.hpp) · [input.hpp](../include/vk_window_lib/input.hpp)

#### Run the event loop

`Application::Run` publishes input for all windows, then calls your frame callback. Return `false` to end the loop. In a loop you write yourself, call `PumpEvents()` once per iteration. With no windows, the caller supplies the stop condition.

| `Application` member | Behavior |
| --- | --- |
| `void Run(const std::function<bool()>& frame)` | Runs a frame callback on the main thread after each `PumpEvents()` call. The callback decides when to stop by returning false. An empty callback raises `ArgumentError`. Use one callback for all windows. Drawing, skipping a redraw or presenting another window leaves the current input snapshot available until the next `PumpEvents()` call. |
| `void PumpEvents()` | Pumps native events, publishes snapshots for all windows and synchronizes drawing sizes. Callback exceptions are rethrown after publication. Recursive dispatch raises `UsageError`. |
| `void WaitEvents() const` | Blocks until native events arrive. Call outside dispatch. A subsequent `PumpEvents()` publishes the snapshot. |
| `void WaitEvents(double seconds) const` | Timed wait with the same publication behavior. The timeout must be finite and positive, in seconds. |
| `static void Wake() noexcept` | Static, nonthrowing wake-up for a running event loop. May be called from a worker thread. |

Pump or wait between frames. A wait can enqueue native events. Pump again to publish the next input snapshot.

#### Read the event queue

`Input` is the noncopyable, nonmovable interface borrowed from `Window::GetInput()`. Native callbacks enqueue notifications during `Application::PumpEvents()`, `WaitEvents()` or window operations. `PumpEvents()` publishes a separate snapshot of keys, buttons, text and scroll for each window. Draining the queue does not consume the snapshot.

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

Handle `CloseRequested` in the target window’s event loop. The close button targets one window. The macOS Quit command (⌘Q) requests closure of every open window. The application decides which windows to close and whether its loop should end.

| `Window` member | Behavior |
| --- | --- |
| `void RequestClose()` | Requests closure and wakes the event loop. If the queue already ends in `CloseRequested`, that event covers both requests. The caller decides whether to hide or destroy the window. |

#### Keys and mouse buttons

To trigger a shortcut once, check `IsKeyPressed`. For movement that continues while a key is held, check `IsKeyDown` each iteration. `GetState` returns the held, pressed and released flags together when you need all three.

| Type | Description |
| --- | --- |
| `Input::Key` | Physical key positions named for the standard US keyboard layout, covering A–Z, `Zero` through `Nine`, F1–F12, navigation, editing, punctuation and separate left/right modifier keys. Use them for shortcuts and state. Use committed text for characters. `Count` is a range sentinel. |
| `Input::MouseButton` | `Left`, `Right` and `Middle` identify buttons. `Count` is a range sentinel. |
| `Input::State` | `down` reports whether the control is held at publication. `pressed` and `released` report edges since the prior publication and can both be true in the same snapshot. All three default to false. |

`Input::Key::None` and `Input::MouseButton::None` mark absent event payloads. Both `None` and `Count` are invalid for state queries.

| `Input` member | Behavior |
| --- | --- |
| `bool IsKeyPressed(Key key) const` | A press occurred during the snapshot interval. |
| `bool IsKeyReleased(Key key) const` | A release occurred during the snapshot interval. |
| `bool IsKeyDown(Key key) const` | Held at publication. |
| `bool IsKeyUp(Key key) const` | Released at publication (`down == false`). |
| `bool IsMouseButtonPressed(MouseButton button) const` | A press occurred during the snapshot interval. |
| `bool IsMouseButtonReleased(MouseButton button) const` | A release occurred during the snapshot interval. |
| `bool IsMouseButtonDown(MouseButton button) const` | Held at publication. |
| `bool IsMouseButtonUp(MouseButton button) const` | Released at publication (`down == false`). |
| `State GetState(Key key) const` | Returns the key’s held and edge flags from the latest snapshot. |
| `State GetState(MouseButton button) const` | Returns the corresponding mouse button flags. |

| Key group | Identifiers |
| --- | --- |
| Letters | `A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `I`, `J`, `K`, `L`, `M`, `N`, `O`, `P`, `Q`, `R`, `S`, `T`, `U`, `V`, `W`, `X`, `Y`, `Z` |
| Digits | `Zero`, `One`, `Two`, `Three`, `Four`, `Five`, `Six`, `Seven`, `Eight`, `Nine` |
| Function keys | `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12` |
| Control and navigation | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| Modifiers | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| Punctuation | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

#### Pointer and scrolling

`GetMousePosition()` uses the same logical coordinates as the canvas. For a position in physical pixels, use `GetMousePixelPosition()`. Both positions are relative to the top left of the content area.

| `Input` member | Behavior |
| --- | --- |
| `bool IsHovered() const` | Queries whether the pointer currently lies over the window’s content area. |
| `Point GetMousePosition() const` | Queries the current pointer relative to the content area’s top left in logical points. Values may lie outside the content area. |
| `Point GetMousePixelPosition() const` | Applies the current display scale to the logical pointer position. The returned pixel coordinates may be fractional. |
| `ScrollDelta GetScrollDelta() const` | Each snapshot accumulates both axes separately in `precise_points` (logical points) and `wheel_steps` (ordinary wheel steps). Both start at zero for the next snapshot. Individual `Scroll` events preserve arrival order. |

`Input::ScrollDelta` contains two `Point` totals, `precise_points` and `wheel_steps`. The queued `Scroll` events carry individual deltas in arrival order.

#### Read committed text

Read `GetTextInput()` to collect committed UTF-8 text, including characters entered through an input method. A text field can keep a `std::string value` between iterations and call `value.append(window.GetInput().GetTextInput());` in the frame callback.

| `Input` member | Behavior |
| --- | --- |
| `std::string_view GetTextInput() const` | Borrows committed UTF-8 text from the last published snapshot, including repeated input. `size()` counts bytes. Copy or append the text before the next `PumpEvents()` or window destruction. Individual `TextInput` events carry one `char32_t` code point. |

In the `NextEvent()` loop that handles keys and clicks, read `event->codepoint` when `event->type` is `Input::Event::Type::TextInput`. A committed character can reach the application through either interface. Choose one source for appending text so that a character is inserted once.

### Window frames and shapes

Draw on the canvas borrowed from the window. `Redraw` starts a new frame, drawing calls record its contents, and `Present` submits it. When only part of a previously presented window needs updating, you can redraw just that rectangle.

[drawing.hpp](../include/vk_window_lib/drawing.hpp) · [window.hpp](../include/vk_window_lib/window.hpp)

#### Start and finish window frames

Borrow the window’s `Canvas` with `GetCanvas()`. It is neither copyable nor movable. During an active frame, drawing commands take effect in paint order and colors blend in linear space with premultiplied alpha. An invalid drawing argument rolls back that call. Other recording failures can cancel the whole frame.

| `Canvas` member | Behavior |
| --- | --- |
| `bool Redraw()`<br>`bool Redraw(Color background)` | Begins a full frame, resets transform and clipping, and fills with the supplied background. Omitting the color reads the native window’s background in its current appearance on each redraw. A transparent window has a clear native background. Returns false when temporarily unavailable. |
| `RegionRedrawResult RedrawRegion(Rect region)`<br>`RegionRedrawResult RedrawRegion(Rect region, Color background)` | Starts a partial redraw in logical coordinates, preserving pixels outside the region. Omitting the color uses the current native background. See the results below. |
| `PresentResult Present()` | `Presented` means the queue accepted the window frame. `Retry` means the swapchain was out of date and a full `Redraw()` should be scheduled. Other submission or presentation failures throw. The frame ends in all cases. |
| `void CancelDrawing() noexcept` | Discards unsubmitted work. Safe to call while idle and safe to repeat. The next partial redraw may require a new full frame first. |
| `bool IsDrawingUsable() const noexcept` | Nonthrowing query of drawing backend health. |

When `Redraw()` returns true, the frame is open. End it with `Present()` or `CancelDrawing()`. For a partial redraw, check the result of `RedrawRegion` before recording any drawing, transform or clipping commands.

| `Canvas::RegionRedrawResult` | Caller action |
| --- | --- |
| `Started` | Draw the region, then call `Present()` or `CancelDrawing()`. Only this result opens a frame. |
| `Empty` | Drop this request. The region has zero extent or covers no pixels after clipping to an available target. |
| `NeedsFullRedraw` | Schedule a full `Redraw()`. The region has pixels but there is no valid frame to preserve, for example after a resize. |
| `Retry` | Keep the request and try again when the window can draw. |

If `Present()` returns `Retry`, keep the request pending until a full frame is presented. During an interactive resize, the window can call back synchronously so you can paint at the new size.

| `Window` member | Behavior |
| --- | --- |
| `void SetLiveResizeCallback(std::function<void()> callback)` | Sets a synchronous native interactive-resize callback. Pass an empty function to clear it. Finish or cancel any frame before returning. Exceptions cancel the frame and are rethrown by a later `Application::PumpEvents()`. Replacing a running callback affects subsequent events. |

#### Fills and outlines

A rectangle can have a fill, an inward border or both. For a rounded rectangle, pass one radius to use at all four corners, or specify each corner separately.

| `Canvas` member | Behavior |
| --- | --- |
| `void DrawRect(Rect rect, Color fill, Border border = {color_transparent, 0})` | Fills a rectangle. A positive `border.width` draws an inward border of that logical width. |
| `void DrawRoundedRect(Rect rect, float radius, Color fill, Border border = {color_transparent, 0})` | Draws a filled rectangle with one radius for all four corners and an optional inward border. |
| `void DrawRoundedRect(Rect rect, CornerRadii radii, Color fill, Border border = {color_transparent, 0})` | Takes a `CornerRadii` so each corner has its own radius. |
| `void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1)` | Draws only the inward outline with a uniform corner radius. The default width is one logical point. |
| `void DrawRoundedOutline(Rect rect, CornerRadii radii, Color color, float thickness = 1)` | Draws the inward outline with four independent corner radii. |
| `void DrawCircle(Point center, float radius, Color color)` | Draws a filled circle. The center and radius retain logical subpixel precision. |
| `void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1)` | Draws an inward stroke. Zero thickness skips drawing and a thickness reaching the radius fills the circle. |
| `void DrawLine(Point from, Point to, Color color, float thickness = 1)` | Draws a round-capped segment. `thickness` is the full width. Identical endpoints produce a round dot. |
| `void DrawTriangle(Point a, Point b, Point c, Color color)` | Draws an antialiased filled triangle. Collinear vertices produce no coverage. |

`Canvas::CornerRadii` stores `top_left`, `top_right`, `bottom_right` and `bottom_left` in clockwise order, in logical points. Each defaults to zero. Geometry and transformed coordinates must be finite and representable.

`Canvas::Border` contains `color` (default `color_transparent`) and inward `width` in logical points (default 1). Omit the border for fill only. Passing `{.color = outline}` draws a one-point border.

With an identity transform, rectangles and rounded outlines snap each edge to the nearest physical pixel. Other transforms retain subpixel coordinates. Rectangle fills extend through the inward border. A translucent border blends over the fill, and a fully transparent border shows the fill up to the outer edge.

| Parameter (other arguments valid) | Zero | Negative |
| --- | --- | --- |
| Width or height for `DrawRect`, `DrawRoundedRect` and `DrawRoundedOutline` | Skips drawing | Skips drawing |
| Rectangle border width / corner radius | Omits the border / makes the corner square | Treated as zero |
| Line thickness | Skips drawing | Skips drawing |
| Circle radius / circle outline thickness | Skips drawing | Throws `ArgumentError` |

#### Transform and clip the canvas

A transform maps subsequent drawing from local coordinates onto the canvas. The clip rectangle always uses the drawing target’s logical coordinates. For example, you can keep a list’s clip fixed while translating its rows as the list scrolls.

| `Canvas` member | Behavior |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | Saves the current transform and right-multiplies it by the supplied transform. Translations are in logical points. |
| `Transform2D GetTransform() const` | Returns the current transform, initially identity in each frame. |
| `void PopTransform()` | Restores the last saved transform. An empty stack raises `StateError`. |
| `void ResetTransform()` | Clears the saved transform stack and restores identity. |
| `void SetScissor(Rect rect)` | Replaces the current clip within the frame’s redraw region. The rectangle uses target logical coordinates, independent of the transform. An empty clip excludes all drawing. |
| `void PushScissor(Rect rect)` | Saves the current clip and intersects it with the supplied target-coordinate rectangle. |
| `void PopScissor()` | Restores the last saved clip. An empty stack raises `StateError`. |
| `void ClearScissor()` | Restores the frame’s redraw region as the current clip and retains saved clips on the stack. |
| `void ClearRect(Rect rect)` | Writes transparent black to the intersection of the rectangle and the redraw region. The rectangle uses target coordinates and ignores the transform and user clip. |

| Parameter (other arguments valid) | Zero | Negative |
| --- | --- | --- |
| Width or height for `ClearRect` / `RedrawRegion` | Clears no pixels / returns `Empty` | Throws `ArgumentError` |
| Width or height for `SetScissor` / `PushScissor` | Sets an empty clip | Throws `ArgumentError` |

#### Draw at the pointer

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

        if (input.IsKeyPressed(vk_window_lib::Input::Key::Escape)) return false;

        while (const auto event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        auto& canvas = window.GetCanvas();
        constexpr double retry_delay = 1.0 / 60.0;

        if (!canvas.Redraw())
        {
            application.WaitEvents(retry_delay);
            return true;
        }

        if (input.IsMouseButtonDown(vk_window_lib::Input::MouseButton::Left))
        {
            canvas.DrawCircle(input.GetMousePosition(), 10, vk_window_lib::color_blue);
        }

        if (canvas.Present() == vk_window_lib::Canvas::PresentResult::Retry) application.WaitEvents(retry_delay);

        return true;
    });
}
```

### Text rendering

Text rendering has two steps. Prepare the glyphs on an idle canvas with `CacheText`, then draw the text in an active frame with `DrawText`. Each window keeps its own glyph cache.

[drawing.hpp](../include/vk_window_lib/drawing.hpp)

#### Choose a font and prepare glyphs

Set `Window::Options::font` before constructing the window. Its `path` selects a font file or the system UI font, `atlas_size` sets the page size and `eager` chooses when to load the font. Once the window exists, prepare the text on its own canvas while idle.

| `Canvas` member | Behavior |
| --- | --- |
| `void CacheText(std::string_view text, float font_size)` | While idle, prepares codepoint glyphs, shaped glyphs and subpixel phases for the whole UTF-8 run. Throws `FontCapacityError` if a glyph bitmap cannot fit on a single page or the font face limit is reached. Failed preparation preserves the previously published cache. |
| `bool IsFontCached(std::string_view text, float font_size)` | While idle, checks that all glyphs are prepared for the run. Empty text returns true with a valid size. |
| `void RemoveTextCache(std::string_view text, float font_size)` | While idle, removes the run’s glyph keys at that pixel size. Other runs sharing those keys are affected. Removing all keys for the size releases its atlas pages. Partial removal leaves the page packing intact. |

Cache the complete text at its intended size. The required keys include code points, shaped glyphs and the line-break marker for multiline text. Preparing the whole run also covers ligatures, contextual forms and fallback faces. Text that uses only cached keys can reuse them, as the demo does for decimal digits.

The cache uses a pixel size of `floor(font_size × display_scale + 0.5)`, from 1 through 16384. This size is checked even for empty text. When the display scale changes, check or prepare the run again if its pixel size has changed.

Atlas pages are allocated as needed. Caching another run or pixel font size preserves all existing glyphs. Each size keeps its atlas until all its cached keys are explicitly removed or the window is destroyed.

For an editable field, keep `std::string value` and the logical `font_size` between frames. With `input` and `canvas` borrowed from the window, append the committed text and cache the edited run before starting the next draw.

```cpp
if (const auto typed = input.GetTextInput(); !typed.empty())
{
    value.append(typed);
    canvas.CacheText(value, font_size);
}
```

#### Measure and draw text

Measure text while the canvas is idle and draw the prepared run during a frame. Use the advance width to position the next label. When alignment depends on the visible glyphs, cache them first and pass `include_ink = true` to `MeasureText`.

| `Canvas` member | Behavior |
| --- | --- |
| `TextMetrics MeasureText(std::string_view text, float font_size, bool include_ink = false)` | While idle, measures one line in logical points. Set `include_ink` to request ink bounds after caching the glyphs. |
| `void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Align align = Align::Left, float line_spacing = 1)` | Draws prepared UTF-8 in the active frame. Checks every line before recording any part of the run and raises `FontUsageError` for missing glyphs, even for transparent or clipped text. Drawing never rasterizes or caches missing glyphs. `top_left` is the origin of the first line’s alignment span. Each line aligns within `alignment_width` logical points. Only explicit newlines start a new line. Use the scissor to clip text. Newlines advance by `(ascent + descent + line_gap) × line_spacing`. Spacing must be finite and positive. |

`Canvas::Align` sets horizontal placement for each line independently. `Left` aligns to the left boundary, `Center` centers the line and `Right` aligns to the right boundary.

| `Canvas::TextMetrics` field | Description |
| --- | --- |
| `float width = 0.0f` | Advance width of the line in logical points. |
| `float ascent = 0.0f` | Ascender distance above the baseline. |
| `float descent = 0.0f` | Descender distance below the baseline. |
| `float line_gap = 0.0f` | Additional spacing between lines. |
| `float ink_top = 0.0f` | Top of visible ink relative to the baseline, positive downward. |
| `float ink_bottom = 0.0f` | Bottom of visible ink in the same coordinates. Both ink fields are zero when ink bounds are omitted or the line has no ink. |

For `CacheText`, `IsFontCached`, `RemoveTextCache` and `DrawText`, LF (`\n`) and CRLF (`\r\n`) each count as one line break and share a cache key. A standalone `\r` stays in the line. Invalid UTF-8 decodes to `U+FFFD`, which has the same explicit caching requirement as other characters. `MeasureText` measures one line.

If Windows GDI headers define the `DrawText` macro, place `#undef DrawText` after those headers to call `Canvas::DrawText`. GDI remains available through `DrawTextW` and `DrawTextA`.

### Graphics devices and textures

An image can be uploaded once and drawn in many frames. The graphics device owns its pixels. Each call on the canvas chooses where and how to draw them.

[graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp) · [drawing.hpp](../include/vk_window_lib/drawing.hpp)

#### Obtain and share a device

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

#### Create, load and update textures

Use `CreateTexture` for pixels already in memory and `LoadTexture` for an image file. Include `<vk_window_lib/texture.hpp>` when creating or receiving a `Texture`. Uploads run on the device’s owning thread. Texture dimensions and update regions use physical pixels.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | Creates an sRGB texture and uploads tightly packed straight RGBA8 from top left. Dimensions must be positive and the byte count must equal `width × height × 4`. Set the last argument to generate mipmaps. Requires a usable device and its owning thread. |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | Decodes an image file synchronously and uploads it. The decoder takes the first image, applies its orientation metadata and converts to straight sRGB RGBA8. Requires a usable device and its owning thread. |

`Texture` is a shared handle to GPU pixels and their creating device. Copying shares both the pixels and later updates. Moving transfers the handle. `Reset()` and destruction release that handle’s references. Pending drawing work can retain the resources until it completes.

| `Texture` member | Behavior |
| --- | --- |
| `Texture() noexcept` | Creates an empty handle. |
| `bool IsValid() const noexcept` | Checks whether this handle holds a texture resource. To inspect its device, call `GetDevice()` and query the device status. |
| `explicit operator bool() const noexcept` | Equivalent to `IsValid()`. |
| `PixelSize GetSize() const` | Returns texture dimensions in pixels. Returns a zero size for an empty handle. |
| `GraphicsDevice GetDevice() const noexcept` | Returns a shared device handle by value. An empty texture yields an empty device. The returned handle can outlive the texture. |
| `void Update(PixelRegion region, std::span<const std::uint8_t> rgba8)` | Replaces a nonempty `PixelRegion` within the texture with exactly `region.width × region.height × 4` tightly packed RGBA8 bytes from its top left. Rebuilds mipmaps when present. Requires the owning thread and waits for the device to become idle before uploading. Draws of this texture in any frame awaiting submission will sample the updated pixels. An invalid handle, region or byte count raises `UsageError`. |
| `void Reset() noexcept` | Releases this handle’s texture and device references and leaves it empty. |

#### Sample a texture

In an active frame, `DrawTexture(destination, texture)` draws the whole image into a rectangle in logical points. The texture must belong to the window’s device. By default the canvas uses linear filtering and a white tint.

| `Canvas` member | Behavior |
| --- | --- |
| `void DrawTexture(Rect destination, const Texture& texture)` | Draws the whole texture with default options. |
| `void DrawTexture(Rect destination, const Texture& texture, const TextureOptions& options)` | Pass named fields, for example `{.filter = vk_window_lib::Canvas::Filter::Nearest}`. |

For a sprite sheet, set `source_pixels` to the frame you want in texture pixels. For pixel art, choose `Canvas::Filter::Nearest` to keep the edges sharp when scaling up.

| Field | Meaning |
| --- | --- |
| `std::optional<Rect> source_pixels{}` | Optional floating-point source rectangle in texture pixels. Empty selects the whole texture. A positive rectangle must fit inside the texture. A nonpositive span skips drawing. |
| `float rotation_degrees = 0.0f` | Clockwise rotation around the destination center. Defaults to zero. |
| `Filter filter = Filter::Linear` | Defaults to `Canvas::Filter::Linear`. Use `Canvas::Filter::Nearest` for nearest-neighbor sampling. Other enum values raise `ArgumentError`. |
| `Color tint = color_white` | Straight sRGB multiplier for color and opacity. Defaults to `color_white`. |

Both overloads retain a reference to the texture. An `Update()` before `Present()` affects earlier draws of that texture in the same frame. To show two versions in one frame, create two independent textures. Copied handles share their pixels.

#### Decode images in the background

Start a `Texture::LoadTask` to decode an image in the background. The task is move-only. When you take the result on the device’s owning thread, the pixels are uploaded to the GPU. Use `Wait` when you need the texture immediately, or poll `TryTake` from the event loop while other work continues.

| `Texture::LoadTask` member | Behavior |
| --- | --- |
| `LoadTask() noexcept` | Creates an empty task. |
| `LoadTask(LoadTask&& other) noexcept` | Transfers ownership from `other` and leaves it empty. |
| `LoadTask& operator=(LoadTask&& other) noexcept` | Replaces the current task by transferring ownership from `other`. Releasing an unfinished current task can block. |
| `~LoadTask()` | Releases the task. Destroying the last owner of an unfinished background decode can block until that decode finishes. |
| `static LoadTask Start(std::string path, bool generate_mipmaps = false)` | Static factory that starts background decoding and stores the requested mipmap policy for upload. |
| `bool IsValid() const noexcept` | Reports whether the task still holds a decode result that can be taken, including a pending decode. |
| `bool IsReady() const` | Returns true when decoding has completed, including failed decoding. An empty or consumed task raises `StateError`. The query does not wait or rethrow decode errors. |
| `Texture Wait(const GraphicsDevice& device)` | Validates the task and device, waits for decoding and uploads on the calling thread. Invalid task or device raises `StateError`. A valid but unusable device raises `DeviceUnavailableError`. Once the decode result is taken, the task is consumed even if decoding or upload throws. |
| `std::optional<Texture> TryTake(const GraphicsDevice& device)` | Returns empty only while decoding is in progress. An empty or consumed task raises `StateError`. Once ready, device validation and upload follow `Wait(device)`. |

### Render targets and shaders

To reuse a static grid or background, draw it into a texture and sample it in later frames. The same texture can serve as the input to a shader when you want to adjust its colors.

[graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp) · [shader.hpp](../include/vk_window_lib/shader.hpp) · [drawing.hpp](../include/vk_window_lib/drawing.hpp)

#### Render to a texture

A render texture is an image the canvas can draw into. Allocate it in physical pixels on the window’s device. Draw into it using the same logical coordinates as for the window.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Texture CreateRenderTexture(PixelSize size) const` | Creates a single-level GPU render target on the usable device’s owning thread. Both dimensions are positive physical pixel counts within device limits. Submit its first offscreen frame before sampling it. |

| `Canvas` member | Behavior |
| --- | --- |
| `void RedrawTexture(const Texture& target, Color background = color_transparent)` | Begins a full offscreen frame on an idle canvas, even when its window is hidden. Clears the texture, resets transforms and clipping, and uses the window’s current logical point scale and glyph cache. |

Include `<vk_window_lib/texture.hpp>`. Before starting the window’s frame callback, draw the circle into `layer` once. A successful `Present()` returns `Presented` and makes the result available for sampling. Cancelling leaves the previously submitted texture and the window canvas intact.

```cpp
auto layer = window.GetDevice().CreateRenderTexture({256, 256});
auto& canvas = window.GetCanvas();
canvas.RedrawTexture(layer);
canvas.DrawCircle({32, 32}, 16, vk_window_lib::color_white);
(void)canvas.Present();
bool dirty = true;
```

Each offscreen submission replaces the layer’s contents. To repaint the window with the same layer, draw the texture in the window callback. Keep `dirty` between iterations, set it when a repaint is requested and clear it after successful presentation.

```cpp
if (dirty && canvas.Redraw())
{
    canvas.DrawTexture({0, 0, 128, 128}, layer);
    dirty = canvas.Present() == vk_window_lib::Canvas::PresentResult::Retry;
}
```

Only a render texture can be a `RedrawTexture` target. A different device raises `DeviceMismatchError`. Until the first submission, or while any canvas is recording to that texture, `DrawTexture` raises `TextureUsageError`. A second writer and CPU `Texture::Update` on a render texture also raise `TextureUsageError`. Sampling observes updates in queue submission order.

#### Compile and draw with a shader

Implement `shade(vec2 uv)` to choose the color of each pixel in a rectangle. Compile it with `CreateShader` on the device’s owning thread and call `DrawShader` during a frame. Copies of the resulting `Shader` share the compiled pipeline on that device.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | Compiles the supplied GLSL functions on the usable device’s owning thread. The fragment function is required. An empty vertex source selects the standard vertex transformation. |

| `Shader` member | Behavior |
| --- | --- |
| `Shader() noexcept` | Creates an empty shader handle. Copying a compiled handle shares its pipeline. |
| `bool IsValid() const noexcept` | Reports whether the handle holds a compiled pipeline. |
| `GraphicsDevice GetDevice() const noexcept` | Returns the creating device by value, or an empty device for an empty shader. |

| `Canvas` member | Behavior |
| --- | --- |
| `void DrawShader(Rect destination, const Shader& shader, const Texture* source = nullptr, const Shader::Parameters& parameters = {})` | Shades the destination rectangle in the active frame, respecting the current transform and clip. The draw copies its parameters and retains the shader and optional source until GPU completion. An empty shader raises `ArgumentError`. A foreign device raises `DeviceMismatchError`. Source textures obey the sampling rules of `DrawTexture`. Nonpositive spans skip drawing after handle validation. |

`Shader::Parameters` is `std::array<std::array<float, 4>, 4>`. An omitted parameter block is zero-initialized.

| GLSL interface | Meaning |
| --- | --- |
| `vec4 shade(vec2 uv)` | Required fragment function. UV runs from `(0, 0)` at top left to `(1, 1)` at bottom right. Return straight linear RGBA. The canvas premultiplies before blending. |
| `vec4 sampleSource(vec2 uv)` | Fragment helper for linear-filtered sampling in straight linear RGBA. Accepts an uploaded texture or a submitted render texture. An omitted source samples as opaque white. |
| `vec2 vertex(vec2 position, vec2 uv)` | Optional vertex function. Receives the transformed position in target pixels, with Y increasing downward. Return the new position in the same space. Omitting the function preserves the position. |
| `canvas.targetSize`, `canvas.params[0..3]` | Both stages receive the target dimensions in physical pixels and four `vec4` parameter values. In C++, `Shader::Parameters` is a 4 × 4 array of floats. Omitted parameters are zero. |

Supply function definitions and any helper functions. The library supplies GLSL 450, `main`, stage inputs and outputs, texture bindings and the push constant block. The supported SPIR-V capabilities are `Shader`, `Matrix`, `ImageQuery` and `DerivativeControl`. Source or interface errors and unsupported capabilities raise `ShaderError` with stage diagnostics.

This shader samples `layer` from the preceding example. `canvas.params[0].x` controls the mix between the sampled color and its grayscale value. Compile the shader once, before the frame callback.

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

In the window callback, substitute `DrawShader` for `DrawTexture`. The canvas, submitted layer and persistent `dirty` flag are the same as in the render texture example.

```cpp
if (dirty && canvas.Redraw())
{
    canvas.DrawShader({0, 0, 200, 120}, grayscale, &layer, parameters);
    dirty = canvas.Present() == vk_window_lib::Canvas::PresentResult::Retry;
}
```

### Inspect frames and diagnose failures

Pixel readback shows what reached the window canvas. To inspect the work behind that image, use draw counters for one window and upload counters for the device shared by its windows.

[drawing.hpp](../include/vk_window_lib/drawing.hpp) · [graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [errors.hpp](../include/vk_window_lib/errors.hpp)

#### Read pixels and draw counters

Read window pixels after presenting a frame, while the canvas is idle. Bound the region by `Canvas::GetCanvasSize()`. `Window::GetFramebufferSize()` reports the native framebuffer extent, which can differ from the canvas.

| `Canvas` member | Behavior |
| --- | --- |
| `PixelSize GetCanvasSize() const` | Returns the active render texture’s physical extent during offscreen drawing, and the window canvas extent otherwise. |
| `std::vector<std::uint8_t> ReadPixels(PixelRegion region) const` | While idle after window presentation, reads a nonempty `PixelRegion` fully contained in the window canvas. Returns tightly packed straight sRGB RGBA8 from top left. Invalid state or region raises `UsageError`. |
| `Stats GetStats() const` | Returns this window’s cumulative drawing and presentation counters. |

**`Canvas::Stats`**

These counters start at zero for each window. Subtract two readings from the same canvas to measure an interval.

| Field | Description |
| --- | --- |
| `uint64_t recorded_draws = 0` | Window and offscreen draw commands recorded after batching. |
| `uint64_t presentation_copy_pixels = 0` | Pixels covered by recorded canvas-to-swapchain conversions. The current Vulkan backend copies the full canvas on presentation, including after `RedrawRegion`. |

#### Check resource ownership and uploads

Before reusing a texture or shader in another window, call `CanUse` on that window’s device. A render texture must also have a submitted image and no active writer before you sample it.

| `GraphicsDevice` member | Behavior |
| --- | --- |
| `bool CanUse(const Texture& texture) const noexcept`<br>`bool CanUse(const Shader& shader) const noexcept` | Checks that the device is usable, the resource is valid and its device matches. Render texture sampling additionally requires a submitted image and no active writer. |
| `UploadStats GetUploadStats() const` | Reads cumulative uploads on the device’s owning thread, including after device loss. An empty handle raises `StateError`. |

| Relationship | Description |
| --- | --- |
| `Application` / `Window` | Each holds the shared native runtime. `Window` can acquire it independently. `Application::PumpEvents()` pumps events and publishes snapshots for all registered windows. The runtime shuts down after the last such owner releases it. |
| `Window` → `Canvas`, `Input` | The window owns both objects. References returned by `GetCanvas()` and `GetInput()` expire with that window. Each window has its own event queue, drawing target and glyph cache. |
| `Window` → `GraphicsDevice` → `Texture`, `Shader` | Windows, textures and shaders expose a shared device handle through `GetDevice()`. Textures and shaders retain their creating device. Pass the device in another window’s options to use its resources across both windows. |
| `Texture::LoadTask` → `GraphicsDevice` | Background decoding needs only a file path. Taking the result requires a usable device on its owning thread and uploads the decoded pixels there. |

**`GraphicsDevice::UploadStats`**

Handles for the same device share these counters. Subtract two readings to measure uploads across its windows, glyph atlases and textures.

| Field | Description |
| --- | --- |
| `std::uint64_t texture_upload_bytes = 0` | Bytes written to upload staging, including alignment padding. |
| `std::uint64_t upload_submissions = 0` | Submitted upload batches. |
| `double upload_wait_ms = 0` | Time waiting for upload fences, in milliseconds. |

#### Identify failures and recover from device loss

A call’s description gives the condition that raises each exception. To handle several failures together, catch their common base. The arrow points to the direct base class.

| Error type and direct base | Description |
| --- | --- |
| `FontUsageError` → `UsageError` | Invalid font configuration or unmet glyph precondition. |
| `FontConfigurationError` → `FontUsageError` | Invalid font size, layout option, alignment or atlas configuration. |
| `GlyphCacheMissError` → `FontUsageError` | A required glyph was not cached before drawing or measuring ink. |
| `GlyphUnavailableError` → `FontUsageError` | The font source cannot supply a required glyph. |
| `TextureUsageError` → `UsageError` | Invalid texture handle, pixel region or pixel buffer. |
| `DeviceMismatchError` → `TextureUsageError` | The texture or shader belongs to a different device. |
| `WindowError` → `Error` | A native window operation failed. |
| `GraphicsError` → `Error` | The renderer could not complete a graphics operation. |
| `ShaderError` → `GraphicsError` | GLSL compilation or shader interface validation failed. |
| `DeviceUnavailableError` → `GraphicsError` | The device or its configuration cannot perform the requested operation. |
| `SurfaceError` → `GraphicsError` | The native surface or required presentation support is unavailable. |
| `UploadError` → `GraphicsError` | The shared upload context could not continue after a failure. |
| `GraphicsMemoryError` → `GraphicsError` | Compatible graphics memory could not be allocated. |
| `FontError` → `Error` | The system font engine or glyph atlas could not complete the requested work. |
| `FontLoadError` → `FontError` | The font or a font instance could not be loaded. |
| `FontLayoutError` → `FontError` | Text shaping failed. |
| `FontRasterizationError` → `FontError` | Glyph bitmap creation failed. |
| `FontCapacityError` → `FontError` | A glyph bitmap exceeds the atlas page size or the font source cannot register another face. |
| `ImageError` → `Error` | An image could not be read or decoded. |
| `ImageOpenError` → `ImageError` | The image source could not be opened. |
| `ImageDecodeError` → `ImageError` | Image decoding or conversion failed. |
| `ImageFormatError` → `ImageError` | The image dimensions cannot be represented within the supported range. |
| `VulkanError` → `GraphicsError` | A Vulkan operation failed with a raw result code. |
| `DeviceLostError` → `VulkanError` | Vulkan reported that the graphics device was lost. Its resources can no longer submit work. |

After `DeviceLostError`, destroy the affected windows and create a window with an empty device option. Recreate textures and shaders on the new device and prepare glyphs again on each new canvas.

#### Read diagnostics and native codes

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

[English](#vk_window_lib-api) · 中文

每个 `Window` 都有自己的画布（`Canvas`）和输入接口（`Input`）。多个窗口可以共用一个 `Application` 来分发事件。接入 C++20 项目时，链接 CMake 目标 `vk_window_lib::vk_window_lib`。

C++ 类型和函数均属于 `vk_window_lib` 命名空间，表中成员签名按所属类型书写。[构建与安装](../README.md#安装与链接)

`vk_window_lib`<br>
`├──` [版本与错误约定](#版本与错误约定)<br>
`│   ├──` [查询库版本](#查询库版本) · `kVersion`, `kVersionString`<br>
`│   └──` [识别库异常](#识别库异常) · `Error`, `ArgumentError`, `StateError`<br>
`├──` [几何与颜色](#几何与颜色)<br>
`│   ├──` [点、矩形与像素](#点矩形与像素) · `Point`, `Rect`, `PixelRegion`<br>
`│   ├──` [颜色与调色板](#颜色与调色板) · `Color`, `MakeColor`<br>
`│   └──` [构造与应用变换](#构造与应用变换) · `Transform2D`<br>
`├──` [运行环境与窗口](#运行环境与窗口)<br>
`│   ├──` [对象寿命与线程](#对象寿命与线程) · `Application`, `Window`<br>
`│   ├──` [时钟与主屏幕](#时钟与主屏幕) · `Now`, `GetPrimaryWorkArea`, `GetPrimaryRefreshRate`<br>
`│   ├──` [创建与配置窗口](#创建与配置窗口) · `Window::Options`, `GetCanvas`, `GetInput`<br>
`│   ├──` [位置、尺寸与缩放](#位置尺寸与缩放) · `Move`, `Resize`, `GetDisplayScale`<br>
`│   ├──` [显示与焦点](#显示与焦点) · `Show`, `Focus`, `Minimize`<br>
`│   └──` [标题栏与原生背景效果](#标题栏与原生背景效果) · `SetTitlebarRegion`, `SetBackdrop`<br>
`├──` [事件循环与输入](#事件循环与输入)<br>
`│   ├──` [运行事件循环](#运行事件循环) · `Run`, `PumpEvents`, `WaitEvents`<br>
`│   ├──` [读取事件队列](#读取事件队列) · `NextEvent`, `RequestClose`, `GetDroppedEventCount`<br>
`│   ├──` [键盘与鼠标按键](#键盘与鼠标按键) · `IsKeyDown`, `GetState`<br>
`│   ├──` [指针与滚动](#指针与滚动) · `GetMousePosition`, `GetScrollDelta`<br>
`│   └──` [读取已提交文字](#读取已提交文字) · `GetTextInput`, `TextInput`<br>
`├──` [窗口帧与图形绘制](#窗口帧与图形绘制)<br>
`│   ├──` [开始与结束窗口帧](#开始与结束窗口帧) · `Redraw`, `Present`, `RedrawRegion`<br>
`│   ├──` [填充与轮廓](#填充与轮廓) · `DrawRect`, `DrawRoundedOutline`, `DrawCircle`<br>
`│   ├──` [画布变换与裁剪](#画布变换与裁剪) · `PushTransform`, `SetScissor`, `ClearRect`<br>
`│   └──` [在指针位置画圆](#在指针位置画圆) · `GetMousePosition`, `DrawCircle`<br>
`├──` [文字绘制](#文字绘制)<br>
`│   ├──` [选择字体与准备字形](#选择字体与准备字形) · `CacheText`, `IsFontCached`, `RemoveTextCache`<br>
`│   └──` [测量与绘制文字](#测量与绘制文字) · `DrawText`, `MeasureText`<br>
`├──` [图形设备与纹理](#图形设备与纹理)<br>
`│   ├──` [取得与共享设备](#取得与共享设备) · `GetDevice`, `IsSameDevice`, `GetStatus`<br>
`│   ├──` [创建、加载与更新纹理](#创建加载与更新纹理) · `CreateTexture`, `LoadTexture`, `Update`<br>
`│   ├──` [采样纹理](#采样纹理) · `DrawTexture`, `TextureOptions`<br>
`│   └──` [在后台解码图像](#在后台解码图像) · `Texture::LoadTask`<br>
`├──` [离屏绘制与着色器](#离屏绘制与着色器)<br>
`│   ├──` [绘制到纹理](#绘制到纹理) · `CreateRenderTexture`, `RedrawTexture`<br>
`│   └──` [编译与使用着色器](#编译与使用着色器) · `CreateShader`, `DrawShader`<br>
`└──` [检查绘制结果与诊断故障](#检查绘制结果与诊断故障)<br>
`    ├──` [读回像素与绘制统计](#读回像素与绘制统计) · `ReadPixels`, `GetStats`<br>
`    ├──` [检查资源归属与上传量](#检查资源归属与上传量) · `CanUse`, `GetUploadStats`<br>
`    ├──` [区分故障与处理设备丢失](#区分故障与处理设备丢失) · `FontError`, `ImageError`, `DeviceLostError`<br>
`    └──` [读取诊断与原生错误码](#读取诊断与原生错误码) · `what`, `GetCode`, `GetResult`

### 版本与错误约定

头文件给出编译时使用的库版本。库抛出的异常都派生自 `Error`，可以在同一处记录来自不同接口的错误。

[version.hpp](../include/vk_window_lib/version.hpp) · [errors.hpp](../include/vk_window_lib/errors.hpp)

#### 查询库版本

在“关于”窗口或日志里可以直接显示 `kVersionString`。编译时判断版本用整数 `kVersion`，写预处理条件则可用主、次、补丁版本宏。

| 标识符 | 含义 |
| --- | --- |
| `kVersionString` | 采用 `major.minor.patch` 格式的编译期 `std::string_view`。 |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | 编译期整数版本分量，可用于预处理条件。 |
| `kVersion` | 编译期 `std::uint32_t`，编码方式为 `major * 10000 + minor * 100 + patch`。 |

#### 识别库异常

库报告的异常可以用 `const vk_window_lib::Error&` 捕获，用 `what()` 读取消息。内存分配失败等标准异常也可能向上传播。表中箭头由异常指向它的直接基类。

| 异常类型与直接基类 | 说明 |
| --- | --- |
| `Error` → `std::runtime_error` | 库异常的共同基类。 |
| `UsageError` → `Error` | API 参数、状态或调用顺序无效。 |
| `ArgumentError` → `UsageError` | 参数无效或超出允许范围。 |
| `StateError` → `UsageError` | 当前对象或帧状态无法执行此操作。 |
| `ThreadError` → `UsageError` | 调用线程不是所要求的所属线程。 |

### 几何与颜色

点、矩形、颜色和变换都可以在打开窗口之前准备好。例如，布局时用一个矩形指定按钮的范围，处理输入时可以用同一个矩形判断点击是否命中。

[types.hpp](../include/vk_window_lib/types.hpp) · [color_palette.hpp](../include/vk_window_lib/color_palette.hpp)

#### 点、矩形与像素

内容区的左上角为原点，X 向右、Y 向下。布局、文字和绘制几何使用逻辑点。窗口左上角使用屏幕逻辑坐标，坐标可以为负。

绘图表面按显示缩放比将逻辑点换算成物理像素。帧缓冲尺寸、纹理区域和像素读回均使用物理像素。

| 值类型 | 坐标与默认值 |
| --- | --- |
| `Point` | `float x` 和 `y`，单位由接收它的接口决定。 |
| `Size` | 以逻辑点计的 `float width` 和 `height`，均默认为零。 |
| `Rect` | 浮点矩形，`x`、`y` 表示左上角，`w`、`h` 表示宽和高。 |
| `PixelSize` | 以物理像素计的 `int width` 和 `height`，均默认为零。 |
| `PixelRegion` | 整数像素矩形，`x`、`y`、`width`、`height` 均默认为零。左、上边界包含在内，右、下边界排除在外。 |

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

#### 颜色与调色板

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

#### 构造与应用变换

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

### 运行环境与窗口

默认构造 `Window` 即可打开原生窗口。初始尺寸和外观可以在创建时指定，之后仍可通过同一个对象移动窗口、调整尺寸，或控制它的显示和隐藏。

[application.hpp](../include/vk_window_lib/application.hpp) · [window.hpp](../include/vk_window_lib/window.hpp)

#### 对象寿命与线程

`Application` 和 `Window` 各自持有原生运行环境的引用。创建第一个对象时初始化环境，最后一个对象销毁时释放。单独创建一个窗口也能启动运行环境。

这两种对象都在主线程上创建、使用和销毁，并且都禁止复制和移动。如果原生回调触发了关闭请求，要等事件分发返回后再销毁窗口。

| `Application` 成员 | 调用说明 |
| --- | --- |
| `Application()` | 在主线程取得运行环境，必要时初始化。 |
| `~Application()` | 释放运行环境引用。在其他线程或原生事件分发期间销毁会终止进程。 |

macOS 默认直接链接 MoltenVK。配置时设置 `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` 可改用 Vulkan 加载器，此时运行环境须安装 MoltenVK ICD。Windows 使用 Vulkan 加载器及已安装的显卡驱动。[构建依赖](../README.md#运行生命游戏)

#### 时钟与主屏幕

运行环境初始化后，两次 `Now()` 读数之差就是经过的秒数。在主屏幕上摆放窗口时，`GetPrimaryWorkArea()` 返回可用区域的位置和尺寸。

| `Application` 成员 | 调用说明 |
| --- | --- |
| `static double Now()` | 静态查询已初始化运行环境的时钟，单位为秒，适合测量时间间隔。 |
| `static Rect GetPrimaryWorkArea()` | 静态查询主屏幕可用区域，以屏幕逻辑点计。无法取得有效区域时抛出 `WindowError`。 |
| `static std::optional<int> GetPrimaryRefreshRate()` | 返回主屏幕当前模式的刷新率，单位为赫兹。后端未报告错误但没有主屏幕或模式时返回空值。原生查询出错时抛出 `WindowError`。 |

#### 创建与配置窗口

直接构造 `Window` 即可使用默认设置。需要指定初始尺寸、标题或样式时，给构造函数传入 `Window::Options`。窗口拥有自己的 `Canvas` 和 `Input`，从窗口借用的引用只在该窗口存活期间有效。

画布记录一批绘制命令的这段时间称为一帧。刚创建窗口时以及两帧之间，画布都处于空闲状态。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `Window()` | 使用默认 `Options` 创建窗口。 |
| `explicit Window(const Options& options)` | 验证选项并创建原生窗口和绘制资源。无效选项抛出 `UsageError` 的派生异常。 |
| `~Window()` | 先释放绘制资源，再销毁原生窗口。在原生分发期间或其他线程销毁会终止进程。 |
| `Canvas& GetCanvas() noexcept`<br>`const Canvas& GetCanvas() const noexcept` | 借用窗口的绘制接口。const 重载返回 `const Canvas&`。 |
| `Input& GetInput() noexcept`<br>`const Input& GetInput() const noexcept` | 借用窗口的输入接口。const 重载返回 `const Input&`。 |
| `GraphicsDevice GetDevice() const` | 返回共享的图形设备句柄。该设备管理此窗口使用的 GPU 资源。 |
| `void* GetNativeHandle() const` | 以 `void*` 返回借用的原生句柄，macOS 为 `NSWindow*`，Windows 为 `HWND`，其有效期受窗口生命周期限制。 |

**创建窗口时的 `Window::Options`**

首帧呈现前，普通窗口显示原生系统背景色。设置 `transparent = true` 时，原生背景为透明。

| 字段与默认值 | 说明 |
| --- | --- |
| `int width = 800`, `int height = 450` | 初始内容区尺寸，以逻辑点计。两者都须为正数且满足 `size_limits`。 |
| `std::string title = "VK Window Lib Demo"` | 初始系统标题，不得包含 NUL。 |
| `std::optional<Point> position = std::nullopt` | 可选的内容区左上角屏幕逻辑坐标。设置时分量须有限且可用整数表示，并向零截断。空值由系统决定位置。 |
| `SizeLimits size_limits{}` | 交互式和程序化调整尺寸时的限制。 |
| `bool resizable = true` | 允许从窗口边缘拖动调整尺寸。 |
| `bool allow_fullscreen = true` | 允许通过系统窗口按钮进入全屏。 |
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
| `Rect titlebar_region{}` | 自定义标题栏的初始命中区域，使用内容区坐标。各分量须有限，宽或高非正时禁用。 |
| `bool shadow = true` | 启用系统窗口外阴影。 |
| `bool transparent = false` | 允许透过帧缓冲中的透明像素看到内容区后方。 |
| `Backdrop backdrop{}` | 初始原生背景配置，默认材质为 `None`。使用其他材质须显式设置 `transparent = true`，否则构造函数抛出 `ArgumentError`。 |
| `bool vsync = true` | 使用 FIFO 呈现。设为 false 时优先使用即时呈现，必要时回退到 FIFO。 |
| `Canvas::Font font{}` | 本窗口的字体设置。路径留空时使用系统界面字体。字体字段及默认值列在选项表之后。 |
| `GraphicsDevice device{}` | 显式指定的共享设备。空句柄由运行环境复用可用设备或创建新设备。 |
| `std::size_t event_queue_capacity = 4096` | 此窗口可保存的待处理事件上限，须为正数，默认容纳 4096 条。 |

**`Window::SizeLimits`**

| 字段 | 说明 |
| --- | --- |
| `std::optional<Extent> minimum` | 可选的最小内容区尺寸，宽和高以整数逻辑点为单位。 |
| `std::optional<Extent> maximum` | 可选的最大内容区尺寸，单位相同。 |

每个可选的 `Window::SizeLimits::Extent` 都同时给出以逻辑点计的正整数宽和高。若同时设置上下限，最大宽和高须分别大于等于对应的最小值。无效限制抛出 `ArgumentError`。

| `Canvas::Font` 字段与默认值 | 说明 |
| --- | --- |
| `std::string path` | 可选字体文件路径。空路径选择系统界面字体。显式指定的文件无法加载时，在加载字体时抛出 `FontLoadError`。路径中不得包含 NUL。 |
| `int atlas_size = 1024` | 单通道正方形图集页的边长，单位为像素，最小 16。 |
| `bool eager = false` | 设为 true 时在创建窗口时加载字体，否则首次需要时加载。 |

#### 位置、尺寸与缩放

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

在 Windows 上，客户区的缩放比为当前窗口 DPI 除以 96。例如，150% 缩放下的 800 个逻辑点对应 1200 个帧缓冲像素。整个虚拟桌面的屏幕坐标统一使用主显示器的缩放比，使 `Move`、`GetPosition` 和窗口移动通知采用连续的坐标系。Win32 窗口最大化后仍处于窗口模式，系统标题栏没有进入全屏的操作。

例如，`window.SetSizeLimits({.minimum = {{640, 480}}, .maximum = {{1600, 900}}});` 同时设置上下限，传入 `{}` 可清除两项限制。

#### 显示与焦点

显示一个工具窗口但不想抢走键盘焦点时，可以调用 `Show(false)`。之后需要让这个窗口接收键盘输入，再调用 `Focus()`。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void Show(bool activate = true)` | 在画布空闲时显示窗口。选择激活时会先恢复最小化窗口。传 false 表示显示时不请求焦点。 |
| `void Hide()` | 在画布空闲时隐藏窗口。 |
| `bool IsVisible() const` | 返回窗口是否已显示。 |
| `void Focus()` | 为可见窗口请求焦点。窗口隐藏时抛出 `StateError`。 |
| `bool IsFocused() const` | 返回窗口是否具有键盘焦点。 |
| `void RequestAttention()` | 向系统请求一次注意力提示。 |
| `void Minimize()` | 在画布空闲时最小化窗口。 |
| `bool IsMinimized() const` | 返回窗口是否最小化。 |
| `void Maximize()` | 在画布空闲时最大化处于窗口模式且可调整尺寸的窗口。 |
| `bool IsMaximized() const` | 返回窗口是否最大化。 |
| `void Restore()` | 在画布空闲时将窗口从最小化或最大化状态恢复。 |
| `bool IsFullscreen() const` | 返回窗口是否处于系统全屏模式。 |
| `void SetFloating(bool enabled)` | 在普通和浮动窗口层级间切换。 |
| `bool IsFloating() const` | 返回窗口是否位于浮动层级。 |
| `void SetMousePassthrough(bool enabled)` | 设置指针输入是否传给下方窗口。 |
| `bool IsMousePassthrough() const` | 返回指针输入是否穿透窗口。 |

#### 标题栏与原生背景效果

自绘标题栏时，把内容区中可拖动的矩形传给 `SetTitlebarRegion`。系统会处理这个区域内的窗口拖动和标题栏双击。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void SetTitle(std::string_view title)` | 复制并设置系统标题。包含 NUL 时抛出 `ArgumentError`。 |
| `void SetTitlebarRegion(Rect region)` | 设置自定义标题栏命中区，使用内容区逻辑坐标，用于原生拖动与标题栏双击操作。任一尺寸非正时禁用。各分量须有限。 |
| `Rect GetTitlebarRegion() const` | 返回当前自定义标题栏命中区域。 |

创建窗口时设置 `transparent = true`，内容后方才能显示原生材质。初始效果由 `Window::Options::backdrop` 指定，窗口创建后可调用以下接口修改。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void SetBackdrop(const Backdrop& options)` | 在画布空闲时更换原生背景效果。非 `None` 材质要求窗口创建时已启用透明帧缓冲。原生效果创建失败时保留原效果。 |
| `Backdrop GetBackdrop() const` | 返回当前请求的背景配置。 |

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

在 Windows 11 build 22621 及更新版本上，`Glass`、`Menu`、`Popover` 和 `ToolTip` 映射到 DWM 的 Desktop Acrylic，其余启用的材质映射到 Mica。激活状态、遮罩形状、色调和交互由 DWM 管理。DWM 无法应用背景时抛出 `WindowError` 并保留之前的请求。透明呈现要求桌面合成和交换链支持相应的 alpha 模式。缺少支持时，在创建窗口或获取绘制帧时抛出 `SurfaceError`。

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

### 事件循环与输入

每个窗口都有事件队列和输入快照。处理点击、按键或关闭请求时，队列保留它们的先后顺序。要知道本轮循环中哪些键正按着，则可以直接查快照。

[application.hpp](../include/vk_window_lib/application.hpp) · [input.hpp](../include/vk_window_lib/input.hpp)

#### 运行事件循环

`Application::Run` 先为所有窗口发布输入，再执行帧回调。回调返回 `false` 时循环结束。手写主循环时，每轮调用一次 `PumpEvents()`。没有窗口时，由调用方决定何时退出。

| `Application` 成员 | 调用说明 |
| --- | --- |
| `void Run(const std::function<bool()>& frame)` | 每次 `PumpEvents()` 返回后，在主线程调用帧回调。由回调决定何时返回 false 结束循环。空回调会抛出 `ArgumentError`。所有窗口共用一次帧回调。绘制、跳过重绘或提交另一个窗口后，仍可读取同一份输入快照，直到下一次 `PumpEvents()`。 |
| `void PumpEvents()` | 处理原生事件，发布所有窗口的输入快照并同步绘制尺寸。回调异常在快照发布后重新抛出。递归分发会抛出 `UsageError`。 |
| `void WaitEvents() const` | 阻塞等待原生事件。在事件分发之外调用，之后由 `PumpEvents()` 发布快照。 |
| `void WaitEvents(double seconds) const` | 带超时的等待，快照发布时机相同。超时以秒计，须为有限正数。 |
| `static void Wake() noexcept` | 静态方法，向仍在运行的事件循环发送唤醒事件，可从工作线程调用且不抛异常。 |

在帧与帧之间分发或等待事件。等待期间原生事件可以进入队列，随后再分发一次才会发布下一份输入快照。

#### 读取事件队列

`Input` 从 `Window::GetInput()` 借用，不可复制或移动。原生回调会在 `Application::PumpEvents()`、`WaitEvents()` 或窗口操作期间将通知加入队列。`PumpEvents()` 为各窗口发布键盘、鼠标键、文字和滚动快照。读取队列不消耗快照。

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

在目标窗口的队列中处理 `CloseRequested`。关闭按钮只针对一个窗口，macOS 的“退出”（⌘Q）会向每个已打开的窗口请求关闭。由应用决定关闭哪些窗口以及是否结束循环。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void RequestClose()` | 请求关闭窗口并唤醒事件循环。若队尾已经是 `CloseRequested`，该事件代表这两次请求。调用方决定是否隐藏或销毁窗口。 |

#### 键盘与鼠标按键

快捷键只需在刚按下时触发一次，可以用 `IsKeyPressed`。按住方向键持续移动，则在每轮循环查询 `IsKeyDown`。需要同时判断按住、按下和释放时，用 `GetState` 一次取得三个标志。

| 类型 | 说明 |
| --- | --- |
| `Input::Key` | 按标准美式键盘布局命名的物理键位，涵盖 A–Z、`Zero` 至 `Nine`、F1–F12、导航、编辑、标点及区分左右的修饰键。用于快捷键和状态查询。字符输入用已提交文本。`Count` 是范围标记。 |
| `Input::MouseButton` | `Left`、`Right` 和 `Middle` 标识鼠标键。`Count` 是范围标记。 |
| `Input::State` | `down` 表示发布快照时是否按住。`pressed` 和 `released` 表示从上次发布后发生过按下或释放，两者可以在同一个快照中同时为真。三项默认均为 false。 |

`Input::Key::None` 和 `Input::MouseButton::None` 表示事件没有对应按键。将 `None` 或 `Count` 传给状态查询会抛出 `ArgumentError`。

| `Input` 成员 | 调用说明 |
| --- | --- |
| `bool IsKeyPressed(Key key) const` | 快照期间发生过按下。 |
| `bool IsKeyReleased(Key key) const` | 快照期间发生过松开。 |
| `bool IsKeyDown(Key key) const` | 发布快照时仍按住。 |
| `bool IsKeyUp(Key key) const` | 发布快照时处于松开状态（`down == false`）。 |
| `bool IsMouseButtonPressed(MouseButton button) const` | 快照期间发生过按下。 |
| `bool IsMouseButtonReleased(MouseButton button) const` | 快照期间发生过松开。 |
| `bool IsMouseButtonDown(MouseButton button) const` | 发布快照时仍按住。 |
| `bool IsMouseButtonUp(MouseButton button) const` | 发布快照时处于松开状态（`down == false`）。 |
| `State GetState(Key key) const` | 返回最近快照中指定按键的按住状态和变化标记。 |
| `State GetState(MouseButton button) const` | 返回指定鼠标键的对应状态。 |

| 按键组 | 标识符 |
| --- | --- |
| 字母 | `A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `I`, `J`, `K`, `L`, `M`, `N`, `O`, `P`, `Q`, `R`, `S`, `T`, `U`, `V`, `W`, `X`, `Y`, `Z` |
| 数字 | `Zero`, `One`, `Two`, `Three`, `Four`, `Five`, `Six`, `Seven`, `Eight`, `Nine` |
| 功能键 | `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12` |
| 控制与导航 | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| 修饰键 | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| 标点 | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

#### 指针与滚动

`GetMousePosition()` 与画布都使用逻辑点，可以直接把返回的位置用于绘制。需要物理像素坐标时用 `GetMousePixelPosition()`。两者的原点都在内容区左上角。

| `Input` 成员 | 调用说明 |
| --- | --- |
| `bool IsHovered() const` | 查询指针当前是否悬停在窗口内容区。 |
| `Point GetMousePosition() const` | 查询当前指针相对内容区左上角的位置，单位为逻辑点，允许超出内容区。 |
| `Point GetMousePixelPosition() const` | 将当前显示缩放应用于逻辑指针位置，返回值可以是带小数的像素坐标。 |
| `ScrollDelta GetScrollDelta() const` | 每次快照分别累计两个方向的 `precise_points`（精确滚动的逻辑点）和 `wheel_steps`（普通滚轮步数）。下一次快照从零开始累计。需要到达顺序时读取各条 `Scroll` 事件。 |

`Input::ScrollDelta` 的 `precise_points` 和 `wheel_steps` 均为 `Point`，分别累计两种单位的滚动量。按到达顺序读取单次增量时使用队列中的 `Scroll` 事件。

#### 读取已提交文字

读取文本框输入时，用 `GetTextInput()` 取得本轮已提交的 UTF-8 文字，包括用户通过输入法确认的字符。文本框可以跨迭代保存一个 `std::string value`，在帧回调里调用 `value.append(window.GetInput().GetTextInput());` 追加内容。

| `Input` 成员 | 调用说明 |
| --- | --- |
| `std::string_view GetTextInput() const` | 借用最近一次快照中已提交的 UTF-8 文本，包含重复输入。`size()` 以字节计。需要保留时，在下次 `PumpEvents()` 或窗口销毁前复制或追加到自己的字符串。单条 `TextInput` 事件仍携带一个 `char32_t` 码点。 |

在处理按键和点击的 `NextEvent()` 循环里，遇到 `Input::Event::Type::TextInput` 时读取 `event->codepoint`。同一份已提交的文字可以从事件或快照取得。向文本框追加时选取一个来源，即可避免重复插入。

### 窗口帧与图形绘制

从窗口借用画布，用 `Redraw` 开始一帧，画好内容后调用 `Present` 提交。如果已经显示的画面只有一小块需要更新，可以只重绘那个矩形。

[drawing.hpp](../include/vk_window_lib/drawing.hpp) · [window.hpp](../include/vk_window_lib/window.hpp)

#### 开始与结束窗口帧

用 `GetCanvas()` 借用窗口的画布。画布不可复制或移动。活动帧内的命令按绘制顺序执行，颜色以预乘 alpha 在线性空间混合。绘制参数有误时只回滚该次调用，其他录制失败可能取消整帧。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `bool Redraw()`<br>`bool Redraw(Color background)` | 开始全量帧，重置变换和裁剪，并填充背景。省略颜色时，每次重绘都读取原生窗口在当前外观下的背景色。透明窗口的原生背景为透明。暂时无法绘制时返回 false。 |
| `RegionRedrawResult RedrawRegion(Rect region)`<br>`RegionRedrawResult RedrawRegion(Rect region, Color background)` | 在逻辑坐标内开始局部重绘，保留区域外的内容。省略颜色时使用当前原生窗口背景。返回值见下表。 |
| `PresentResult Present()` | `Presented` 表示队列已接受窗口帧。`Retry` 表示交换链已过期，应安排一次全量 `Redraw()`。其他提交或呈现错误会抛出异常。以上情况都会结束活动帧。 |
| `void CancelDrawing() noexcept` | 放弃未提交的绘制。可在空闲时调用，也可重复调用。下次局部重绘前可能需要先完成一帧全量绘制。 |
| `bool IsDrawingUsable() const noexcept` | 查询绘制后端是否可用，不抛异常。 |

全量重绘时，`Redraw()` 返回 true 就表示帧已开始，最后须用 `Present()` 提交或用 `CancelDrawing()` 取消。局部重绘时，先检查 `RedrawRegion` 的结果，再记录绘制、变换或裁剪命令。

| `Canvas::RegionRedrawResult` | 调用方操作 |
| --- | --- |
| `Started` | 绘制该区域，随后调用 `Present()` 或 `CancelDrawing()`。只有这个结果会开启帧。 |
| `Empty` | 清除这次请求。区域宽高有一项为零，或裁剪至可用目标后没有覆盖像素。 |
| `NeedsFullRedraw` | 安排一次全量 `Redraw()`。区域覆盖像素，但没有可保留的有效帧，例如刚调整过窗口尺寸。 |
| `Retry` | 保留请求，等窗口可以绘制时重试。 |

`Present()` 返回 `Retry` 时，保留重绘请求，直到全量帧呈现成功。用户拖动窗口边缘时，可以通过同步回调按新尺寸绘制。

| `Window` 成员 | 调用说明 |
| --- | --- |
| `void SetLiveResizeCallback(std::function<void()> callback)` | 设置原生窗口交互式调整尺寸时同步执行的回调。传空函数可清除。回调返回前须提交或取消帧。抛出异常时会取消帧，之后由 `Application::PumpEvents()` 重新抛出。替换正在运行的回调会影响后续事件。 |

#### 填充与轮廓

矩形可以填色、向内描边，也可以同时填色和描边。画圆角矩形时，传入一个半径即可让四角同样圆，也可以分别指定四个角。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `void DrawRect(Rect rect, Color fill, Border border = {color_transparent, 0})` | 填充矩形。正数 `border.width` 表示向内绘制指定逻辑宽度的边框。 |
| `void DrawRoundedRect(Rect rect, float radius, Color fill, Border border = {color_transparent, 0})` | 填充四角使用同一半径的圆角矩形，可选向内边框。 |
| `void DrawRoundedRect(Rect rect, CornerRadii radii, Color fill, Border border = {color_transparent, 0})` | 接受 `CornerRadii`，四角可分别指定半径。 |
| `void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1)` | 只绘制统一圆角半径的内侧轮廓，宽度默认一个逻辑点。 |
| `void DrawRoundedOutline(Rect rect, CornerRadii radii, Color color, float thickness = 1)` | 绘制内侧轮廓，四角半径可分别指定。 |
| `void DrawCircle(Point center, float radius, Color color)` | 绘制实心圆，圆心和半径保留逻辑亚像素精度。 |
| `void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1)` | 向内绘制圆形描边。零宽度跳过绘制，宽度达到半径时填满圆。 |
| `void DrawLine(Point from, Point to, Color color, float thickness = 1)` | 绘制圆端线段。`thickness` 是线条总宽度。两端重合时绘制圆点。 |
| `void DrawTriangle(Point a, Point b, Point c, Color color)` | 绘制抗锯齿实心三角形。顶点共线时无覆盖。 |

`Canvas::CornerRadii` 顺时针保存 `top_left`、`top_right`、`bottom_right` 和 `bottom_left`，均以逻辑点计，默认均为零。几何参数和变换后的坐标须有限且可表示。

`Canvas::Border` 包含 `color`（默认 `color_transparent`）和以逻辑点计的向内宽度 `width`（默认 1）。省略边框只绘制填充，传入 `{.color = outline}` 会绘制一个逻辑点宽的边框。

当合成变换为单位矩阵时，矩形和圆角轮廓的各条边对齐到最近的物理像素。其他变换保留亚像素坐标。矩形的填充延伸至外缘，半透明内边框叠加在填充之上，全透明内边框会完整露出填充。

| 参数（其他参数有效） | 零 | 负值 |
| --- | --- | --- |
| `DrawRect`、`DrawRoundedRect`、`DrawRoundedOutline` 的宽或高 | 跳过绘制 | 跳过绘制 |
| 矩形边框宽度 / 圆角半径 | 省略边框 / 使用直角 | 按零处理 |
| 线段宽度 | 跳过绘制 | 跳过绘制 |
| 圆半径 / 圆形描边宽度 | 跳过绘制 | 抛出 `ArgumentError` |

#### 画布变换与裁剪

变换决定后续图形画在哪里，裁剪矩形始终用绘制目标的逻辑坐标。比如绘制滚动列表时，可以固定列表的裁剪区域，只平移里面的各行。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `void PushTransform(const Transform2D& transform)` | 保存当前变换，再将传入变换右乘到当前矩阵上。平移量使用逻辑点。 |
| `Transform2D GetTransform() const` | 返回当前变换，每帧初始为单位变换。 |
| `void PopTransform()` | 恢复最近保存的变换，空栈抛出 `StateError`。 |
| `void ResetTransform()` | 清空变换栈并恢复单位变换。 |
| `void SetScissor(Rect rect)` | 在本帧重绘区内替换当前裁剪。矩形使用目标逻辑坐标，不受当前变换影响。空裁剪区排除所有绘制。 |
| `void PushScissor(Rect rect)` | 保存当前裁剪区，并与传入的目标坐标矩形取交集。 |
| `void PopScissor()` | 恢复最近保存的裁剪区，空栈抛出 `StateError`。 |
| `void ClearScissor()` | 将当前裁剪区恢复成本帧重绘区，裁剪栈中保存的区域仍可恢复。 |
| `void ClearRect(Rect rect)` | 将给定矩形与重绘区的交集清为透明黑。矩形使用目标坐标，不受变换和用户裁剪影响。 |

| 参数（其他参数有效） | 零 | 负值 |
| --- | --- | --- |
| `ClearRect` / `RedrawRegion` 的宽或高 | 不清除像素 / 返回 `Empty` | 抛出 `ArgumentError` |
| `SetScissor` / `PushScissor` 的宽或高 | 设置空裁剪区 | 抛出 `ArgumentError` |

#### 在指针位置画圆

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

        if (input.IsKeyPressed(vk_window_lib::Input::Key::Escape)) return false;

        while (const auto event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;
        }

        auto& canvas = window.GetCanvas();
        constexpr double retry_delay = 1.0 / 60.0;

        if (!canvas.Redraw())
        {
            application.WaitEvents(retry_delay);
            return true;
        }

        if (input.IsMouseButtonDown(vk_window_lib::Input::MouseButton::Left))
        {
            canvas.DrawCircle(input.GetMousePosition(), 10, vk_window_lib::color_blue);
        }

        if (canvas.Present() == vk_window_lib::Canvas::PresentResult::Retry) application.WaitEvents(retry_delay);

        return true;
    });
}
```

### 文字绘制

文字绘制分两步。先在画布空闲时用 `CacheText` 准备字形，再在活动帧中用 `DrawText` 绘制。每个窗口有自己的字形缓存。

[drawing.hpp](../include/vk_window_lib/drawing.hpp)

#### 选择字体与准备字形

在创建窗口前设置 `Window::Options::font`。其中 `path` 选择字体文件或系统界面字体，`atlas_size` 指定图集页大小，`eager` 决定加载时机。窗口创建后，在该窗口的画布空闲时准备文字。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `void CacheText(std::string_view text, float font_size)` | 在画布空闲时准备整个 UTF-8 文本所需的码点字形、排版字形和亚像素相位。单页放不下一个字形位图或达到字体注册数量上限时抛出 `FontCapacityError`。准备失败时保留先前已发布的缓存。 |
| `bool IsFontCached(std::string_view text, float font_size)` | 在画布空闲时检查整个文本所需的字形是否都已准备。字号有效时，空文本返回 true。 |
| `void RemoveTextCache(std::string_view text, float font_size)` | 在画布空闲时移除该像素字号对应的文本字形键。共享这些键的其他文本也会受影响。移除该字号的所有缓存键后释放其图集页。部分移除保留图集页原有的排布。 |

按实际字号缓存整段文字。绘制需要相应的码点和排版后的字形，多行文本还需要换行标记。整段缓存也能涵盖连字、依上下文变化的字形和回退字体。新文字只用到已有的缓存键时，可以直接复用，示例程序的十进制计数器就是这样绘制的。

缓存按像素字号区分。像素字号取 `floor(font_size × display_scale + 0.5)`，有效范围为 1 到 16384，空文本也要检查。窗口移到缩放比不同的显示器后，如果像素字号改变，就需要重新检查或准备字形。

图集页按需分配。缓存其他文本或像素字号时，已有字形都会保留。每个字号的图集会保留到该字号的缓存键全部被显式移除，或窗口销毁。

文本框可以跨帧保存 `std::string value` 和逻辑字号 `font_size`。这里的 `input` 和 `canvas` 都从窗口借用。收到已提交的输入后，先追加文字并缓存编辑后的整段内容，再开始绘制。

```cpp
if (const auto typed = input.GetTextInput(); !typed.empty())
{
    value.append(typed);
    canvas.CacheText(value, font_size);
}
```

#### 测量与绘制文字

测量文字在画布空闲时进行，绘制已准备的文字则在活动帧内进行。并排摆放标签时，可以用排版宽度计算下一个标签的起点。需要按字形实际可见的范围对齐时，先缓存字形，再用 `include_ink = true` 调用 `MeasureText`。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `TextMetrics MeasureText(std::string_view text, float font_size, bool include_ink = false)` | 在画布空闲时测量单行文字，以逻辑点返回。需要墨迹范围时，先缓存字形再将 `include_ink` 设为 true。 |
| `void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Align align = Align::Left, float line_spacing = 1)` | 在活动帧内绘制已准备的 UTF-8 文本。录制前检查所有行，只要缺字就抛出 `FontUsageError`，透明或被裁掉的文本也一样。绘制时不会栅格化或自动缓存缺失字形。`top_left` 指定首行对齐范围的左上角。每行在 `alignment_width` 个逻辑点的宽度内对齐。显式换行符决定换行位置，需要裁剪文字时使用裁剪区域。换行步长为 `(ascent + descent + line_gap) × line_spacing`。行距倍数须为有限正数。 |

`Canvas::Align` 分别决定每一行的水平位置。`Left` 左对齐，`Center` 居中，`Right` 右对齐。

| `Canvas::TextMetrics` 字段 | 说明 |
| --- | --- |
| `float width = 0.0f` | 一行文字的排版前进宽度，以逻辑点计。 |
| `float ascent = 0.0f` | 基线上方的上升量。 |
| `float descent = 0.0f` | 基线下方的下降量。 |
| `float line_gap = 0.0f` | 行与行之间附加的间隙。 |
| `float ink_top = 0.0f` | 可见字形墨迹上边界相对基线的偏移，向下为正。 |
| `float ink_bottom = 0.0f` | 同一坐标系下的墨迹下边界。不请求墨迹范围或该行无墨迹时，两项均为零。 |

`CacheText`、`IsFontCached`、`RemoveTextCache` 和 `DrawText` 均将 LF（`\n`）和 CRLF（`\r\n`）识别为一次换行，两者共用换行缓存键。单独的 `\r` 保留在行内。非法 UTF-8 解码为 `U+FFFD`，绘制该字符同样须显式准备字形。`MeasureText` 测量单行文字。

如果 Windows GDI 头文件定义了 `DrawText` 宏，可在包含这些头文件后写 `#undef DrawText`，然后调用 `Canvas::DrawText`。GDI 函数可通过 `DrawTextW` 和 `DrawTextA` 调用。

### 图形设备与纹理

一张图片可以只上传一次，在多帧中反复绘制。图形设备管理纹理的像素，每次在画布上绘制时再决定它的位置、大小和采样方式。

[graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp) · [drawing.hpp](../include/vk_window_lib/drawing.hpp)

#### 取得与共享设备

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

#### 创建、加载与更新纹理

内存中已有 RGBA 像素时，用 `CreateTexture` 上传。图像来自文件时，可以直接用 `LoadTexture`。创建或接收 `Texture` 值需包含 `<vk_window_lib/texture.hpp>`。上传在设备所属线程进行，纹理尺寸和更新区域都以物理像素计。

| `GraphicsDevice` 成员 | 调用说明 |
| --- | --- |
| `Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const` | 创建 sRGB 纹理并上传从左上角开始、紧密排列的非预乘 RGBA8。尺寸须为正，字节数须等于 `width × height × 4`。末尾参数设为 true 时生成 mipmap。须在可用设备的所属线程调用。 |
| `Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const` | 同步解码图像文件并上传。解码器读取第一张图像，应用方向元数据，并转为非预乘 sRGB RGBA8。须在可用设备的所属线程调用。 |

`Texture` 是 GPU 像素及其创建设备的共享句柄。复制后共享像素和之后的更新。移动会转移句柄。`Reset()` 或析构会释放该句柄持有的引用，尚未完成的绘制可继续持有资源。

| `Texture` 成员 | 调用说明 |
| --- | --- |
| `Texture() noexcept` | 构造空句柄。 |
| `bool IsValid() const noexcept` | 检查句柄是否持有纹理资源。可通过 `GetDevice()` 取得其设备并查询设备状态。 |
| `explicit operator bool() const noexcept` | 等同于 `IsValid()`。 |
| `PixelSize GetSize() const` | 返回纹理像素尺寸。空句柄返回零尺寸。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回共享设备句柄。空纹理返回空设备。返回的句柄可在纹理销毁后继续使用。 |
| `void Update(PixelRegion region, std::span<const std::uint8_t> rgba8)` | 用从区域左上角起、紧密排列的 `region.width × region.height × 4` 字节 RGBA8 替换纹理内的非空 `PixelRegion`，已有 mipmap 时会重新生成。须在所属线程调用，上传前会等待设备空闲。所有尚未提交的帧中，已录制的该纹理绘制都会采样更新后的像素。无效句柄、区域或字节数会抛出 `UsageError`。 |
| `void Reset() noexcept` | 释放当前句柄对纹理和设备的引用，使其变为空句柄。 |

#### 采样纹理

在活动帧内，`DrawTexture(destination, texture)` 会把整张纹理画到目标矩形。目标矩形用逻辑点表示，纹理须属于当前窗口的设备。默认使用线性过滤，按纹理的原色绘制。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `void DrawTexture(Rect destination, const Texture& texture)` | 使用默认选项绘制整张纹理。 |
| `void DrawTexture(Rect destination, const Texture& texture, const TextureOptions& options)` | 按字段名指定选项，例如 `{.filter = vk_window_lib::Canvas::Filter::Nearest}`。 |

绘制精灵图集时，用 `source_pixels` 按纹理像素选出其中一帧。放大像素画时，可以把过滤方式设为 `Canvas::Filter::Nearest`，让像素边缘保持清晰。

| 字段 | 含义 |
| --- | --- |
| `std::optional<Rect> source_pixels{}` | 可选的浮点源矩形，单位为纹理像素。留空选择整张纹理。正尺寸的矩形必须完全位于纹理内，任一边长非正时跳过绘制。 |
| `float rotation_degrees = 0.0f` | 绕目标矩形中心顺时针旋转的角度，默认为零。 |
| `Filter filter = Filter::Linear` | 默认为 `Canvas::Filter::Linear`。最近邻采样使用 `Canvas::Filter::Nearest`。其他枚举值抛出 `ArgumentError`。 |
| `Color tint = color_white` | 乘到颜色和不透明度上的非预乘 sRGB 颜色，默认为 `color_white`。 |

两个重载都会保留纹理资源引用。`Present()` 之前调用 `Update()`，本帧中先前录制的绘制也会读取更新后的像素。同一帧需要显示两个版本时，应分别创建两份纹理。复制句柄会共享像素。

#### 在后台解码图像

`Texture::LoadTask` 在后台解码图像，任务只能移动。在设备所属线程取出结果时，解码后的像素才会上传到 GPU。可以用 `Wait` 等待纹理就绪，也可以在事件循环里调用 `TryTake`，让程序在解码期间继续响应输入。

| `Texture::LoadTask` 成员 | 调用说明 |
| --- | --- |
| `LoadTask() noexcept` | 构造空任务。 |
| `LoadTask(LoadTask&& other) noexcept` | 转移 `other` 的任务所有权，使其变为空任务。 |
| `LoadTask& operator=(LoadTask&& other) noexcept` | 转移 `other` 的任务所有权并替换当前任务。释放未完成的当前任务时可能阻塞。 |
| `~LoadTask()` | 释放任务。销毁未完成后台解码的最后一个持有者时，可能阻塞至解码结束。 |
| `static LoadTask Start(std::string path, bool generate_mipmaps = false)` | 静态工厂函数，启动后台解码，并为后续上传保存 mipmap 选项。 |
| `bool IsValid() const noexcept` | 返回任务是否仍持有可取出的解码结果，尚在解码的任务也返回 true。 |
| `bool IsReady() const` | 解码结束时返回 true，包括解码失败的情况。任务为空或已取走结果时抛出 `StateError`。查询会立即返回，解码错误留到取结果时抛出。 |
| `Texture Wait(const GraphicsDevice& device)` | 验证任务和设备，等待解码并在调用线程上传。无效任务或设备抛出 `StateError`。有效但不可用的设备抛出 `DeviceUnavailableError`。一旦取出解码结果，即使解码或上传抛出异常，任务也已消耗。 |
| `std::optional<Texture> TryTake(const GraphicsDevice& device)` | 仅在解码进行中返回空值。任务为空或已取走结果时抛出 `StateError`。就绪后按 `Wait(device)` 的规则校验设备并上传。 |

### 离屏绘制与着色器

如果你想复用固定的网格或背景，可以先把它画进纹理，之后每一帧直接采样。需要给图层调色时，同一张纹理也可以作为着色器的输入。

[graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp) · [shader.hpp](../include/vk_window_lib/shader.hpp) · [drawing.hpp](../include/vk_window_lib/drawing.hpp)

#### 绘制到纹理

画布可以把绘制结果写入一张渲染纹理。创建纹理时用物理像素指定宽高，往里面画图时仍使用窗口的逻辑坐标。

| `GraphicsDevice` 成员 | 调用说明 |
| --- | --- |
| `Texture CreateRenderTexture(PixelSize size) const` | 在可用设备的所属线程创建单层 GPU 渲染目标。宽和高均为物理像素数，须为正且在设备限制内。首次采样前须提交一次离屏帧。 |

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `void RedrawTexture(const Texture& target, Color background = color_transparent)` | 在空闲画布上开始全量离屏帧，窗口隐藏时也可调用。清空目标纹理，重置变换与裁剪，并使用窗口当前的逻辑点缩放比例和字形缓存。 |

包含 `<vk_window_lib/texture.hpp>`。下面先在窗口帧回调开始前把圆画进 `layer`。`Present()` 成功时返回 `Presented`，此后即可采样。取消离屏帧会保留纹理上次提交的内容和窗口画布。

```cpp
auto layer = window.GetDevice().CreateRenderTexture({256, 256});
auto& canvas = window.GetCanvas();
canvas.RedrawTexture(layer);
canvas.DrawCircle({32, 32}, 16, vk_window_lib::color_white);
(void)canvas.Present();
bool dirty = true;
```

每次提交离屏帧都会替换图层的内容。只需刷新窗口时，直接在窗口帧回调中绘制已有的 `layer`。`dirty` 跨迭代保存，收到重绘请求时置为 true，成功呈现后才清除。

```cpp
if (dirty && canvas.Redraw())
{
    canvas.DrawTexture({0, 0, 128, 128}, layer);
    dirty = canvas.Present() == vk_window_lib::Canvas::PresentResult::Retry;
}
```

`RedrawTexture` 的目标须为渲染纹理，设备不匹配时抛出 `DeviceMismatchError`。首次提交前或任一画布正在向该纹理录制时，`DrawTexture` 抛出 `TextureUsageError`。同时向同一纹理开始第二个绘制帧，或通过 `Texture::Update` 从 CPU 更新渲染纹理，也会抛出 `TextureUsageError`。采样结果遵循队列提交顺序。

#### 编译与使用着色器

给矩形中的每个像素指定颜色，可以实现片元函数 `shade(vec2 uv)`。在设备所属线程用 `CreateShader` 编译，然后在活动帧里调用 `DrawShader`。复制得到的 `Shader` 句柄共享同一设备上的已编译管线。

| `GraphicsDevice` 成员 | 调用说明 |
| --- | --- |
| `Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const` | 在可用设备的所属线程编译 GLSL 函数。片元函数必填，省略顶点源码时使用标准顶点变换。 |

| `Shader` 成员 | 调用说明 |
| --- | --- |
| `Shader() noexcept` | 创建空着色器句柄。复制已编译的句柄会共享管线。 |
| `bool IsValid() const noexcept` | 检查句柄是否持有已编译的管线。 |
| `GraphicsDevice GetDevice() const noexcept` | 按值返回创建设备，空着色器返回空设备。 |

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `void DrawShader(Rect destination, const Shader& shader, const Texture* source = nullptr, const Shader::Parameters& parameters = {})` | 在活动帧内对目标矩形着色，遵循当前变换与裁剪。绘制时复制参数并持有着色器及可选源纹理，直至 GPU 完成。空着色器抛出 `ArgumentError`，设备不匹配抛出 `DeviceMismatchError`。源纹理遵循 `DrawTexture` 的采样规则。目标任一边长非正时，在校验句柄后跳过绘制。 |

`Shader::Parameters` 的类型是 `std::array<std::array<float, 4>, 4>`。省略参数块时各分量均为零。

| GLSL 接口 | 说明 |
| --- | --- |
| `vec4 shade(vec2 uv)` | 必需的片元函数。UV 从左上角 `(0, 0)` 延伸到右下角 `(1, 1)`。返回线性、非预乘 RGBA，画布在混合前预乘输出。 |
| `vec4 sampleSource(vec2 uv)` | 片元采样函数，返回线性过滤后的线性、非预乘 RGBA。可采样上传的纹理或已提交的渲染纹理。省略源纹理时采样为不透明白色。 |
| `vec2 vertex(vec2 position, vec2 uv)` | 可选的顶点函数。输入是经画布变换后的目标像素坐标，Y 向下。返回值使用同一坐标系。省略时沿用传入位置。 |
| `canvas.targetSize`、`canvas.params[0..3]` | 两个阶段均可读取目标的物理像素尺寸和四组 `vec4` 参数。C++ 的 `Shader::Parameters` 是 4 × 4 浮点数组，省略时各分量为零。 |

传入 GLSL 函数定义，可包含辅助函数。库提供 GLSL 450 版本声明、`main`、阶段输入输出、纹理绑定和推送常量块。支持的 SPIR-V 能力有 `Shader`、`Matrix`、`ImageQuery` 和 `DerivativeControl`。源码、接口出错或使用了不支持的能力时会抛出 `ShaderError`，消息会指出出错的阶段。

下面的着色器采样上一节的 `layer`，用 `canvas.params[0].x` 控制原色和灰度之间的混合比例。在帧回调开始前编译一次即可。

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

回到窗口帧回调，把原来的 `DrawTexture` 换成 `DrawShader`。这里沿用上一节的画布、已提交的图层和跨迭代保存的 `dirty` 标志。

```cpp
if (dirty && canvas.Redraw())
{
    canvas.DrawShader({0, 0, 200, 120}, grayscale, &layer, parameters);
    dirty = canvas.Present() == vk_window_lib::Canvas::PresentResult::Retry;
}
```

### 检查绘制结果与诊断故障

读回画布可以查看窗口实际绘制的像素。要了解生成画面时做了多少工作，可以按窗口统计绘制次数，也可以按设备统计各窗口的上传量。

[drawing.hpp](../include/vk_window_lib/drawing.hpp) · [graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [errors.hpp](../include/vk_window_lib/errors.hpp)

#### 读回像素与绘制统计

窗口帧呈现后，等画布空闲即可读回像素。读回区域以 `Canvas::GetCanvasSize()` 为界，原生帧缓冲的 `Window::GetFramebufferSize()` 可能给出不同尺寸。

| `Canvas` 成员 | 调用说明 |
| --- | --- |
| `PixelSize GetCanvasSize() const` | 离屏绘制期间返回目标纹理的物理像素尺寸，其他时候返回窗口画布的物理像素尺寸。 |
| `std::vector<std::uint8_t> ReadPixels(PixelRegion region) const` | 窗口呈现后，在画布空闲时读取完全位于窗口画布内的非空 `PixelRegion`。返回从左上角开始、紧密排列的非预乘 sRGB RGBA8。状态或区域无效时抛出 `UsageError`。 |
| `Stats GetStats() const` | 返回此窗口的累计绘制与呈现计数。 |

**`Canvas::Stats`**

每个窗口的计数从零开始。对同一画布的两次读数取差即可得到区间统计。

| 字段 | 说明 |
| --- | --- |
| `uint64_t recorded_draws = 0` | 窗口和离屏绘制在批处理后实际录制的命令数。 |
| `uint64_t presentation_copy_pixels = 0` | 已录制的画布到交换链转换所覆盖的像素数。当前 Vulkan 后端每次呈现都复制整张画布，`RedrawRegion` 开始的局部帧也一样。 |

#### 检查资源归属与上传量

要在另一个窗口复用纹理或着色器，可以先用那个窗口的设备调用 `CanUse` 检查归属。渲染纹理还需要有已提交的图像，且当前没有画布正在向它写入，才能采样。

| `GraphicsDevice` 成员 | 调用说明 |
| --- | --- |
| `bool CanUse(const Texture& texture) const noexcept`<br>`bool CanUse(const Shader& shader) const noexcept` | 检查设备可用、资源有效且设备相同。采样渲染纹理还要求已有提交的图像、且当前没有画布正在写入。 |
| `UploadStats GetUploadStats() const` | 在设备所属线程读取累计上传计数。设备丢失后仍可读取，空句柄抛出 `StateError`。 |

| 对象关系 | 说明 |
| --- | --- |
| `Application` / `Window` | 两者都持有共享原生运行环境。`Window` 可以独立取得该环境。`Application::PumpEvents()` 处理所有已注册窗口的事件并发布输入快照。最后一个持有者释放后，运行环境关闭。 |
| `Window` → `Canvas`, `Input` | 窗口拥有这两个对象，`GetCanvas()` 和 `GetInput()` 返回的引用随窗口销毁而失效。每个窗口分别持有事件队列、绘制目标和字形缓存。 |
| `Window` → `GraphicsDevice` → `Texture`、`Shader` | 窗口、纹理和着色器都通过 `GetDevice()` 返回共享设备句柄。纹理与着色器持有其创建设备。将设备传入另一窗口的选项，即可跨窗口复用这些资源。 |
| `Texture::LoadTask` → `GraphicsDevice` | 后台解码只需要文件路径。取出结果时，需在可用设备的所属线程上完成像素上传。 |

**`GraphicsDevice::UploadStats`**

引用同一设备的句柄读取同一组计数。对同一设备的两次读数取差，即可统计这段时间内该设备所有窗口、字形图集与纹理的上传工作。

| 字段 | 说明 |
| --- | --- |
| `std::uint64_t texture_upload_bytes = 0` | 写入上传暂存区的字节数，含对齐填充。 |
| `std::uint64_t upload_submissions = 0` | 已提交的上传批次数。 |
| `double upload_wait_ms = 0` | 等待上传栅栏的时间，单位为毫秒。 |

#### 区分故障与处理设备丢失

各调用的说明列出了抛出异常的条件。要集中处理同类故障，可以捕获它们的共同基类。表中箭头指向直接基类。

| 异常类型与直接基类 | 说明 |
| --- | --- |
| `FontUsageError` → `UsageError` | 字体配置无效或字形前置条件未满足。 |
| `FontConfigurationError` → `FontUsageError` | 字号、排版选项、对齐方式或图集配置无效。 |
| `GlyphCacheMissError` → `FontUsageError` | 绘制或测量墨迹前未缓存所需字形。 |
| `GlyphUnavailableError` → `FontUsageError` | 字体来源无法提供所需字形。 |
| `TextureUsageError` → `UsageError` | 纹理句柄、像素区域或像素缓冲区无效。 |
| `DeviceMismatchError` → `TextureUsageError` | 纹理或着色器属于另一图形设备。 |
| `WindowError` → `Error` | 原生窗口操作失败。 |
| `GraphicsError` → `Error` | 渲染后端无法完成图形操作。 |
| `ShaderError` → `GraphicsError` | GLSL 编译或着色器接口验证失败。 |
| `DeviceUnavailableError` → `GraphicsError` | 设备或其配置无法执行所请求的操作。 |
| `SurfaceError` → `GraphicsError` | 原生 surface 或所需呈现能力不可用。 |
| `UploadError` → `GraphicsError` | 共享上传上下文在失败后无法继续。 |
| `GraphicsMemoryError` → `GraphicsError` | 无法分配兼容的图形内存。 |
| `FontError` → `Error` | 系统字体引擎或字形图集无法完成所请求的工作。 |
| `FontLoadError` → `FontError` | 无法加载字体或字体实例。 |
| `FontLayoutError` → `FontError` | 文字排版失败。 |
| `FontRasterizationError` → `FontError` | 字形位图生成失败。 |
| `FontCapacityError` → `FontError` | 字形位图超出单页尺寸，或字体来源无法再注册字体。 |
| `ImageError` → `Error` | 无法读取或解码图像。 |
| `ImageOpenError` → `ImageError` | 无法打开图像来源。 |
| `ImageDecodeError` → `ImageError` | 图像解码或转换失败。 |
| `ImageFormatError` → `ImageError` | 图像尺寸超出可支持的表示范围。 |
| `VulkanError` → `GraphicsError` | Vulkan 操作失败，保留原始结果码。 |
| `DeviceLostError` → `VulkanError` | Vulkan 报告图形设备丢失。该设备上的资源已无法提交工作。 |

遇到 `DeviceLostError` 后，先销毁受影响的窗口，再以空设备选项创建窗口。在新设备上重新创建纹理和着色器，并为每个新画布重新准备字形。

#### 读取诊断与原生错误码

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
