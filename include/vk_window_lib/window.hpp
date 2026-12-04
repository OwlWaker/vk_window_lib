#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/graphics_device.hpp>
#include <vk_window_lib/input.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// Owns the native window, per-window input, and drawing resources.
class Window
{
  public:
    // Width and height constraints expressed in content area logical points.
    struct SizeLimits
    {
        // Minimum content area width, when set.
        std::optional<int> min_width{};
        // Minimum content area height, when set.
        std::optional<int> min_height{};
        // Maximum content area width as a positive value. An empty value means no upper bound.
        std::optional<int> max_width{};
        // Maximum content area height as a positive value. An empty value means no upper bound.
        std::optional<int> max_height{};
    };

    // Window backdrop effect configuration.
    struct Backdrop
    {
        // Semantic type of the window backdrop material. Non-Glass entries map to NSVisualEffectMaterial; Glass uses NSGlassEffectView.
        enum class Material
        {
            // Disables the backdrop effect.
            None,
            // Title bar material.
            Titlebar,
            // Selection area material.
            Selection,
            // Menu material.
            Menu,
            // Popover material.
            Popover,
            // Sidebar material.
            Sidebar,
            // Header or footer material.
            HeaderView,
            // Sheet material.
            Sheet,
            // Opaque window background material.
            WindowBackground,
            // HUD window material.
            HudWindow,
            // Full-screen modal interface material.
            FullScreenUI,
            // Tool tip material.
            ToolTip,
            // Content area background material.
            ContentBackground,
            // Material beneath the window background, a common choice for full-window frosted glass.
            UnderWindowBackground,
            // Material beneath a document page.
            UnderPageBackground,
            // Liquid Glass on macOS 26 and later; older systems fall back to UnderWindowBackground.
            Glass,
            // Number of enumerators, used for range checks.
            Count
        };

        // Activation state of the backdrop material.
        enum class State
        {
            // Follows the window's active state automatically.
            FollowsWindowActiveState,
            // Always uses the active appearance.
            Active,
            // Always uses the inactive appearance.
            Inactive,
            // Number of enumerators, used for range checks.
            Count
        };

        // Backdrop material; None disables the effect.
        Material material = Material::None;
        // Composites with this window's content when true, otherwise behind the window.
        bool within_window = false;
        // Activation state of the material.
        State state = State::FollowsWindowActiveState;
        // Whether to use the emphasized appearance; applies only to non-Glass materials.
        bool emphasized = false;
        // Corner radius; zero means no masking.
        float corner_radius = 0.0f;
        // Uses the clearer Glass style; ignored by other materials.
        bool clear_glass = false;
        // Glass tint; empty means no tint, and other materials ignore it.
        std::optional<Color> tint = std::nullopt;
        // Glass interactive feedback; effective from macOS 27 and ignored by other materials.
        bool interactive = false;
    };

    // Size, native style, and drawing configuration used when the window is first created.
    struct Options
    {
        // Initial content area width; must be a positive number of logical points.
        int width = 800;
        // Initial content area height; must be a positive number of logical points.
        int height = 450;
        // Initial system title; must not contain NUL.
        std::string title = "VK Window Lib";
        // Optional screen logical coordinates for the content area's top-left corner. An empty value lets the system choose the position.
        std::optional<Point> position = std::nullopt;
        // Constraints shared by interactive resizing and programmatic content area resizing.
        SizeLimits size_limits{};
        // Whether the user may resize the content area from the window edges.
        bool resizable = true;
        // Whether the system window button offers a full-screen action.
        bool allow_fullscreen = true;
        // Whether pointer input within this window is passed to windows below.
        bool mouse_passthrough = false;
        // Whether to show the window once resources and styling are ready.
        bool visible = true;
        // Whether to activate the window when it is first shown.
        bool focus_on_show = true;
        // Whether the window initially floats above ordinary windows.
        bool floating = false;
        // Whether to start maximized. Requires resizable to be true.
        bool maximized = false;
        // Whether to use the system title bar and border.
        bool decorated = true;
        // Whether to show title text in the title bar, independent of the title value stored by the system. Always hidden when transparent is true.
        bool title_visible = true;
        // Whether to show the system window buttons (macOS traffic lights). Has no effect when decorated is false.
        bool window_controls_visible = true;
        // Whether the content area extends into the title bar. Requires a decorated window. Enabled automatically when transparent is true.
        bool full_size_content = false;
        // Hit region for the custom-drawn title bar, in content area logical coordinates. Disabled when width or height is not positive.
        Rect titlebar_region{};
        // Whether the system draws an outer shadow for the window.
        bool shadow = true;
        // Whether transparent framebuffer pixels let content below the window show through. When enabled, the system title bar background and title
        // text are hidden; enabled automatically when backdrop is not None.
        bool transparent = false;
        // Window backdrop effect; a non-None value implies a transparent framebuffer and hides the title bar.
        Backdrop backdrop{};
        // Whether to wait for vertical sync. When disabled, immediate present mode is preferred, falling back to FIFO if necessary.
        bool vsync = true;
        // Font file and caching policy used by this window.
        Canvas::Font font{};
        // Shared graphics device to use; an empty handle means a shared device is acquired or created automatically.
        GraphicsDevice device{};
        // Per-window event queue capacity; the oldest event is dropped when the limit is reached.
        std::size_t event_queue_capacity = 4096;
    };

    // Creates a window with default options.
    Window();

    // Validates the options and creates the native window and drawing resources.
    // `options` — Initial window style, size, and font configuration.
    // Throws UsageError if the window options violate the interface contract.
    explicit Window(const Options& options);

    Window(const Window&) = delete;

    // Releases drawing resources and then the native window.
    // Destroy after the outer call that triggered native event dispatch returns. Destroying during dispatch or on a non-owning thread prints
    // diagnostics and terminates the process.
    // After CloseRequested is received, the main loop decides whether to destroy or hide the window.
    ~Window();

    Window& operator=(const Window&) = delete;

    // Reads the shared graphics device handle used by this window.
    GraphicsDevice GetGraphicsDevice() const;

    // Enqueues a CloseRequested event in this window's event queue.
    // Throws UsageError if called from another thread.
    void RequestClose();

    // Sets a callback for AppKit interactive resizing; the callback runs synchronously inside the native size-change callback.
    // The callback may call Redraw, Draw*, and Present directly; exceptions are reported later at the next Application::PollEvents.
    // Replacing or clearing a running callback takes effect for subsequent resize events.
    void SetLiveResizeCallback(std::function<void()> callback);

    // Shows the native window.
    // `activate` — Whether to activate the window when showing it.
    void Show(bool activate = true);

    // Hides the window from the screen.
    void Hide();

    // Activates a window that is already shown.
    // Throws UsageError if the window has not been shown yet.
    void Focus();

    // Requests a one-time attention prompt from the system.
    void RequestAttention();

    // Puts the window into the minimized state.
    void Minimize();

    // Maximizes a window that is in windowed mode and allows resizing.
    void Maximize();

    // Restores a minimized or maximized window to its normal state.
    void Restore();

    // Switches between the normal and floating native window levels.
    void SetFloating(bool enabled);

    // Changes the user's permission to resize from the edges. A maximized window is restored before disabling.
    // Call only when the window is in windowed mode.
    void SetResizable(bool enabled);

    // Sets whether this window passes pointer input to windows below.
    void SetMousePassthrough(bool enabled);

    // Moves the content area's top-left corner to the given screen logical coordinates.
    // Call only when the window is in windowed mode.
    void Move(int x, int y);

    // Adjusts the content area's logical width and height.
    // Call only in windowed mode, with positive dimensions that satisfy the current limits.
    void Resize(int width, int height);

    // Sets logical size limits for the content area. In windowed mode the current size is clamped as well.
    void SetSizeLimits(const SizeLimits& limits);

    // Copies the title text and hands it to the window system.
    // Throws UsageError if the text contains NUL.
    void SetTitle(std::string_view title);

    // Sets the hit region of the custom-drawn title bar, in content area logical coordinates.
    // `region` — Disabled when width or height is not positive; the caller updates it after the window is resized.
    // Throws UsageError if a component is not a finite number.
    void SetTitlebarRegion(Rect region);

    // Sets the window backdrop effect.
    // `options` — Material, compositing mode, activation state, corner radius, and Glass parameters.
    // Throws UsageError if an enumerator, corner radius, or tint is invalid, or a non-None material is requested while the window was created without
    // a transparent framebuffer.
    // Throws Error if the replacement native view could not be created. The previous effect is kept.
    void SetBackdrop(const Backdrop& options);

    // Queries whether the window is shown.
    bool IsVisible() const;

    // Queries whether the window is visible and not minimized. Whether a drawing target is actually acquired is determined by Redraw's return value.
    bool IsPresentable() const;

    // Queries whether the native window is minimized.
    bool IsMinimized() const;

    // Queries whether the native window is maximized.
    bool IsMaximized() const;

    // Queries whether this window is in system full-screen mode.
    bool IsFullscreen() const;

    // Queries whether the window is at the floating native level.
    bool IsFloating() const;

    // Queries whether the user can resize the window by dragging its edges.
    bool IsResizable() const;

    // Queries whether the window's pointer input is passed to windows below.
    bool IsMousePassthrough() const;

    // Queries whether the window currently has keyboard focus.
    bool IsFocused() const;

    // Reads the native window's current logical-point-to-pixel display scale.
    float GetDisplayScale() const;

    // Reads the hit region of the custom-drawn title bar.
    Rect GetTitlebarRegion() const;

    // Reads the window backdrop effect configuration.
    Backdrop GetBackdrop() const;

    // Reads the framebuffer's current physical pixel size. Canvas::GetPixelSize reads the presented canvas extent.
    PixelSize GetPixelSize() const;

    // Reads the content area's top-left corner in screen logical coordinates; coordinates may be negative.
    Point GetPosition() const;

    // Reads the logical size of the window's content area.
    Size GetSize() const;

    // Reads the content area's current logical width and height limits.
    SizeLimits GetSizeLimits() const;

    // Returns a borrowed NSWindow pointer for native integration.
    // Returns the handle as void*, valid until the Window is destroyed.
    void* GetNativeHandle() const;

    // Borrows the drawing interface for this window's lifetime.
    Canvas& GetCanvas() noexcept;
    const Canvas& GetCanvas() const noexcept;
    // Borrows the input interface for this window's lifetime.
    Input& GetInput() noexcept;
    const Input& GetInput() const noexcept;

  private:
    friend class Canvas;
    friend class Input;
    struct Impl;

    std::unique_ptr<Impl> impl_;
    Canvas canvas_{*this};
    Input input_{*this};
};
}
