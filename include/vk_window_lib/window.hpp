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

// windowsx.h aliases also rewrite member calls at the call site. Use the
// equivalent Win32 functions IsIconic and IsZoomed for native HWNDs.
#ifdef IsMinimized
#undef IsMinimized
#endif
#ifdef IsMaximized
#undef IsMaximized
#endif

namespace vk_window_lib
{
// Owns the native window, per-window input, and drawing resources.
class Window
{
  public:
    // Width and height constraints expressed in content area logical points.
    struct SizeLimits
    {
        // A width and height in whole logical points.
        struct Extent
        {
            constexpr Extent(int w, int h) noexcept : width(w), height(h) {}
            int width;
            int height;
        };

        // Each bound applies to both dimensions. Empty bounds impose no additional constraint.
        std::optional<Extent> minimum{};
        std::optional<Extent> maximum{};
    };

    // Window backdrop effect configuration.
    struct Backdrop
    {
        // Native backdrop materials available on the target platform.
        enum class Material
        {
            // Disables the backdrop effect.
            None,
#if defined(_WIN32)
            // Windows DWM
            Mica,
            MicaAlt,
            Acrylic,
#elif defined(__APPLE__)
            // macOS AppKit
            // Liquid Glass on macOS 26 and later; older systems fall back to UnderWindowBackground.
            LiquidGlass,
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
#endif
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
        // Whether to use the emphasized appearance for NSVisualEffectView.
        bool emphasized = false;
        // Requested radius in logical points. Zero disables masking, and the native effect applies at most 1024 points.
        float corner_radius = 0.0f;
        // Uses the clearer Liquid Glass style; ignored by other materials.
        bool clear_glass = false;
        // Liquid Glass tint; empty means no tint, and other materials ignore it.
        std::optional<Color> tint = std::nullopt;
        // Liquid Glass interactive feedback; effective from macOS 27 and ignored by other materials.
        bool interactive = false;
    };

    // The selected native effect and which Backdrop fields it can apply.
    struct BackdropSupport
    {
        enum class Effect
        {
            None,
            Mica,
            MicaAlt,
            Acrylic,
            VisualEffect,
            LiquidGlass
        };
        Effect effect = Effect::None;
        bool within_window = false;
        bool state = false;
        bool emphasized = false;
        bool corner_radius = false;
        bool clear_glass = false;
        bool tint = false;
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
        std::string title = "VK Window Lib Demo";
        // Optional screen logical coordinates for the content area's top-left corner. An empty value lets the system choose the position.
        std::optional<Point> position = std::nullopt;
        // Constraints shared by interactive resizing and programmatic content area resizing.
        SizeLimits size_limits{};
        // Whether the user may resize the content area from the window edges.
        bool resizable = true;
        // Whether fullscreen can be requested by the application or via a supported system window button.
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
        // Whether to show title text in the title bar, independent of the title value stored by the system.
        bool title_visible = true;
        // Whether the system title bar background is transparent on a decorated window.
        bool titlebar_transparent = false;
        // Whether to show the system window buttons (macOS traffic lights). Has no effect when decorated is false.
        bool window_controls_visible = true;
        // Whether the content area extends into the title bar. Requires a decorated window.
        bool full_size_content = false;
        // Hit region for the custom-drawn title bar, in content area logical coordinates. A zero width or height disables the region.
        Rect titlebar_region{};
        // Whether the system draws an outer shadow for the window.
        bool shadow = true;
        // Whether transparent framebuffer pixels let content below the window show through.
        bool transparent = false;
        // Window backdrop effect. A material other than None requires transparent to be true.
        Backdrop backdrop{};
        // Requests vertical sync. When disabled, DXGI uses interval zero and Vulkan surfaces prefer immediate presentation.
        bool vsync = true;
        // Font file and caching policy used by this window.
        Canvas::Font font{};
        // Shared graphics device to use; an empty handle means a shared device is acquired or created automatically.
        GraphicsDevice device{};
        // Maximum queued events. On overflow the oldest is dropped, except that a CloseRequested at the front displaces the incoming event.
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

    // Borrows the drawing interface for this window's lifetime.
    Canvas& GetCanvas() noexcept;
    const Canvas& GetCanvas() const noexcept;

    // Borrows the input interface for this window's lifetime.
    Input& GetInput() noexcept;
    const Input& GetInput() const noexcept;

    // Reads the shared graphics device handle used by this window.
    GraphicsDevice GetDevice() const;

    // Returns a borrowed NSWindow pointer on macOS or HWND on Windows for native integration.
    // Returns the handle as void*, valid until the Window is destroyed.
    void* GetNativeHandle() const;

    // Current straight sRGB background used by Canvas::Render when no color is supplied.
    Color GetDefaultBackground() const;

    // Requests closure and wakes the event loop. Consecutive queued CloseRequested events coalesce.
    // Throws UsageError if called from another thread.
    void RequestClose();

    // Shows the native window and requests activation.
    void Show();
    // Shows the native window without requesting activation.
    void ShowWithoutActivating();

    // Hides the window from the screen.
    void Hide();

    // Queries whether the window is shown.
    bool IsVisible() const;

    // Activates a window that is already shown.
    // Throws UsageError if the window has not been shown yet.
    void Focus();

    // Queries whether the window currently has keyboard focus.
    bool IsFocused() const;

    // Requests a one-time attention prompt from the system.
    void RequestAttention();

    // Puts the window into the minimized state.
    void Minimize();

    // Maximizes a window that is in windowed mode and allows resizing.
    void Maximize();

    // Restores a minimized or maximized window to its normal state.
    void Restore();

    // Queries whether the native window is minimized.
    bool IsMinimized() const;

    // Queries whether the native window is maximized.
    bool IsMaximized() const;

    // Queries whether this window is in system full-screen mode.
    bool IsFullscreen() const;

    // Requests system fullscreen on the current display. On macOS the native transition completes asynchronously.
    void SetFullscreen(bool enabled);
    // Returns an index into the current display list, preferring the display with the largest window overlap.
    std::size_t GetDisplayIndex() const;
    // Centers a windowed window in the selected display's work area.
    void SetDisplay(std::size_t index);

    // Switches between the normal and floating native window levels.
    void SetFloating(bool enabled);

    // Queries whether the window is at the floating native level.
    bool IsFloating() const;

    // Changes the user's permission to resize from the edges. A maximized window is restored before disabling.
    // Call only when the window is in windowed mode.
    void SetResizable(bool enabled);

    // Queries whether the user can resize the window by dragging its edges.
    bool IsResizable() const;

    // Sets whether this window passes pointer input to windows below.
    void SetMousePassthrough(bool enabled);

    // Queries whether the window's pointer input is passed to windows below.
    bool IsMousePassthrough() const;

    // Moves the content area's top-left corner to the given screen logical coordinates.
    // Call only when the window is in windowed mode.
    void Move(int x, int y);
    // Accepts finite logical coordinates in the integer range, truncated toward zero.
    void Move(Point position);

    // Reads the content area's top-left corner in screen logical coordinates; coordinates may be negative.
    Point GetPosition() const;

    // Adjusts the content area's logical width and height.
    // Call only in windowed mode, with positive dimensions that satisfy the current limits.
    void Resize(int width, int height);
    // Truncates finite logical dimensions in the integer range toward zero before checking size limits.
    void Resize(Size size);

    // Reads the logical size of the window's content area.
    Size GetSize() const;

    // Reads the framebuffer's current physical pixel size. Canvas::GetCanvasSize reads the drawing and readback extent.
    PixelSize GetFramebufferSize() const;

    // Reads the native window's current logical-point-to-pixel display scale.
    float GetDisplayScale() const;

    // Sets logical size limits for the content area. In windowed mode the current size is clamped as well.
    void SetSizeLimits(const SizeLimits& limits);

    // Reads the content area's current logical width and height limits.
    SizeLimits GetSizeLimits() const;

    // Sets a callback for native interactive resizing; the callback runs synchronously inside the native size-change callback.
    // Call Canvas::Render to draw at the new size. Exceptions are reported by Application::PumpEvents.
    // Replacing or clearing a running callback takes effect for subsequent resize events.
    void SetLiveResizeCallback(std::function<void()> callback);

    // Copies the title text and hands it to the window system.
    // Throws UsageError if the text contains NUL.
    void SetTitle(std::string_view title);

    // Sets the hit region of the custom-drawn title bar, in content area logical coordinates.
    // `region` — A zero width or height disables it. Update the region after resizing.
    // Throws UsageError if a component is not a finite number.
    void SetTitlebarRegion(Rect region);

    // Reads the hit region of the custom-drawn title bar.
    Rect GetTitlebarRegion() const;

    // Sets the window backdrop effect.
    // `options` — Material, compositing mode, activation state, corner radius, and Liquid Glass parameters.
    // Throws UsageError if an enumerator, corner radius, or tint is invalid, or a non-None material is requested while the window was created without
    // a transparent framebuffer.
    // Throws Error if the replacement native view could not be created. The previous effect is kept.
    void SetBackdrop(const Backdrop& options);

    // Reads the last accepted request, including fields ignored by the native effect.
    Backdrop GetBackdrop() const;
    // Describes the selected effect. System accessibility and power settings may still suppress it.
    BackdropSupport GetBackdropSupport() const;

  private:
    friend class Canvas;
    friend class Input;
    struct Impl;

    std::unique_ptr<Impl> impl_;
    Canvas canvas_{*this};
    Input input_{*this};
};
}
