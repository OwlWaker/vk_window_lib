# vk_window_lib API

English · [中文](#中文)

[Dependencies and lifetimes](#dependencies-and-lifetimes) · [Coordinates and value types](#coordinates-and-value-types) · [Application](#application) · [Window](#window) · [Canvas](#canvas) · [Input](#input) · [Graphics device and textures](#graphics-device-and-textures) · [Errors](#errors) · [Palette and version](#palette-and-version)

### Dependencies and lifetimes

Public names belong to `vk_window_lib`. Build and link with the CMake target `vk_window_lib::vk_window_lib`. See the [build commands](../README.md#run-the-calculator) and [installation and linking](../README.md#install-and-link).

| Dependency | Description |
| --- | --- |
| C++20, Xcode command-line tools, CMake 3.25+, Vulkan headers, `glslc` | Required to build the library from source. `glslc` compiles GLSL to SPIR-V embedded in the library. |
| GLFW, Cocoa (AppKit), QuartzCore, IOKit, Threads | Bundled GLFW provides native windows and events and links IOKit and the CMake threads target. The Cocoa bridge controls the native window and attaches the QuartzCore Metal layer used for presentation. |
| Vulkan, MoltenVK | Vulkan handles rendering, GPU resources and presentation. The default build links MoltenVK directly on macOS. `VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` links the Vulkan loader and uses an installed MoltenVK ICD at runtime. |
| CoreText, CoreGraphics, CoreFoundation, ImageIO | CoreText shapes text and selects fallback fonts. CoreGraphics rasterizes glyphs and converts image pixels. CoreFoundation supports the system objects used by these APIs. ImageIO decodes image files. |

| Relationship | Description |
| --- | --- |
| `Application` / `Window` | Each holds the shared native runtime. `Window` can acquire it independently. `Application::PollEvents()` pumps events and publishes snapshots for all registered windows. The runtime shuts down after the last such owner releases it. |
| `Window` → `Canvas`, `Input` | The window owns both objects. References returned by `GetCanvas()` and `GetInput()` expire with that window. Each window has its own event queue, drawing target and glyph cache. |
| `Window` → `GraphicsDevice` → `Texture` | The window exposes its shared device handle. Pass that handle in another window’s options to use textures across both windows. Each texture retains its creating device and can be drawn only by a canvas on that device. |
| `Texture::LoadTask` → `GraphicsDevice` | Background decoding needs only a file path. Taking the result requires a usable device on its owning thread and uploads the decoded pixels there. |

Create, use and destroy native windows on the main thread. Pump or wait for events between drawing frames. Texture uploads also run on the device’s owning thread.

### Coordinates and value types

[types.hpp](../include/vk_window_lib/types.hpp)

Canvas coordinates start at the content area’s top left. X increases rightward and Y downward. Window placement uses screen logical coordinates, which may be negative. Canvas geometry and text use logical points. Framebuffer dimensions, texture regions and readback use physical pixels. The canvas applies display scale to logical coordinates.

| Type or function | Description |
| --- | --- |
| `Color` | `r`, `g`, `b` are straight sRGB components and `a` is linear opacity. Normalized values are in [0, 1]. `Color{}` is transparent black. |
| `MakeColor(r, g, b, a)` | Constructs a `Color` from four components as supplied. Normalize byte color values before passing them in. |
| `Size` | `float width` and `height` in logical points. Both default to zero. |
| `PixelSize` | `int width` and `height` in physical pixels. Both default to zero. |
| `PixelRegion` | Integer rectangle with `x`, `y`, `width`, `height`, all defaulting to zero. The left and top edges are included and the right and bottom edges are excluded. |
| `Point` | `float x` and `y`. The receiving API determines their units. |
| `Point()` | Creates the origin `(0, 0)`. |
| `Point(x, y)` | Sets the two coordinates. |
| `Point::operator+(other)` | Returns the component-wise sum. |
| `Rect` | Float rectangle with top-left `x`, `y` and spans `w`, `h`. |
| `Rect()` | Creates a zero-sized rectangle at the origin. |
| `Rect(x, y, w, h)` | Stores the inputs as supplied, including negative spans. Each receiving API defines which spans it accepts. |
| `Rect::Contains(px, py)` | Tests a point against `[x, x + w) × [y, y + h)`. |
| `Rect::GetRight()` | Returns `x + w`. |
| `Rect::GetBottom()` | Returns `y + h`. |
| `Rect::GetCenterX()` | Returns `x + w / 2`. |
| `Rect::GetCenterY()` | Returns `y + h / 2`. |
| `Rect::GetTopLeft()` | Returns `Point{x, y}`. |
| `Rect::FromSize(w, h)` | Returns `Rect{0, 0, w, h}`. |
| `Transform2D` | Affine transform. The default is identity. `m00`, `m01`, `m10`, `m11` form the linear matrix and `tx`, `ty` are translations. For a column vector the output is `(m00*x + m01*y + tx, m10*x + m11*y + ty)`. |
| `Transform2D::IsIdentity()` | Compares all six components with identity exactly. |
| `Transform2D::TryInvert(inverse)` | Returns true and writes the inverse when it can be represented with finite floats. On failure, returns false and leaves `inverse` unchanged. |
| `Transform2D::ToTransformed(point)` | Maps a point through the matrix. Throws `UsageError` if the result cannot be represented by finite floats. |
| `Transform2D::Translation(x, y)` | Creates a horizontal and vertical translation. |
| `Transform2D::Rotation(degrees)` | Rotates around the origin in degrees. Positive angles are clockwise in Y-down coordinates. |
| `Transform2D::Scale(x, y)` | Scales each axis independently. Zero makes the transform singular and a negative factor reflects that axis. |
| `Transform2D::operator*(other)` | Composes transforms. The right-hand operand acts on the point first. Throws `UsageError` if the product cannot be represented by finite floats. |

### Application

[application.hpp](../include/vk_window_lib/application.hpp)

`Application` owns a reference to the shared window runtime and exposes the event pump, application quit state and screen queries. It is neither copyable nor movable.

| Function | Description |
| --- | --- |
| `Application()` | Acquires the runtime on the main thread, initializing it if needed. |
| `~Application()` | Releases its runtime reference. Destruction on another thread or during native dispatch terminates the process. |
| `PollEvents() → bool` | Pumps native events, publishes snapshots for all windows and synchronizes drawing sizes. Returns false on application quit. Callback exceptions are rethrown after publication. Recursive dispatch raises `UsageError`. |
| `WaitEvents()` | Blocks until native events arrive. Call outside dispatch. A subsequent `PollEvents()` publishes the snapshot. |
| `WaitEvents(seconds)` | Timed wait with the same publication behavior. The timeout must be finite and positive, in seconds. |
| `Wake()` | Static, nonthrowing wake-up for a running event loop. May be called from a worker thread. |
| `IsQuitRequested() → bool` | Reads the application-level quit flag. To detect a request for one window, read its `CloseRequested` event. |
| `Now() → double` | Static query of the initialized runtime clock in seconds, suitable for interval measurements. |
| `GetPrimaryWorkArea() → Rect` | Static query of the primary screen’s usable rectangle in screen logical points. Throws `WindowError` if unavailable or invalid. |
| `GetPrimaryRefreshRate() → std::optional<int>` | Static query of the primary display mode’s refresh rate in hertz. Returns empty when no primary monitor or mode is available. |

### Window

[window.hpp](../include/vk_window_lib/window.hpp)

`Window` owns a native macOS window, an `Input` and a `Canvas`. It is neither copyable nor movable. The options determine the initial state and the methods below operate on the created window.

#### Window::Options

| Field and default | Description |
| --- | --- |
| `width = 800`, `height = 450` | Initial content size in logical points. Both must be positive and within `size_limits`. |
| `title = "VK Window Lib"` | Initial system title. Embedded NUL is invalid. |
| `position = std::nullopt` | Optional screen logical top-left of the content area. When set, components must be finite and representable as integers and are truncated toward zero. When empty, the system chooses the position. |
| `size_limits{}` | Size constraints for interactive and programmatic resizing. |
| `resizable = true` | Enables resizing from the window edges. |
| `allow_fullscreen = true` | Enables the system window button’s fullscreen action. |
| `mouse_passthrough = false` | When enabled, directs pointer input to windows below. |
| `visible = true` | Shows the window once resources and styling are ready. |
| `focus_on_show = true` | Activates the window when initially shown. |
| `floating = false` | When enabled, places the window above ordinary windows. |
| `maximized = false` | Starts maximized when enabled. Requires `resizable`. |
| `decorated = true` | Enables the system title bar and borders. |
| `title_visible = true` | Displays title text when the title bar supports it. A transparent framebuffer hides the title text. |
| `window_controls_visible = true` | Shows the macOS window buttons on decorated windows. |
| `full_size_content = false` | Extends content into the title bar. Explicitly enabling it requires `decorated`. Transparent decorated windows enable the extension automatically. |
| `titlebar_region{}` | Initial custom title bar hit region in content coordinates. All components must be finite. A nonpositive width or height disables it. |
| `shadow = true` | Enables the native outer window shadow. |
| `transparent = false` | Enables transparent framebuffer composition and hides the system title bar’s background and title text. Choosing a backdrop also enables this mode. |
| `backdrop{}` | Initial native backdrop configuration. The default material is `None`. |
| `vsync = true` | Uses FIFO presentation. When false, prefers immediate presentation with FIFO as fallback. |
| `font{}` | Initial `Canvas::Font` configuration. |
| `device{}` | Explicit shared device. An empty handle lets the runtime reuse a usable device or create one. |
| `event_queue_capacity = 4096` | Positive capacity for the per-window event queue. See [input](#input) for overflow behavior. |

#### Window::SizeLimits

| Field | Description |
| --- | --- |
| `min_width` | Optional positive minimum width in logical points. |
| `min_height` | Optional positive minimum height in logical points. |
| `max_width` | Optional maximum width in logical points. When set, it must be positive and at least the corresponding minimum. Leave empty for no upper bound. |
| `max_height` | Optional maximum height in logical points, with the same rules as `max_width`. |

All four fields are `std::optional<int>` and default to empty. Window dimensions must be positive. Invalid bounds raise `ArgumentError`.

#### Window::Backdrop

| Field and default | Description |
| --- | --- |
| `material = Material::None` | Selects the native effect. |
| `within_window = false` | For AppKit visual-effect materials, enables compositing within the window when true and behind the window when false. |
| `state = State::FollowsWindowActiveState` | Selects the activation appearance of AppKit visual-effect materials. |
| `emphasized = false` | Enables the emphasized appearance for AppKit visual-effect materials. |
| `corner_radius = 0` | Finite nonnegative masking radius in logical points. Zero leaves the square bounds unmasked. |
| `clear_glass = false` | Selects the clearer style for Liquid Glass when available. |
| `tint = std::nullopt` | Optional Liquid Glass tint as a `Color` with finite components. |
| `interactive = false` | Enables Liquid Glass interactive feedback on macOS 27 and later when built with a supporting SDK. |

| Material | Description |
| --- | --- |
| `None` | Disables the effect. |
| `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | Native materials for title bars, selections, menus, popovers and sidebars, respectively. |
| `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | Native header/footer, sheet, window background and HUD materials. |
| `FullScreenUI`, `ToolTip`, `ContentBackground` | Native fullscreen UI, tooltip and content area materials. |
| `UnderWindowBackground`, `UnderPageBackground` | Native materials beneath a window background and document page, respectively. |
| `Glass` | Uses `NSGlassEffectView` on macOS 26 and later when built with a supporting SDK. Otherwise uses `UnderWindowBackground`. |
| `Count` | Enum range sentinel. Passing it as a material raises `ArgumentError`. |

| State | Description |
| --- | --- |
| `FollowsWindowActiveState` | Tracks the window’s activation state. |
| `Active` | Forces active appearance. |
| `Inactive` | Forces inactive appearance. |
| `Count` | Enum range sentinel. Passing it as a state raises `ArgumentError`. |

#### Window functions

| Function | Description |
| --- | --- |
| `Window()` | Creates a window with default `Options`. |
| `Window(const Options& options)` | Validates options and creates native and drawing resources. Invalid options raise `UsageError` subclasses. |
| `~Window()` | Releases drawing resources before the native window. Destruction during native dispatch or on a different thread terminates the process. |
| `GetCanvas() → Canvas&` | Borrows the window’s drawing interface. The const overload returns `const Canvas&`. |
| `GetInput() → Input&` | Borrows the window’s input interface. The const overload returns `const Input&`. |
| `GetGraphicsDevice() → GraphicsDevice` | Returns a shared handle to the device used by this window. |
| `GetNativeHandle() → void*` | Returns a borrowed `NSWindow*` as `void*`. Its lifetime is bounded by this window. |
| `RequestClose()` | Enqueues `CloseRequested`. The caller decides whether to hide or destroy the window after receiving the event. |
| `SetLiveResizeCallback(callback)` | Sets a synchronous AppKit interactive-resize callback. Pass an empty function to clear it. Finish or cancel any frame before returning. Exceptions cancel the frame and are rethrown by a later `Application::PollEvents()`. Replacing a running callback affects subsequent events. |
| `Show(activate = true)` | While idle, shows the window. Activating a minimized window restores it first. Pass false to show without requesting focus. |
| `Hide()` | While idle, hides the window. |
| `Focus()` | Requests focus for a visible window. A hidden window raises `StateError`. |
| `RequestAttention()` | Requests a one-time system attention prompt. |
| `Minimize()` | While idle, minimizes the window. |
| `Maximize()` | While idle, maximizes a resizable window in windowed mode. |
| `Restore()` | While idle, restores the window from minimized or maximized state. |
| `SetFloating(enabled)` | Switches between normal and floating window levels. |
| `SetResizable(enabled)` | While idle and windowed, changes whether edges can be dragged to resize. Disabling restores a maximized window first. |
| `SetMousePassthrough(enabled)` | Chooses whether pointer input reaches the windows below. |
| `Move(x, y)` | Moves the content area’s top left to integer screen logical coordinates in windowed mode. |
| `Resize(width, height)` | While idle and windowed, sets the logical content size. Both inputs must be positive and satisfy the current limits. |
| `SetSizeLimits(limits)` | While idle, validates and applies `SizeLimits`. In windowed mode it also clamps the current size. |
| `SetTitle(title)` | Copies the system title. Raises `ArgumentError` on embedded NUL. |
| `SetTitlebarRegion(region)` | Updates the custom title bar hit region in logical content coordinates for native dragging and title bar double-click actions. A nonpositive extent disables it. All components must be finite. |
| `SetBackdrop(options)` | While idle, changes the native backdrop. Non-`None` requires a transparent framebuffer enabled when the window was created. Failed native creation keeps the previous effect. |
| `IsVisible() → bool` | Reports whether the window is shown. |
| `IsPresentable() → bool` | Reports whether the window is visible and not minimized. `Canvas::Redraw()` determines whether a drawing target was acquired. |
| `IsMinimized() → bool` | Reports whether the window is minimized. |
| `IsMaximized() → bool` | Reports whether the window is maximized. |
| `IsFullscreen() → bool` | Reports whether the window is in system fullscreen mode. |
| `IsFloating() → bool` | Reports whether the window is at the floating level. |
| `IsResizable() → bool` | Reports whether edge dragging can resize the window. |
| `IsMousePassthrough() → bool` | Reports whether pointer input passes through the window. |
| `IsFocused() → bool` | Reports whether the window has keyboard focus. |
| `GetDisplayScale() → float` | Returns the current native scale from logical points to physical pixels. |
| `GetTitlebarRegion() → Rect` | Returns the current custom title bar hit region. |
| `GetBackdrop() → Backdrop` | Returns the current requested backdrop configuration. |
| `GetPixelSize() → PixelSize` | Queries the native framebuffer size in pixels. Use `Canvas::GetPixelSize()` to bound canvas readback. |
| `GetPosition() → Point` | Returns the content area’s top left in screen logical coordinates. |
| `GetSize() → Size` | Returns the current logical content size. |
| `GetSizeLimits() → SizeLimits` | Returns the currently configured logical bounds. |

### Canvas

[drawing.hpp](../include/vk_window_lib/drawing.hpp)

`Canvas` records drawing into its window’s target. Borrow it from `Window::GetCanvas()`. It is neither copyable nor movable. Shapes and text are recorded in paint order, and blending uses linear premultiplied color.

#### Frames and readback

An idle canvas has no active frame. A successful `Redraw` or `RedrawRegion` must be followed by `Present` or `CancelDrawing`. Geometry, drawing, transform and clipping commands below require an active frame. A drawing argument error rolls back that call. Other recording failures can cancel the frame.

| Function | Description |
| --- | --- |
| `Redraw(background = {}) → bool` | Begins a full frame, resets transform and clipping, and fills with the supplied background. The default is transparent black. Returns false when temporarily unavailable. |
| `RedrawRegion(region, background = {}) → bool` | Begins a partial frame in a logical rectangle and preserves previously presented pixels outside it. Returns false when the clipped rectangle is empty, no valid full frame is available, or drawing is temporarily unavailable. Resizing, scale changes or cancellation can require a full redraw. |
| `Present()` | Submits the active frame for presentation. The frame ends even if submission throws. |
| `CancelDrawing()` | Discards unsubmitted work. Safe to call while idle and safe to repeat. The next partial redraw may require a new full frame first. |
| `NeedsPresentationRetry() → bool` | Indicates that the caller should schedule another drawing attempt. |
| `IsDrawingUsable() → bool` | Nonthrowing query of drawing backend health. |
| `GetPixelSize() → PixelSize` | Returns the physical canvas extent used for drawing and readback. |
| `ReadPixels(region) → std::vector<std::uint8_t>` | While idle after presentation, reads a nonempty `PixelRegion` fully contained in the canvas. Returns tightly packed straight sRGB RGBA8 from top left. Invalid state or region raises `UsageError`. |
| `GetStats() → Stats` | Returns cumulative counters. Subtract two readings to measure an interval. |

#### Canvas::Stats

All fields start at zero. Draw and presentation statistics belong to the window. Upload statistics belong to the shared device.

| Field | Description |
| --- | --- |
| `recorded_draws` | Draw commands recorded after batching. |
| `texture_upload_bytes` | Bytes written to upload staging, including alignment padding. |
| `upload_submissions` | Submitted upload batches. |
| `upload_wait_ms` | Time waiting for upload fences, in milliseconds. |
| `presentation_copy_pixels` | Pixels covered by recorded canvas-to-swapchain conversions. |

#### Shapes, transforms and clipping

`Canvas::CornerRadii` stores `top_left`, `top_right`, `bottom_right` and `bottom_left` in clockwise order, in logical points. Each defaults to zero. Geometry and transformed coordinates must be finite and representable.

| Function | Description |
| --- | --- |
| `DrawRect(rect, fill, border = {}, thickness = 0)` | Fills a rectangle. A positive `thickness` draws an inward border of that logical width. |
| `DrawRoundedRect(rect, radius, fill, border = {}, thickness = 0)` | Draws a filled rectangle with one radius for all four corners and an optional inward border. |
| `DrawRoundedRect(rect, radii, fill, border = {}, thickness = 0)` | Takes a `CornerRadii` so each corner has its own radius. |
| `DrawRoundedOutline(rect, radius, color, thickness = 1)` | Draws only the inward outline with a uniform corner radius. The default width is one logical point. |
| `DrawRoundedOutline(rect, radii, color, thickness = 1)` | Draws the inward outline with four independent corner radii. |
| `DrawCircle(center, radius, color)` | Draws a filled circle. The center and radius retain logical subpixel precision. |
| `DrawCircleOutline(center, radius, color, thickness = 1)` | Draws an inward stroke. Zero thickness skips drawing and a thickness reaching the radius fills the circle. |
| `DrawTriangle(a, b, c, color)` | Draws an antialiased filled triangle. Collinear vertices produce no coverage. |
| `DrawLine(from, to, color, thickness = 1)` | Draws a round-capped segment. `thickness` is the full width. Identical endpoints produce a round dot. |
| `DrawShadow(rect, radius, color, spread)` | Draws a fading shadow outside a rectangle with uniform corner radius. `spread` is the outward distance in logical points. |
| `DrawShadow(rect, radii, color, spread)` | Draws the same outward shadow with four independent corner radii. |
| `PushTransform(transform)` | Saves the current transform and right-multiplies it by the supplied transform. Translations are in logical points. |
| `GetTransform() → Transform2D` | Returns the current transform, initially identity in each frame. |
| `PopTransform()` | Restores the last saved transform. An empty stack raises `StateError`. |
| `ResetTransform()` | Clears the saved transform stack and restores identity. |
| `SetScissor(rect)` | Replaces the current clip within the frame’s redraw region. The rectangle uses target logical coordinates, independent of the transform. An empty clip excludes all drawing. |
| `PushScissor(rect)` | Saves the current clip and intersects it with the supplied target-coordinate rectangle. |
| `PopScissor()` | Restores the last saved clip. An empty stack raises `StateError`. |
| `ClearScissor()` | Restores the frame’s redraw region as the current clip and retains saved clips on the stack. |
| `ClearRect(rect)` | Writes transparent black to the intersection of the rectangle and the redraw region. The rectangle uses target coordinates and ignores the transform and user clip. |

#### Text

Glyph preparation is per window and explicit. Prepare the exact UTF-8 run, including its newlines, before drawing. Shaping can select ligatures and fallback faces. Font size is checked even for empty text. The cache uses `floor(font_size × display_scale + 0.5)` in the range 1–16384 pixels. After a scale change, check or prepare the run again if it maps to a different pixel size.

| Canvas::Font field and default | Description |
| --- | --- |
| `path{}` | Optional font file path. Empty selects the system fallback. NUL is invalid. |
| `atlas_size = 1024` | Edge length of one square, single-channel atlas page in pixels. Minimum 16. |
| `eager = false` | Set true to load the font when constructing the window. Otherwise the font loads when first needed. |

Atlas pages are allocated as needed. Caching another run or pixel font size preserves all existing glyphs. Each size keeps its atlas until all its cached keys are explicitly removed or the window is destroyed.

| Canvas::TextMetrics field | Description |
| --- | --- |
| `width` | Advance width of the line in logical points. |
| `ascent` | Ascender distance above the baseline. |
| `descent` | Descender distance below the baseline. |
| `line_gap` | Additional spacing between lines. |
| `ink_top` | Top of visible ink relative to the baseline, positive downward. |
| `ink_bottom` | Bottom of visible ink in the same coordinates. Both ink fields are zero when ink bounds are omitted or the line has no ink. |

`Canvas::Align` sets horizontal placement for each line independently. `Left` aligns to the left boundary, `Center` centers the line and `Right` aligns to the right boundary.

| Function | Description |
| --- | --- |
| `CacheText(text, font_size)` | While idle, prepares codepoint glyphs, shaped glyphs and subpixel phases for the whole UTF-8 run. Throws `FontCapacityError` if a glyph bitmap cannot fit on a single page or the font face limit is reached. Failed preparation preserves the previously published cache. |
| `RemoveTextCache(text, font_size)` | While idle, removes the run’s glyph keys at that pixel size. Other runs sharing those keys are affected. Removing all keys for the size releases its atlas pages. Partial removal leaves the page packing intact. |
| `IsFontCached(text, font_size) → bool` | While idle, checks that all glyphs are prepared for the run. Empty text returns true with a valid size. |
| `MeasureText(text, font_size, include_ink = false) → TextMetrics` | While idle, measures one line in logical points. Set `include_ink` to request ink bounds after caching the glyphs. |
| `DrawText(rect, text, color, font_size, align = Align::Left, line_spacing = 1)` | Draws prepared UTF-8 in the active frame. Checks every line before recording any part of the run and raises `FontUsageError` for missing glyphs, even for transparent or clipped text. Drawing never rasterizes or caches missing glyphs. `rect.x` and `rect.w` set the alignment span and `rect.y` sets the first line’s top. Height neither clips nor wraps. Newlines advance by `(ascent + descent + line_gap) × line_spacing`. Spacing must be finite and positive. |

#### Texture drawing

Both overloads draw into a logical destination rectangle. `rotation` is clockwise in degrees around its center. Linear filtering is the default. Set `nearest` for nearest-neighbor filtering. Straight sRGB `tint` multiplies color and opacity, with opaque white as the default. The texture must belong to the window’s device.

| Function | Description |
| --- | --- |
| `DrawTexture(destination, texture, rotation = 0, nearest = false, tint = {1, 1, 1, 1})` | Draws the entire texture. |
| `DrawTexture(destination, texture, source, rotation = 0, nearest = false, tint = {1, 1, 1, 1})` | Draws a source rectangle in texture pixel coordinates. A source with positive width and height must lie entirely inside the texture. A nonpositive extent skips drawing. |

### Input

[input.hpp](../include/vk_window_lib/input.hpp)

`Input` is the noncopyable, nonmovable interface borrowed from `Window::GetInput()`. Native callbacks enqueue notifications during `Application::PollEvents()`, `WaitEvents()` or window operations. Each global poll publishes a separate snapshot of keys, buttons, text and scroll. Draining the queue does not consume the snapshot.

| Function | Description |
| --- | --- |
| `PollEvent(event) → bool` | Removes the next event into the output argument. Returns false and leaves it unchanged if the queue is empty. |
| `PollEvent() → std::optional<Event>` | Removes and returns the next event, or returns empty. |
| `IsHovered() → bool` | Queries whether the pointer currently lies over the window’s content area. |
| `GetTextInput() → std::u32string_view` | Borrows committed Unicode code points from the last published snapshot, including repeated characters. Copy it before the next global poll or window destruction if it must outlive either. |
| `GetMousePosition() → Point` | Queries the current pointer relative to the content area’s top left in logical points. Values may lie outside the content area. |
| `GetMousePixelPosition() → Point` | Applies the current display scale to the logical pointer position. The returned pixel coordinates may be fractional. |
| `GetScrollDelta() → Point` | Returns the accumulated scroll in the last published snapshot. Use individual `Scroll` events to distinguish precision and units. |
| `GetDroppedEventCount() → std::size_t` | Returns the cumulative overflow count. When full, the queue normally evicts its oldest event. If the head is `CloseRequested`, the incoming event is dropped. Adjacent move and size updates can coalesce without increasing this counter. |
| `GetState(Key key) → State` | Returns the key’s held and edge flags from the latest snapshot. |
| `GetState(MouseButton button) → State` | Returns the corresponding mouse button flags. |

#### Input identifiers and state

| Type | Description |
| --- | --- |
| `Input::Key` | Logical key identifiers for A–Z, `Zero` through `Nine`, F1–F12, navigation, editing, punctuation and separate left/right modifier keys. Use them for shortcuts and state. Use committed text for characters. `Count` is a range sentinel. |
| `Input::MouseButton` | `Left`, `Right` and `Middle` identify buttons. `Count` is a range sentinel. |
| `Input::State` | `down` reports whether the control is held at publication. `pressed` and `released` report edges since the prior publication and can both be true in the same snapshot. All three default to false. |

| Key group | Exact identifiers |
| --- | --- |
| Control and navigation | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| Modifiers | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| Punctuation | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

#### Input::Event

`Input::Event` is a queued notification. Its `type` field is an `Input::Event::Type` and defaults to `Refresh`. Read the fields listed for the received event.

| Type | Description |
| --- | --- |
| `PointerMove` | `position` is the pointer location in content-area logical coordinates at the event. |
| `MousePress`, `MouseRelease` | `button` identifies the button and `position` gives the location at the event. |
| `Scroll` | `position` gives the event location. `scroll` holds the native-direction delta. `precise` true means logical points, false means wheel steps. |
| `KeyPress`, `KeyRelease` | `key` identifies the logical key, `position` is the pointer at the event, and `shift`, `control`, `alt`, `super` hold the modifier flags. `repeat` marks a system auto-repeat press. |
| `TextInput` | `codepoint` holds one committed Unicode code point. IME pre-edit text does not emit this event. |
| `FocusGained`, `FocusLost` | The window gains or loses keyboard focus. Focus loss clears pending input state. |
| `PointerEnter`, `PointerLeave` | The pointer crosses the content area boundary. Query `GetMousePosition()` if the current location is needed. |
| `Refresh` | A redraw is requested. |
| `Minimized`, `Restored` | The window is minimized or leaves the minimized state. |
| `Maximized`, `Unmaximized` | The window enters or leaves the maximized state. |
| `CloseRequested` | The system or `Window::RequestClose()` requested closure. The caller decides whether to destroy the window. |
| `Moved` | `window_position` holds the content area’s top left in screen logical coordinates. |
| `Resized` | `size` holds the logical content size. |
| `FramebufferResized` | `pixel_size` holds the physical framebuffer dimensions. |
| `ContentScaleChanged` | `content_scale` holds horizontal and vertical logical-to-pixel scale factors. |

### Graphics device and textures

[graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp)

#### GraphicsDevice

`GraphicsDevice` is a copyable and movable shared device handle. Obtain a usable handle from `Window::GetGraphicsDevice()`. Include `texture.hpp` when constructing or receiving the `Texture` values returned by the device.

| Function | Description |
| --- | --- |
| `GraphicsDevice()` | Creates an empty handle. |
| `IsValid() → bool` | Checks whether the handle references device resources. A lost device can still have a valid handle. |
| `IsUsable() → bool` | Returns true when `GetStatus()` is `Ready`. |
| `GetStatus() → Status` | Reports the underlying device’s current status. |
| `GetGeneration() → std::uint64_t` | Returns the device generation identifier, or zero for an empty handle. |
| `IsSameDevice(other) → bool` | Checks whether both handles reference the same device. Two empty handles compare false. |
| `CanUse(texture) → bool` | Checks device usability, texture validity and device identity. |
| `CreateTexture(size, rgba8, generate_mipmaps = false) → Texture` | Creates an sRGB texture and uploads tightly packed straight RGBA8 from top left. Dimensions must be positive and the byte count must equal `width × height × 4`. Set the last argument to generate mipmaps. Requires a usable device and its owning thread. |
| `LoadTexture(path, generate_mipmaps = false) → Texture` | Decodes an image file synchronously and uploads it. The decoder takes the first image, applies its orientation metadata and converts to straight sRGB RGBA8. Requires a usable device and its owning thread. |

| GraphicsDevice::Status | Description |
| --- | --- |
| `Unavailable` | The handle is empty or the device resources cannot currently submit work. |
| `Ready` | The device, shared pipelines and upload context are usable. |
| `Lost` | Vulkan reported device loss. Recreate affected windows and GPU resources on a new device. |

#### Texture

`Texture` is a shared handle to GPU pixels and their creating device. Copying shares both the pixels and later updates. Moving transfers the handle. `Reset()` and destruction release that handle’s references. Pending drawing work can retain the resources until it completes.

| Function | Description |
| --- | --- |
| `Texture()` | Creates an empty handle. |
| `IsValid() → bool` | Checks whether the handle holds a texture resource. Use `GraphicsDevice::CanUse()` to also check the device. |
| `explicit operator bool()` | Equivalent to `IsValid()`. |
| `GetSize() → PixelSize` | Returns texture dimensions in pixels. Returns a zero size for an empty handle. |
| `GetDevice() → const GraphicsDevice&` | Borrows the device member of this handle. An empty texture yields an empty device. Copy the returned device if it must outlive the texture. |
| `Update(region, rgba8)` | Replaces a nonempty `PixelRegion` within the texture with exactly `region.width × region.height × 4` tightly packed RGBA8 bytes from its top left. Rebuilds mipmaps when present. Requires the owning thread and waits for the device to become idle before uploading. An invalid handle, region or byte count raises `UsageError`. |
| `Reset()` | Releases this handle’s texture and device references and leaves it empty. |

#### Texture::LoadTask

This move-only task runs CPU image decoding in the background. GPU upload occurs only when the caller takes a result.

| Function | Description |
| --- | --- |
| `LoadTask()` | Creates an empty task. |
| `~LoadTask()` | Releases the task. Destroying the last owner of an unfinished background decode can block until that decode finishes. |
| `LoadTask(LoadTask&& other)` | Transfers ownership from `other` and leaves it empty. |
| `operator=(LoadTask&& other)` | Replaces the current task by transferring ownership from `other`. Releasing an unfinished current task can block. |
| `Start(path, generate_mipmaps = false) → LoadTask` | Static factory that starts background decoding and stores the requested mipmap policy for upload. |
| `IsValid() → bool` | Reports whether the task still holds a decode result that can be taken, including a pending decode. |
| `IsReady() → bool` | Returns true when decoding has completed, including failed decoding. It does not wait or rethrow the decode exception. |
| `Wait(device) → Texture` | Validates the task and device, waits for decoding and uploads on the calling thread. Invalid task or device raises `StateError`. A valid but unusable device raises `DeviceUnavailableError`. Once the decode result is taken, the task is consumed even if decoding or upload throws. |
| `TryTake(device) → std::optional<Texture>` | Returns empty if the task is empty, consumed or still decoding. When ready, takes the result with the same rules as `Wait(device)`. |

### Errors

[errors.hpp](../include/vk_window_lib/errors.hpp)

Each row gives the direct base class and the failure category. Standard exceptions such as allocation failures can also propagate. Message-only classes accept an explicit `const std::string&` or `const char*` constructor.

| Error type and direct base | Description |
| --- | --- |
| `Error` → `std::runtime_error` | Common library exception base. |
| `UsageError` → `Error` | Invalid API arguments, state or calling order. |
| `ArgumentError` → `UsageError` | A parameter is invalid or outside its accepted range. |
| `StateError` → `UsageError` | The operation is unavailable in the current object or frame state. |
| `ThreadError` → `UsageError` | The caller is on a thread other than the required owner. |
| `FontUsageError` → `UsageError` | Invalid font configuration or unmet glyph precondition. |
| `FontConfigurationError` → `FontUsageError` | Invalid font size, layout option, alignment or atlas configuration. |
| `GlyphCacheMissError` → `FontUsageError` | A required glyph was not cached before drawing or measuring ink. |
| `GlyphUnavailableError` → `FontUsageError` | The font source cannot supply a required glyph. |
| `TextureUsageError` → `UsageError` | Invalid texture handle, pixel region or pixel buffer. |
| `DeviceMismatchError` → `TextureUsageError` | The texture belongs to a different device. |
| `WindowError` → `Error` | A native window operation failed. |
| `GraphicsError` → `Error` | The renderer could not complete a graphics operation. |
| `DeviceUnavailableError` → `GraphicsError` | The device or its configuration cannot perform the requested operation. |
| `SurfaceError` → `GraphicsError` | The native surface or required presentation support is unavailable. |
| `UploadError` → `GraphicsError` | The shared upload context could not continue after a failure. |
| `GraphicsMemoryError` → `GraphicsError` | Compatible graphics memory could not be allocated. |
| `VulkanError` → `GraphicsError` | A Vulkan operation failed with a raw result code. |
| `DeviceLostError` → `VulkanError` | Vulkan reported device loss. Destroy affected windows, create a window with an empty device option, then recreate textures and prepare glyphs on the new canvases. |
| `FontError` → `Error` | The system font engine or glyph atlas could not complete the requested work. |
| `FontLoadError` → `FontError` | The font or a font instance could not be loaded. |
| `FontLayoutError` → `FontError` | Text shaping failed. |
| `FontRasterizationError` → `FontError` | Glyph bitmap creation failed. |
| `FontCapacityError` → `FontError` | A glyph bitmap exceeds the atlas page size or the font source cannot register another face. |
| `ImageError` → `Error` | An image could not be read or decoded. |
| `ImageOpenError` → `ImageError` | The image source could not be opened. |
| `ImageDecodeError` → `ImageError` | Image decoding or conversion failed. |
| `ImageFormatError` → `ImageError` | The image dimensions cannot be represented within the supported range. |

| Function | Description |
| --- | --- |
| `Error::what() → const char*` | Returns the diagnostic message. It includes cleanup context when available. |
| `WindowError(message, code = 0)` | Constructs an error with an optional raw GLFW code stored as `int`. |
| `WindowError::GetCode() → int` | Returns the stored GLFW code. Zero means no GLFW result was supplied. |
| `VulkanError(message, result)` | Constructs an error with a raw `VkResult` stored as `std::int32_t`. |
| `VulkanError::GetResult() → std::int32_t` | Returns the stored Vulkan result. `DeviceLostError` exposes the same accessor through inheritance. |
| `DeviceLostError(message, result)` | Constructs a device-loss error with the supplied message and Vulkan result. |

### Palette and version

[color_palette.hpp](../include/vk_window_lib/color_palette.hpp) · [version.hpp](../include/vk_window_lib/version.hpp)

| Symbol | Description |
| --- | --- |
| `color_black`, `color_white`, `color_transparent` | Black, white and transparent black as compile-time `Color` values. |
| `color_red`, `color_green`, `color_blue`, `color_yellow`, `color_cyan`, `color_magenta` | Basic opaque sRGB colors. |
| `color_<family>_<step>` | Opaque palette shades. Families are `blue`, `sky`, `green`, `amber`, `orange`, `red`, `pink`, `purple`, `brown` and `gray`. Each family offers `50`, `100`, `200`, `300`, `400`, `500`, `600`, `700`, `800`, `900`, from lightest to darkest. |
| `color_primary`, `color_success`, `color_warning`, `color_danger`, `color_info` | Semantic constants equal to `color_blue_500`, `color_green_500`, `color_amber_500`, `color_red_500` and `color_sky_500`, respectively. |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | Compile-time integer version components for preprocessor checks. |
| `kVersion` | Compile-time `std::uint32_t` encoded as `major * 10000 + minor * 100 + patch`. |
| `kVersionString` | Compile-time `std::string_view` in `major.minor.patch` form. |

## 中文

[English](#vk_window_lib-api) · 中文

[依赖与生命周期](#依赖与生命周期) · [坐标与值类型](#坐标与值类型) · [应用](#应用) · [窗口](#窗口) · [画布](#画布) · [输入](#输入) · [图形设备与纹理](#图形设备与纹理) · [异常](#异常) · [调色板与版本](#调色板与版本)

### 依赖与生命周期

公开名称都位于 `vk_window_lib` 命名空间。构建和链接使用 CMake 目标 `vk_window_lib::vk_window_lib`。参见[构建命令](../README.md#运行计算器)与[安装和链接](../README.md#安装与链接)。

| 依赖 | 说明 |
| --- | --- |
| C++20, Xcode command-line tools, CMake 3.25+, Vulkan headers, `glslc` | 从源码构建所需。`glslc` 把 GLSL 编译为嵌入库中的 SPIR-V。 |
| GLFW, Cocoa (AppKit), QuartzCore, IOKit, Threads | 内置 GLFW 提供原生窗口与事件，并链接 IOKit 和 CMake 线程目标。Cocoa 桥接层控制原生窗口，并附加用于呈现的 QuartzCore Metal 图层。 |
| Vulkan, MoltenVK | Vulkan 负责渲染、GPU 资源和呈现。macOS 默认构建直接链接 MoltenVK。`VK_WINDOW_LIB_USE_VULKAN_LOADER=ON` 改为链接 Vulkan loader，运行时使用已安装的 MoltenVK ICD。 |
| CoreText, CoreGraphics, CoreFoundation, ImageIO | CoreText 负责文字排版与字体回退。CoreGraphics 栅格化字形并转换图像像素。CoreFoundation 提供这些 API 使用的系统对象。ImageIO 解码图像文件。 |

| 对象关系 | 说明 |
| --- | --- |
| `Application` / `Window` | 两者都持有共享原生运行环境。`Window` 可以独立取得该环境。`Application::PollEvents()` 处理所有已注册窗口的事件并发布输入快照。最后一个持有者释放后，运行环境关闭。 |
| `Window` → `Canvas`, `Input` | 窗口拥有这两个对象，`GetCanvas()` 和 `GetInput()` 返回的引用随窗口销毁而失效。每个窗口分别持有事件队列、绘制目标和字形缓存。 |
| `Window` → `GraphicsDevice` → `Texture` | 窗口公开共享设备句柄。将该句柄传入另一个窗口的选项，即可在这两个窗口间共用纹理。纹理持有创建它的设备，只能由同设备上的画布绘制。 |
| `Texture::LoadTask` → `GraphicsDevice` | 后台解码只需要文件路径。取出结果时，需在可用设备的所属线程上完成像素上传。 |

原生窗口的创建、使用和销毁均在主线程执行。处理或等待事件应安排在绘制帧之间。纹理上传也在设备所属线程执行。

### 坐标与值类型

[types.hpp](../include/vk_window_lib/types.hpp)

画布坐标原点位于内容区左上角，X 向右、Y 向下。窗口位置使用屏幕逻辑坐标，可以为负。画布几何和文字使用逻辑点，帧缓冲尺寸、纹理区域和读回使用物理像素。画布负责应用显示缩放。

| 类型或函数 | 说明 |
| --- | --- |
| `Color` | `r`、`g`、`b` 为非预乘 sRGB 分量，`a` 为线性不透明度。归一化取值范围为 [0, 1]。`Color{}` 是透明黑。 |
| `MakeColor(r, g, b, a)` | 用传入的四个分量构造 `Color`。字节颜色需先归一化。 |
| `Size` | 以逻辑点计的 `float width` 和 `height`，均默认为零。 |
| `PixelSize` | 以物理像素计的 `int width` 和 `height`，均默认为零。 |
| `PixelRegion` | 整数像素矩形，`x`、`y`、`width`、`height` 均默认为零。左、上边界包含在内，右、下边界排除在外。 |
| `Point` | `float x` 和 `y`，单位由接收它的接口决定。 |
| `Point()` | 构造原点 `(0, 0)`。 |
| `Point(x, y)` | 使用给定值设置两个坐标。 |
| `Point::operator+(other)` | 返回逐分量相加的结果。 |
| `Rect` | 浮点矩形，`x`、`y` 表示左上角，`w`、`h` 表示宽和高。 |
| `Rect()` | 构造位于原点且尺寸为零的矩形。 |
| `Rect(x, y, w, h)` | 原样保存参数，包括负宽高。接受哪些宽高由各接口决定。 |
| `Rect::Contains(px, py)` | 判断点是否位于 `[x, x + w) × [y, y + h)` 内。 |
| `Rect::GetRight()` | 返回 `x + w`。 |
| `Rect::GetBottom()` | 返回 `y + h`。 |
| `Rect::GetCenterX()` | 返回 `x + w / 2`。 |
| `Rect::GetCenterY()` | 返回 `y + h / 2`。 |
| `Rect::GetTopLeft()` | 返回 `Point{x, y}`。 |
| `Rect::FromSize(w, h)` | 返回 `Rect{0, 0, w, h}`。 |
| `Transform2D` | 仿射变换，默认是单位变换。`m00`、`m01`、`m10`、`m11` 构成线性矩阵，`tx`、`ty` 为平移。对列向量的作用为 `(m00*x + m01*y + tx, m10*x + m11*y + ty)`。 |
| `Transform2D::IsIdentity()` | 对六个分量逐一做精确比较。 |
| `Transform2D::TryInvert(inverse)` | 逆矩阵可表示为有限浮点数时，写入 `inverse` 并返回 true。失败时返回 false，保留原输出值。 |
| `Transform2D::ToTransformed(point)` | 对点应用变换。结果无法用有限浮点数表示时抛出 `UsageError`。 |
| `Transform2D::Translation(x, y)` | 构造分别沿 X、Y 轴平移的矩阵。 |
| `Transform2D::Rotation(degrees)` | 围绕原点旋转，单位为度。Y 向下时，正角度为顺时针。 |
| `Transform2D::Scale(x, y)` | 分别缩放两个轴。零值使矩阵不可逆，负值使对应轴翻转。 |
| `Transform2D::operator*(other)` | 组合变换，先对点应用右操作数。乘积无法用有限浮点数表示时抛出 `UsageError`。 |

### 应用

[application.hpp](../include/vk_window_lib/application.hpp)

`Application` 持有共享窗口运行环境，提供事件处理、应用退出状态和屏幕查询。对象不可复制或移动。

| 函数 | 说明 |
| --- | --- |
| `Application()` | 在主线程取得运行环境，必要时初始化。 |
| `~Application()` | 释放运行环境引用。在其他线程或原生事件分发期间销毁会终止进程。 |
| `PollEvents() → bool` | 处理原生事件，发布所有窗口的输入快照并同步绘制尺寸。应用收到退出请求时返回 false。回调异常在快照发布后重新抛出。递归分发会抛出 `UsageError`。 |
| `WaitEvents()` | 阻塞等待原生事件。在事件分发之外调用，之后由 `PollEvents()` 发布快照。 |
| `WaitEvents(seconds)` | 带超时的等待，快照发布时机相同。超时以秒计，须为有限正数。 |
| `Wake()` | 静态方法，向仍在运行的事件循环发送唤醒事件，可从工作线程调用且不抛异常。 |
| `IsQuitRequested() → bool` | 读取应用级退出标记。单个窗口的关闭请求通过该窗口的 `CloseRequested` 事件读取。 |
| `Now() → double` | 静态查询已初始化运行环境的时钟，单位为秒，适合测量时间间隔。 |
| `GetPrimaryWorkArea() → Rect` | 静态查询主屏幕可用区域，以屏幕逻辑点计。无法取得有效区域时抛出 `WindowError`。 |
| `GetPrimaryRefreshRate() → std::optional<int>` | 静态查询主屏幕当前模式的刷新率，单位为赫兹。没有主屏幕或显示模式时返回空值。 |

### 窗口

[window.hpp](../include/vk_window_lib/window.hpp)

`Window` 拥有 macOS 原生窗口、`Input` 和 `Canvas`。对象不可复制或移动。选项决定初始状态，下面的方法操作已创建的窗口。

#### Window::Options

| 字段与默认值 | 说明 |
| --- | --- |
| `width = 800`, `height = 450` | 初始内容区尺寸，以逻辑点计。两者都须为正数且满足 `size_limits`。 |
| `title = "VK Window Lib"` | 初始系统标题，不得包含 NUL。 |
| `position = std::nullopt` | 可选的内容区左上角屏幕逻辑坐标。设置时分量须有限且可用整数表示，并向零截断。空值由系统决定位置。 |
| `size_limits{}` | 交互式和程序化调整尺寸时的限制。 |
| `resizable = true` | 允许从窗口边缘拖动调整尺寸。 |
| `allow_fullscreen = true` | 允许通过系统窗口按钮进入全屏。 |
| `mouse_passthrough = false` | 启用后，指针输入传给下方窗口。 |
| `visible = true` | 资源和样式就绪后显示窗口。 |
| `focus_on_show = true` | 初次显示时激活窗口。 |
| `floating = false` | 启用后，窗口位于普通窗口上方。 |
| `maximized = false` | 启用后以最大化状态启动，要求 `resizable` 为 true。 |
| `decorated = true` | 启用系统标题栏与边框。 |
| `title_visible = true` | 在标题栏支持显示时展示标题文字。透明帧缓冲会隐藏标题文字。 |
| `window_controls_visible = true` | 在有系统装饰的窗口中显示 macOS 窗口按钮。 |
| `full_size_content = false` | 将内容延伸到标题栏。显式启用时要求 `decorated` 为 true。透明且有装饰的窗口会自动启用延伸。 |
| `titlebar_region{}` | 自定义标题栏的初始命中区域，使用内容区坐标。各分量须有限，宽或高非正时禁用。 |
| `shadow = true` | 启用系统窗口外阴影。 |
| `transparent = false` | 启用透明帧缓冲合成，隐藏系统标题栏背景和标题文字。选用背景材质也会启用此模式。 |
| `backdrop{}` | 初始原生背景配置，默认材质为 `None`。 |
| `vsync = true` | 使用 FIFO 呈现。设为 false 时优先使用即时呈现，必要时回退到 FIFO。 |
| `font{}` | 初始 `Canvas::Font` 配置。 |
| `device{}` | 显式指定的共享设备。空句柄由运行环境复用可用设备或创建新设备。 |
| `event_queue_capacity = 4096` | 每窗口事件队列的正数容量。溢出行为见[输入](#输入)。 |

#### Window::SizeLimits

| 字段 | 说明 |
| --- | --- |
| `min_width` | 可选的正数最小宽度，以逻辑点计。 |
| `min_height` | 可选的正数最小高度，以逻辑点计。 |
| `max_width` | 可选的最大宽度，以逻辑点计。设置时须为正数，且大于或等于相应最小值。留空表示无上限。 |
| `max_height` | 可选的最大高度，以逻辑点计，规则与 `max_width` 相同。 |

四个字段均为 `std::optional<int>`，默认值为空。窗口尺寸须为正数。无效边界会抛出 `ArgumentError`。

#### Window::Backdrop

| 字段与默认值 | 说明 |
| --- | --- |
| `material = Material::None` | 选择原生效果。 |
| `within_window = false` | 对 AppKit 视觉效果材质，true 在窗口内合成，false 在窗口背后合成。 |
| `state = State::FollowsWindowActiveState` | 选择 AppKit 视觉效果材质的激活外观。 |
| `emphasized = false` | 为 AppKit 视觉效果材质启用强调外观。 |
| `corner_radius = 0` | 以逻辑点计的有限非负遮罩半径。零表示保持矩形边界，不加圆角遮罩。 |
| `clear_glass = false` | 在支持 Liquid Glass 时使用更清透的样式。 |
| `tint = std::nullopt` | 可选的 Liquid Glass 着色，使用分量有限的 `Color`。 |
| `interactive = false` | 用支持该接口的 SDK 构建后，在 macOS 27 及更新版本上启用 Liquid Glass 交互反馈。 |

| 材质 | 说明 |
| --- | --- |
| `None` | 关闭背景效果。 |
| `Titlebar`, `Selection`, `Menu`, `Popover`, `Sidebar` | 分别使用系统标题栏、选区、菜单、弹出框和侧栏材质。 |
| `HeaderView`, `Sheet`, `WindowBackground`, `HudWindow` | 分别使用系统页眉或页脚、附属面板、窗口背景和 HUD 材质。 |
| `FullScreenUI`, `ToolTip`, `ContentBackground` | 分别使用系统全屏界面、工具提示和内容区材质。 |
| `UnderWindowBackground`, `UnderPageBackground` | 分别使用系统窗口背景下方和文档页面下方的材质。 |
| `Glass` | 用支持该接口的 SDK 构建后，在 macOS 26 及更新版本上使用 `NSGlassEffectView`。其他情况使用 `UnderWindowBackground`。 |
| `Count` | 枚举范围标记，传入时抛出 `ArgumentError`。 |

| 状态 | 说明 |
| --- | --- |
| `FollowsWindowActiveState` | 跟随窗口激活状态。 |
| `Active` | 强制使用激活外观。 |
| `Inactive` | 强制使用未激活外观。 |
| `Count` | 枚举范围标记，传入时抛出 `ArgumentError`。 |

#### 窗口函数

| 函数 | 说明 |
| --- | --- |
| `Window()` | 使用默认 `Options` 创建窗口。 |
| `Window(const Options& options)` | 验证选项并创建原生窗口和绘制资源。无效选项抛出 `UsageError` 的派生异常。 |
| `~Window()` | 先释放绘制资源，再销毁原生窗口。在原生分发期间或其他线程销毁会终止进程。 |
| `GetCanvas() → Canvas&` | 借用窗口的绘制接口。const 重载返回 `const Canvas&`。 |
| `GetInput() → Input&` | 借用窗口的输入接口。const 重载返回 `const Input&`。 |
| `GetGraphicsDevice() → GraphicsDevice` | 返回该窗口使用的共享设备句柄。 |
| `GetNativeHandle() → void*` | 将借用的 `NSWindow*` 作为 `void*` 返回，其有效期受窗口生命周期限制。 |
| `RequestClose()` | 将 `CloseRequested` 加入队列。调用方收到事件后决定隐藏或销毁窗口。 |
| `SetLiveResizeCallback(callback)` | 设置 AppKit 交互式调整尺寸时同步执行的回调。传空函数可清除。回调返回前须提交或取消帧。抛出异常时会取消帧，之后由 `Application::PollEvents()` 重新抛出。替换正在运行的回调会影响后续事件。 |
| `Show(activate = true)` | 在画布空闲时显示窗口。选择激活时会先恢复最小化窗口。传 false 表示显示时不请求焦点。 |
| `Hide()` | 在画布空闲时隐藏窗口。 |
| `Focus()` | 为可见窗口请求焦点。窗口隐藏时抛出 `StateError`。 |
| `RequestAttention()` | 向系统请求一次注意力提示。 |
| `Minimize()` | 在画布空闲时最小化窗口。 |
| `Maximize()` | 在画布空闲时最大化处于窗口模式且可调整尺寸的窗口。 |
| `Restore()` | 在画布空闲时将窗口从最小化或最大化状态恢复。 |
| `SetFloating(enabled)` | 在普通和浮动窗口层级间切换。 |
| `SetResizable(enabled)` | 在画布空闲且处于窗口模式时，设置能否拖动边缘调整尺寸。禁用时先还原已最大化的窗口。 |
| `SetMousePassthrough(enabled)` | 设置指针输入是否传给下方窗口。 |
| `Move(x, y)` | 在窗口模式下将内容区左上角移动到指定的整数屏幕逻辑坐标。 |
| `Resize(width, height)` | 在画布空闲且处于窗口模式时设置内容区逻辑尺寸。两个参数都须为正并满足当前限制。 |
| `SetSizeLimits(limits)` | 在画布空闲时验证并应用 `SizeLimits`。窗口模式下同时将当前尺寸约束到新范围内。 |
| `SetTitle(title)` | 复制并设置系统标题。包含 NUL 时抛出 `ArgumentError`。 |
| `SetTitlebarRegion(region)` | 设置自定义标题栏命中区，使用内容区逻辑坐标，用于原生拖动与标题栏双击操作。任一尺寸非正时禁用。各分量须有限。 |
| `SetBackdrop(options)` | 在画布空闲时更换原生背景效果。非 `None` 材质要求窗口创建时已启用透明帧缓冲。原生效果创建失败时保留原效果。 |
| `IsVisible() → bool` | 返回窗口是否已显示。 |
| `IsPresentable() → bool` | 返回窗口是否可见且未最小化。能否取得绘制目标由 `Canvas::Redraw()` 判定。 |
| `IsMinimized() → bool` | 返回窗口是否最小化。 |
| `IsMaximized() → bool` | 返回窗口是否最大化。 |
| `IsFullscreen() → bool` | 返回窗口是否处于系统全屏模式。 |
| `IsFloating() → bool` | 返回窗口是否位于浮动层级。 |
| `IsResizable() → bool` | 返回是否可以拖动边缘调整窗口尺寸。 |
| `IsMousePassthrough() → bool` | 返回指针输入是否穿透窗口。 |
| `IsFocused() → bool` | 返回窗口是否具有键盘焦点。 |
| `GetDisplayScale() → float` | 返回当前将逻辑点转换成物理像素的原生缩放比。 |
| `GetTitlebarRegion() → Rect` | 返回当前自定义标题栏命中区域。 |
| `GetBackdrop() → Backdrop` | 返回当前请求的背景配置。 |
| `GetPixelSize() → PixelSize` | 查询原生帧缓冲的像素尺寸。画布读回范围以 `Canvas::GetPixelSize()` 为准。 |
| `GetPosition() → Point` | 返回内容区左上角的屏幕逻辑坐标。 |
| `GetSize() → Size` | 返回当前内容区逻辑尺寸。 |
| `GetSizeLimits() → SizeLimits` | 返回当前配置的逻辑尺寸限制。 |

### 画布

[drawing.hpp](../include/vk_window_lib/drawing.hpp)

`Canvas` 向所属窗口的绘制目标录制命令，由 `Window::GetCanvas()` 借用。对象不可复制或移动。图形和文字按调用顺序绘制，混合使用线性预乘颜色。

#### 帧与读回

空闲画布没有活动帧。`Redraw` 或 `RedrawRegion` 成功后须调用 `Present` 或 `CancelDrawing`。下述几何、绘制、变换和裁剪命令要求活动帧。绘制参数错误会回滚该次调用，其他录制失败可能取消帧。

| 函数 | 说明 |
| --- | --- |
| `Redraw(background = {}) → bool` | 开始全量帧，重置变换和裁剪，并填充给定背景。默认透明黑。暂时无法绘制时返回 false。 |
| `RedrawRegion(region, background = {}) → bool` | 在逻辑矩形内开始局部帧，保留区域外先前已呈现的像素。裁剪后为空、没有有效全量帧或暂时无法绘制时返回 false。尺寸或缩放变化以及取消帧可能要求全量重绘。 |
| `Present()` | 提交活动帧以呈现。提交抛出异常时也会结束该帧。 |
| `CancelDrawing()` | 放弃未提交的绘制。可在空闲时调用，也可重复调用。下次局部重绘前可能需要先完成一帧全量绘制。 |
| `NeedsPresentationRetry() → bool` | 表示调用方应安排下一次绘制尝试。 |
| `IsDrawingUsable() → bool` | 查询绘制后端是否可用，不抛异常。 |
| `GetPixelSize() → PixelSize` | 返回用于绘制和读回的画布物理像素尺寸。 |
| `ReadPixels(region) → std::vector<std::uint8_t>` | 呈现后在画布空闲时，读取完全位于画布内的非空 `PixelRegion`。返回从左上角开始、紧密排列的非预乘 sRGB RGBA8。状态或区域无效时抛出 `UsageError`。 |
| `GetStats() → Stats` | 返回累计计数。用两次读数的差值计算区间统计。 |

#### Canvas::Stats

所有字段初始为零。绘制与呈现统计属于窗口，上传统计属于共享设备。

| 字段 | 说明 |
| --- | --- |
| `recorded_draws` | 批处理后实际录制的绘制命令数。 |
| `texture_upload_bytes` | 写入上传暂存区的字节数，含对齐填充。 |
| `upload_submissions` | 已提交的上传批次数。 |
| `upload_wait_ms` | 等待上传栅栏的时间，单位为毫秒。 |
| `presentation_copy_pixels` | 已录制的画布到交换链转换所覆盖的像素数。 |

#### 图形、变换与裁剪

`Canvas::CornerRadii` 顺时针保存 `top_left`、`top_right`、`bottom_right` 和 `bottom_left`，均以逻辑点计，默认均为零。几何参数和变换后的坐标须有限且可表示。

| 函数 | 说明 |
| --- | --- |
| `DrawRect(rect, fill, border = {}, thickness = 0)` | 填充矩形。正数 `thickness` 表示向内绘制指定逻辑宽度的边框。 |
| `DrawRoundedRect(rect, radius, fill, border = {}, thickness = 0)` | 填充四角使用同一半径的圆角矩形，可选向内边框。 |
| `DrawRoundedRect(rect, radii, fill, border = {}, thickness = 0)` | 接受 `CornerRadii`，四角可分别指定半径。 |
| `DrawRoundedOutline(rect, radius, color, thickness = 1)` | 只绘制统一圆角半径的内侧轮廓，宽度默认一个逻辑点。 |
| `DrawRoundedOutline(rect, radii, color, thickness = 1)` | 绘制内侧轮廓，四角半径可分别指定。 |
| `DrawCircle(center, radius, color)` | 绘制实心圆，圆心和半径保留逻辑亚像素精度。 |
| `DrawCircleOutline(center, radius, color, thickness = 1)` | 向内绘制圆形描边。零宽度跳过绘制，宽度达到半径时填满圆。 |
| `DrawTriangle(a, b, c, color)` | 绘制抗锯齿实心三角形。顶点共线时无覆盖。 |
| `DrawLine(from, to, color, thickness = 1)` | 绘制圆端线段。`thickness` 是线条总宽度。两端重合时绘制圆点。 |
| `DrawShadow(rect, radius, color, spread)` | 在统一圆角半径的矩形外绘制逐渐淡出的阴影。`spread` 是外扩距离，单位为逻辑点。 |
| `DrawShadow(rect, radii, color, spread)` | 绘制同样的外扩阴影，四角半径可分别指定。 |
| `PushTransform(transform)` | 保存当前变换，再将传入变换右乘到当前矩阵上。平移量使用逻辑点。 |
| `GetTransform() → Transform2D` | 返回当前变换，每帧初始为单位变换。 |
| `PopTransform()` | 恢复最近保存的变换，空栈抛出 `StateError`。 |
| `ResetTransform()` | 清空变换栈并恢复单位变换。 |
| `SetScissor(rect)` | 在本帧重绘区内替换当前裁剪。矩形使用目标逻辑坐标，不受当前变换影响。空裁剪区排除所有绘制。 |
| `PushScissor(rect)` | 保存当前裁剪区，并与传入的目标坐标矩形取交集。 |
| `PopScissor()` | 恢复最近保存的裁剪区，空栈抛出 `StateError`。 |
| `ClearScissor()` | 将当前裁剪区恢复成本帧重绘区，裁剪栈中保存的区域仍可恢复。 |
| `ClearRect(rect)` | 将给定矩形与重绘区的交集清为透明黑。矩形使用目标坐标，不受变换和用户裁剪影响。 |

#### 文字

字形须按窗口显式准备。绘制前缓存完整 UTF-8 文本，包括其中的换行。排版可能使用连字和回退字体。空文本也检查字号。缓存使用 `floor(font_size × display_scale + 0.5)`，范围为 1–16384 像素。缩放变化后，若映射到不同像素字号，重新查询或准备该段文字。

| Canvas::Font 字段与默认值 | 说明 |
| --- | --- |
| `path{}` | 可选字体文件路径。空路径使用系统回退字体。路径中不得包含 NUL。 |
| `atlas_size = 1024` | 单通道正方形图集页的边长，单位为像素，最小 16。 |
| `eager = false` | 设为 true 时在创建窗口时加载字体，否则首次需要时加载。 |

图集页按需分配。缓存其他文本或像素字号时，已有字形都会保留。每个字号的图集会保留到该字号的缓存键全部被显式移除，或窗口销毁。

| Canvas::TextMetrics 字段 | 说明 |
| --- | --- |
| `width` | 一行文字的排版前进宽度，以逻辑点计。 |
| `ascent` | 基线上方的上升量。 |
| `descent` | 基线下方的下降量。 |
| `line_gap` | 行与行之间附加的间隙。 |
| `ink_top` | 可见字形墨迹上边界相对基线的偏移，向下为正。 |
| `ink_bottom` | 同一坐标系下的墨迹下边界。不请求墨迹范围或该行无墨迹时，两项均为零。 |

`Canvas::Align` 分别决定每一行的水平位置。`Left` 左对齐，`Center` 居中，`Right` 右对齐。

| 函数 | 说明 |
| --- | --- |
| `CacheText(text, font_size)` | 在画布空闲时准备整个 UTF-8 文本所需的码点字形、排版字形和亚像素相位。单页放不下一个字形位图或达到字体注册数量上限时抛出 `FontCapacityError`。准备失败时保留先前已发布的缓存。 |
| `RemoveTextCache(text, font_size)` | 在画布空闲时移除该像素字号对应的文本字形键。共享这些键的其他文本也会受影响。移除该字号的所有缓存键后释放其图集页。部分移除保留图集页原有的排布。 |
| `IsFontCached(text, font_size) → bool` | 在画布空闲时检查整个文本所需的字形是否都已准备。字号有效时，空文本返回 true。 |
| `MeasureText(text, font_size, include_ink = false) → TextMetrics` | 在画布空闲时测量单行文字，以逻辑点返回。需要墨迹范围时，先缓存字形再将 `include_ink` 设为 true。 |
| `DrawText(rect, text, color, font_size, align = Align::Left, line_spacing = 1)` | 在活动帧内绘制已准备的 UTF-8 文本。录制前检查所有行，只要缺字就抛出 `FontUsageError`，透明或被裁掉的文本也一样。绘制时不会栅格化或自动缓存缺失字形。`rect.x` 和 `rect.w` 决定对齐范围，`rect.y` 决定首行顶部。高度不触发裁剪或折行。换行步长为 `(ascent + descent + line_gap) × line_spacing`。行距倍数须为有限正数。 |

#### 纹理绘制

两个重载都绘制到逻辑目标矩形。`rotation` 以度计，绕中心顺时针旋转。默认线性采样，将 `nearest` 设为 true 可使用最近邻采样。非预乘 sRGB `tint` 乘到颜色和不透明度上，默认为不透明白色。纹理须属于窗口的设备。

| 函数 | 说明 |
| --- | --- |
| `DrawTexture(destination, texture, rotation = 0, nearest = false, tint = {1, 1, 1, 1})` | 绘制整张纹理。 |
| `DrawTexture(destination, texture, source, rotation = 0, nearest = false, tint = {1, 1, 1, 1})` | 绘制纹理中指定的源矩形。源矩形使用纹理像素坐标。宽高均为正时须完全位于纹理内，任一尺寸非正时跳过绘制。 |

### 输入

[input.hpp](../include/vk_window_lib/input.hpp)

`Input` 从 `Window::GetInput()` 借用，不可复制或移动。原生回调会在 `Application::PollEvents()`、`WaitEvents()` 或窗口操作期间将通知加入队列。每次全局轮询另行发布键盘、鼠标键、文字和滚动快照。读取队列不消耗快照。

| 函数 | 说明 |
| --- | --- |
| `PollEvent(event) → bool` | 取出下一条事件并写入输出参数。队列为空时返回 false，输出保持原值。 |
| `PollEvent() → std::optional<Event>` | 取出并返回下一条事件，队列为空时返回空值。 |
| `IsHovered() → bool` | 查询指针当前是否悬停在窗口内容区。 |
| `GetTextInput() → std::u32string_view` | 借用最近发布的快照中已提交的 Unicode 码点，包含重复输入。如需跨下一次全局轮询或窗口销毁保留，先复制文字。 |
| `GetMousePosition() → Point` | 查询当前指针相对内容区左上角的位置，单位为逻辑点，允许超出内容区。 |
| `GetMousePixelPosition() → Point` | 将当前显示缩放应用于逻辑指针位置，返回值可以是带小数的像素坐标。 |
| `GetScrollDelta() → Point` | 返回最近一次发布快照中的累计滚动量。需区分精度和单位时读取各条 `Scroll` 事件。 |
| `GetDroppedEventCount() → std::size_t` | 返回累计溢出丢弃数。队列已满时通常淘汰最旧事件。若队首是 `CloseRequested`，则丢弃新事件。相邻的移动和尺寸更新可能合并，不增加此计数。 |
| `GetState(Key key) → State` | 返回最近快照中指定按键的按住状态和变化标记。 |
| `GetState(MouseButton button) → State` | 返回指定鼠标键的对应状态。 |

#### 输入标识与状态

| 类型 | 说明 |
| --- | --- |
| `Input::Key` | 逻辑键标识涵盖 A–Z、`Zero` 至 `Nine`、F1–F12、导航、编辑、标点及区分左右的修饰键。用于快捷键和状态查询。字符输入用已提交文本。`Count` 是范围标记。 |
| `Input::MouseButton` | `Left`、`Right` 和 `Middle` 标识鼠标键。`Count` 是范围标记。 |
| `Input::State` | `down` 表示发布快照时是否按住。`pressed` 和 `released` 表示从上次发布后发生过按下或释放，两者可以在同一个快照中同时为真。三项默认均为 false。 |

| 按键分组 | 标识符 |
| --- | --- |
| 控制与导航 | `Escape`, `Space`, `Enter`, `Left`, `Right`, `Up`, `Down`, `Tab`, `Backspace`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| 修饰键 | `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `LeftSuper`, `RightSuper` |
| 标点 | `Apostrophe`, `Comma`, `Minus`, `Period`, `Slash`, `Semicolon`, `Equal`, `LeftBracket`, `Backslash`, `RightBracket`, `Grave` |

#### Input::Event

`Input::Event` 是队列中的通知。`type` 的类型为 `Input::Event::Type`，默认为 `Refresh`。按收到的事件类型读取下列字段。

| 类型 | 说明 |
| --- | --- |
| `PointerMove` | `position` 是事件发生时的内容区逻辑坐标。 |
| `MousePress`, `MouseRelease` | `button` 标识鼠标键，`position` 给出事件发生时的位置。 |
| `Scroll` | `position` 给出事件位置。`scroll` 为原生方向增量。`precise` 为 true 时以逻辑点计，为 false 时以滚轮步数计。 |
| `KeyPress`, `KeyRelease` | `key` 是逻辑键，`position` 是事件发生时的指针位置，`shift`、`control`、`alt`、`super` 是修饰键标记。`repeat` 标识系统自动重复按键。 |
| `TextInput` | `codepoint` 保存一个已提交的 Unicode 码点。输入法预编辑文本不触发该事件。 |
| `FocusGained`, `FocusLost` | 窗口获得或失去键盘焦点。失焦会清除待发布的输入状态。 |
| `PointerEnter`, `PointerLeave` | 指针进入或离开内容区。需要当前位置时调用 `GetMousePosition()`。 |
| `Refresh` | 收到重绘请求。 |
| `Minimized`, `Restored` | 窗口最小化或退出最小化状态。 |
| `Maximized`, `Unmaximized` | 窗口进入或退出最大化状态。 |
| `CloseRequested` | 系统或 `Window::RequestClose()` 请求关闭窗口。是否销毁由调用方决定。 |
| `Moved` | `window_position` 保存内容区左上角的屏幕逻辑坐标。 |
| `Resized` | `size` 保存内容区逻辑尺寸。 |
| `FramebufferResized` | `pixel_size` 保存物理帧缓冲尺寸。 |
| `ContentScaleChanged` | `content_scale` 保存逻辑点到物理像素的横向和纵向缩放比。 |

### 图形设备与纹理

[graphics_device.hpp](../include/vk_window_lib/graphics_device.hpp) · [texture.hpp](../include/vk_window_lib/texture.hpp)

#### GraphicsDevice

`GraphicsDevice` 是可复制、可移动的共享设备句柄。通过 `Window::GetGraphicsDevice()` 取得可用句柄。使用设备方法返回的 `Texture` 值时，包含 `texture.hpp`。

| 函数 | 说明 |
| --- | --- |
| `GraphicsDevice()` | 构造空句柄。 |
| `IsValid() → bool` | 检查句柄是否引用设备资源。设备丢失后，句柄仍可能有效。 |
| `IsUsable() → bool` | `GetStatus()` 为 `Ready` 时返回 true。 |
| `GetStatus() → Status` | 返回底层设备的当前状态。 |
| `GetGeneration() → std::uint64_t` | 返回设备代次标识，空句柄返回零。 |
| `IsSameDevice(other) → bool` | 检查两个句柄是否引用同一个设备。两个空句柄也返回 false。 |
| `CanUse(texture) → bool` | 同时检查设备是否可用、纹理是否有效，以及纹理是否属于该设备。 |
| `CreateTexture(size, rgba8, generate_mipmaps = false) → Texture` | 创建 sRGB 纹理并上传从左上角开始、紧密排列的非预乘 RGBA8。尺寸须为正，字节数须等于 `width × height × 4`。末尾参数设为 true 时生成 mipmap。须在可用设备的所属线程调用。 |
| `LoadTexture(path, generate_mipmaps = false) → Texture` | 同步解码图像文件并上传。解码器读取第一张图像，应用方向元数据，并转为非预乘 sRGB RGBA8。须在可用设备的所属线程调用。 |

| GraphicsDevice::Status | 说明 |
| --- | --- |
| `Unavailable` | 句柄为空，或设备资源当前无法提交工作。 |
| `Ready` | 设备、共享管线及上传上下文可用。 |
| `Lost` | Vulkan 报告设备丢失。须在新设备上重建受影响的窗口和 GPU 资源。 |

#### Texture

`Texture` 是 GPU 像素及其创建设备的共享句柄。复制后共享像素和之后的更新。移动会转移句柄。`Reset()` 或析构会释放该句柄持有的引用，尚未完成的绘制可继续持有资源。

| 函数 | 说明 |
| --- | --- |
| `Texture()` | 构造空句柄。 |
| `IsValid() → bool` | 检查句柄是否持有纹理资源。若还需检查设备，使用 `GraphicsDevice::CanUse()`。 |
| `explicit operator bool()` | 等同于 `IsValid()`。 |
| `GetSize() → PixelSize` | 返回纹理像素尺寸。空句柄返回零尺寸。 |
| `GetDevice() → const GraphicsDevice&` | 借用此句柄内的设备成员。空纹理返回空设备。如需在纹理销毁后继续使用，复制返回的设备。 |
| `Update(region, rgba8)` | 用从区域左上角起、紧密排列的 `region.width × region.height × 4` 字节 RGBA8 替换纹理内的非空 `PixelRegion`，已有 mipmap 时会重新生成。须在所属线程调用，上传前会等待设备空闲。无效句柄、区域或字节数会抛出 `UsageError`。 |
| `Reset()` | 释放当前句柄对纹理和设备的引用，使其变为空句柄。 |

#### Texture::LoadTask

这个只能移动的任务在后台进行 CPU 图像解码。GPU 上传在调用方取出结果时发生。

| 函数 | 说明 |
| --- | --- |
| `LoadTask()` | 构造空任务。 |
| `~LoadTask()` | 释放任务。销毁未完成后台解码的最后一个持有者时，可能阻塞至解码结束。 |
| `LoadTask(LoadTask&& other)` | 转移 `other` 的任务所有权，使其变为空任务。 |
| `operator=(LoadTask&& other)` | 转移 `other` 的任务所有权并替换当前任务。释放未完成的当前任务时可能阻塞。 |
| `Start(path, generate_mipmaps = false) → LoadTask` | 静态工厂函数，启动后台解码，并为后续上传保存 mipmap 选项。 |
| `IsValid() → bool` | 返回任务是否仍持有可取出的解码结果，尚在解码的任务也返回 true。 |
| `IsReady() → bool` | 解码完成时返回 true，解码失败也在内。调用不等待，也不重新抛出解码异常。 |
| `Wait(device) → Texture` | 验证任务和设备，等待解码并在调用线程上传。无效任务或设备抛出 `StateError`。有效但不可用的设备抛出 `DeviceUnavailableError`。一旦取出解码结果，即使解码或上传抛出异常，任务也已消耗。 |
| `TryTake(device) → std::optional<Texture>` | 任务为空、已消耗或仍在解码时返回空值。就绪时按 `Wait(device)` 的规则取出结果。 |

### 异常

[errors.hpp](../include/vk_window_lib/errors.hpp)

每行给出直接基类和失败类型。内存分配失败等标准异常也可能向外传播。只带消息的异常类均接受 `const std::string&` 或 `const char*` 作为显式构造参数。

| 异常类型与直接基类 | 说明 |
| --- | --- |
| `Error` → `std::runtime_error` | 库异常的共同基类。 |
| `UsageError` → `Error` | API 参数、状态或调用顺序无效。 |
| `ArgumentError` → `UsageError` | 参数无效或超出允许范围。 |
| `StateError` → `UsageError` | 当前对象或帧状态无法执行此操作。 |
| `ThreadError` → `UsageError` | 调用线程不是所要求的所属线程。 |
| `FontUsageError` → `UsageError` | 字体配置无效或字形前置条件未满足。 |
| `FontConfigurationError` → `FontUsageError` | 字号、排版选项、对齐方式或图集配置无效。 |
| `GlyphCacheMissError` → `FontUsageError` | 绘制或测量墨迹前未缓存所需字形。 |
| `GlyphUnavailableError` → `FontUsageError` | 字体来源无法提供所需字形。 |
| `TextureUsageError` → `UsageError` | 纹理句柄、像素区域或像素缓冲区无效。 |
| `DeviceMismatchError` → `TextureUsageError` | 纹理属于另一图形设备。 |
| `WindowError` → `Error` | 原生窗口操作失败。 |
| `GraphicsError` → `Error` | 渲染后端无法完成图形操作。 |
| `DeviceUnavailableError` → `GraphicsError` | 设备或其配置无法执行所请求的操作。 |
| `SurfaceError` → `GraphicsError` | 原生 surface 或所需呈现能力不可用。 |
| `UploadError` → `GraphicsError` | 共享上传上下文在失败后无法继续。 |
| `GraphicsMemoryError` → `GraphicsError` | 无法分配兼容的图形内存。 |
| `VulkanError` → `GraphicsError` | Vulkan 操作失败，保留原始结果码。 |
| `DeviceLostError` → `VulkanError` | Vulkan 报告设备丢失。销毁受影响的窗口，以空设备选项创建窗口，再重建纹理并为新画布准备字形。 |
| `FontError` → `Error` | 系统字体引擎或字形图集无法完成所请求的工作。 |
| `FontLoadError` → `FontError` | 无法加载字体或字体实例。 |
| `FontLayoutError` → `FontError` | 文字排版失败。 |
| `FontRasterizationError` → `FontError` | 字形位图生成失败。 |
| `FontCapacityError` → `FontError` | 字形位图超出单页尺寸，或字体来源无法再注册字体。 |
| `ImageError` → `Error` | 无法读取或解码图像。 |
| `ImageOpenError` → `ImageError` | 无法打开图像来源。 |
| `ImageDecodeError` → `ImageError` | 图像解码或转换失败。 |
| `ImageFormatError` → `ImageError` | 图像尺寸超出可支持的表示范围。 |

| 函数 | 说明 |
| --- | --- |
| `Error::what() → const char*` | 返回诊断消息。有清理过程的补充信息时一并返回。 |
| `WindowError(message, code = 0)` | 构造带可选原始 GLFW 错误码的异常，错误码类型为 `int`。 |
| `WindowError::GetCode() → int` | 返回保存的 GLFW 错误码。零表示未提供 GLFW 结果。 |
| `VulkanError(message, result)` | 构造带原始 `VkResult` 的异常，结果码存为 `std::int32_t`。 |
| `VulkanError::GetResult() → std::int32_t` | 返回保存的 Vulkan 结果。`DeviceLostError` 通过继承提供同一访问函数。 |
| `DeviceLostError(message, result)` | 使用传入的消息和 Vulkan 结果构造设备丢失异常。 |

### 调色板与版本

[color_palette.hpp](../include/vk_window_lib/color_palette.hpp) · [version.hpp](../include/vk_window_lib/version.hpp)

| 符号 | 说明 |
| --- | --- |
| `color_black`, `color_white`, `color_transparent` | 编译期 `Color` 常量，分别为黑、白和透明黑。 |
| `color_red`, `color_green`, `color_blue`, `color_yellow`, `color_cyan`, `color_magenta` | 基础不透明 sRGB 颜色。 |
| `color_<family>_<step>` | 不透明色阶。色系有 `blue`、`sky`、`green`、`amber`、`orange`、`red`、`pink`、`purple`、`brown` 和 `gray`。每个色系从最浅到最深提供 `50`、`100`、`200`、`300`、`400`、`500`、`600`、`700`、`800`、`900`。 |
| `color_primary`, `color_success`, `color_warning`, `color_danger`, `color_info` | 按用途命名的常量，分别等于 `color_blue_500`、`color_green_500`、`color_amber_500`、`color_red_500` 和 `color_sky_500`。 |
| `VK_WINDOW_LIB_VERSION_MAJOR`, `VK_WINDOW_LIB_VERSION_MINOR`, `VK_WINDOW_LIB_VERSION_PATCH` | 编译期整数版本分量，可用于预处理条件。 |
| `kVersion` | 编译期 `std::uint32_t`，编码方式为 `major * 10000 + minor * 100 + patch`。 |
| `kVersionString` | 采用 `major.minor.patch` 格式的编译期 `std::string_view`。 |
