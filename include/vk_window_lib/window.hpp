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
/** @brief Owns the native window, per-window input, and drawing resources. */
class Window
{
  public:
    /** @brief Width and height constraints expressed in content area logical points. */
    struct SizeLimits
    {
        /** @brief Minimum content area width as a positive value. */
        int min_width = 1;
        /** @brief Minimum content area height as a positive value. */
        int min_height = 1;
        /** @brief Maximum content area width. Zero means no width limit. */
        int max_width = 0;
        /** @brief Maximum content area height. Zero means no height limit. */
        int max_height = 0;
    };

    /** @brief Window backdrop effect configuration. */
    struct Backdrop
    {
        /** @brief Semantic type of the window backdrop material. Non-Glass entries map to NSVisualEffectMaterial; Glass uses NSGlassEffectView. */
        enum class Material
        {
            /** @brief Disables the backdrop effect. */
            None,
            /** @brief Title bar material. */
            Titlebar,
            /** @brief Selection area material. */
            Selection,
            /** @brief Menu material. */
            Menu,
            /** @brief Popover material. */
            Popover,
            /** @brief Sidebar material. */
            Sidebar,
            /** @brief Header or footer material. */
            HeaderView,
            /** @brief Sheet material. */
            Sheet,
            /** @brief Opaque window background material. */
            WindowBackground,
            /** @brief HUD window material. */
            HudWindow,
            /** @brief Full-screen modal interface material. */
            FullScreenUI,
            /** @brief Tool tip material. */
            ToolTip,
            /** @brief Content area background material. */
            ContentBackground,
            /** @brief Material beneath the window background, a common choice for full-window frosted glass. */
            UnderWindowBackground,
            /** @brief Material beneath a document page. */
            UnderPageBackground,
            /** @brief Liquid Glass on macOS 26 and later; older systems fall back to UnderWindowBackground. */
            Glass,
            /** @brief Number of enumerators, used for range checks. */
            Count
        };

        /** @brief Activation state of the backdrop material. */
        enum class State
        {
            /** @brief Follows the window's active state automatically. */
            FollowsWindowActiveState,
            /** @brief Always uses the active appearance. */
            Active,
            /** @brief Always uses the inactive appearance. */
            Inactive,
            /** @brief Number of enumerators, used for range checks. */
            Count
        };

        /** @brief Backdrop material; None disables the effect. */
        Material material = Material::None;
        /** @brief Composites with this window's content when true, otherwise behind the window. */
        bool within_window = false;
        /** @brief Activation state of the material. */
        State state = State::FollowsWindowActiveState;
        /** @brief Whether to use the emphasized appearance; applies only to non-Glass materials. */
        bool emphasized = false;
        /** @brief Corner radius; zero means no masking. */
        float corner_radius = 0.0f;
        /** @brief Uses the clearer Glass style; ignored by other materials. */
        bool clear_glass = false;
        /** @brief Glass tint; empty means no tint, and other materials ignore it. */
        std::optional<Color> tint = std::nullopt;
        /** @brief Glass interactive feedback; effective from macOS 27 and ignored by other materials. */
        bool interactive = false;
    };

    /** @brief Size, native style, and drawing configuration used when the window is first created. */
    struct Options
    {
        /** @brief Initial content area width; must be a positive number of logical points. */
        int width = 800;
        /** @brief Initial content area height; must be a positive number of logical points. */
        int height = 450;
        /** @brief Initial system title; must not contain NUL. */
        std::string title = "VK Window Lib";
        /** @brief Optional screen logical coordinates for the content area's top-left corner. An empty value lets the system choose the position. */
        std::optional<Point> position = std::nullopt;
        /** @brief Constraints shared by interactive resizing and programmatic content area resizing. */
        SizeLimits size_limits{};
        /** @brief Whether the user may resize the content area from the window edges. */
        bool resizable = true;
        /** @brief Whether the system window button offers a full-screen action. */
        bool allow_fullscreen = true;
        /** @brief Whether pointer input within this window is passed to windows below. */
        bool mouse_passthrough = false;
        /** @brief Whether to show the window once resources and styling are ready. */
        bool visible = true;
        /** @brief Whether to activate the window when it is first shown. */
        bool focus_on_show = true;
        /** @brief Whether the window initially floats above ordinary windows. */
        bool floating = false;
        /** @brief Whether to start maximized. Requires resizable to be true. */
        bool maximized = false;
        /** @brief Whether to use the system title bar and border. */
        bool decorated = true;
        /** @brief Whether to show title text in the title bar, independent of the title value stored by the system.
         * Always hidden when transparent is true. */
        bool title_visible = true;
        /** @brief Whether to show the system window buttons (macOS traffic lights). Has no effect when decorated is false. */
        bool window_controls_visible = true;
        /** @brief Whether the content area extends into the title bar. Requires a decorated window.
         * Enabled automatically when transparent is true. */
        bool full_size_content = false;
        /** @brief Hit region for the custom-drawn title bar, in content area logical coordinates. Disabled when width or height is not positive. */
        Rect titlebar_region{};
        /** @brief Whether the system draws an outer shadow for the window. */
        bool shadow = true;
        /** @brief Whether transparent framebuffer pixels let content below the window show through.
         * When enabled, the system title bar background and title text are hidden; enabled automatically when backdrop is not None. */
        bool transparent = false;
        /** @brief Window backdrop effect; a non-None value implies a transparent framebuffer and hides the title bar. */
        Backdrop backdrop{};
        /** @brief Whether to wait for vertical sync. When disabled, immediate present mode is preferred, falling back to FIFO if necessary. */
        bool vsync = true;
        /** @brief Font file and caching policy used by this window. */
        Canvas::Font font{};
        /** @brief Shared graphics device to use; an empty handle means a shared device is acquired or created automatically. */
        GraphicsDevice device{};
        /** @brief Per-window event queue capacity; the oldest event is dropped when the limit is reached. */
        std::size_t event_queue_capacity = 4096;
    };

    /** @brief Creates a window with default options. */
    Window();

    /** @brief Validates the options and creates the native window and drawing resources.
     * @param options Initial window style, size, and font configuration.
     * @exception UsageError The window options violate the interface contract. */
    explicit Window(const Options& options);

    Window(const Window&) = delete;

    /// @brief Releases drawing resources and then the native window.
    /// @pre Destroy after the outer call that triggered native event dispatch returns.
    /// Destroying during dispatch or on a non-owning thread prints diagnostics and terminates the process.
    /// @note After CloseRequested is received, the main loop decides whether to destroy or hide the window.
    ~Window();

    Window& operator=(const Window&) = delete;

    /** @brief Reads the shared graphics device handle used by this window. */
    GraphicsDevice GetGraphicsDevice() const;

    /** @brief Enqueues a CloseRequested event in this window's event queue. @exception UsageError Called from another thread. */
    void RequestClose();

    /// @brief Sets a callback for AppKit interactive resizing; the callback runs synchronously inside the native size-change callback.
    /// @note The callback may call Redraw, Draw*, and Present directly; exceptions are reported later at the next Application::PollEvents.
    /// @note Replacing or clearing a running callback takes effect for subsequent resize events.
    void SetLiveResizeCallback(std::function<void()> callback);

    /** @brief Shows the native window. @param activate Whether to activate the window when showing it. */
    void Show(bool activate = true);

    /** @brief Hides the window from the screen. */
    void Hide();

    /** @brief Activates a window that is already shown. @exception UsageError The window has not been shown yet. */
    void Focus();

    /** @brief Requests a one-time attention prompt from the system. */
    void RequestAttention();

    /** @brief Puts the window into the minimized state. */
    void Minimize();

    /** @brief Maximizes a window that is in windowed mode and allows resizing. */
    void Maximize();

    /** @brief Restores a minimized or maximized window to its normal state. */
    void Restore();

    /** @brief Switches between the normal and floating native window levels. */
    void SetFloating(bool enabled);

    /** @brief Changes the user's permission to resize from the edges. A maximized window is restored before disabling.
     * @pre The window is not in full-screen mode. */
    void SetResizable(bool enabled);

    /** @brief Sets whether this window passes pointer input to windows below. */
    void SetMousePassthrough(bool enabled);

    /** @brief Moves the content area's top-left corner to the given screen logical coordinates. @pre The window is not in full-screen mode. */
    void Move(int x, int y);

    /** @brief Adjusts the content area's logical width and height.
     * @pre The window is not in full-screen mode, and the width and height are positive and satisfy the current limits. */
    void Resize(int width, int height);

    /** @brief Sets logical size limits for the content area. In windowed mode the current size is clamped as well. */
    void SetSizeLimits(const SizeLimits& limits);

    /** @brief Copies the title text and hands it to the window system. @exception UsageError The text contains NUL. */
    void SetTitle(std::string_view title);

    /// @brief Sets the hit region of the custom-drawn title bar, in content area logical coordinates.
    /// @param region Disabled when width or height is not positive; the caller updates it after the window is resized.
    /// @exception UsageError A component is not a finite number.
    void SetTitlebarRegion(Rect region);

    /// @brief Sets the window backdrop effect.
    /// @param options Material, compositing mode, activation state, corner radius, and Glass parameters.
    /// @exception UsageError An enumerator, corner radius, or tint is invalid, or a non-None material is requested
    /// while the window was created without a transparent framebuffer.
    /// @exception Error The replacement native view could not be created. The previous effect is kept.
    void SetBackdrop(const Backdrop& options);

    /** @brief Queries whether the window is shown. */
    bool IsVisible() const;

    /** @brief Queries whether the window is visible and not minimized.
     * Whether a drawing target is actually acquired is determined by Redraw's return value. */
    bool IsPresentable() const;

    /** @brief Queries whether the native window is minimized. */
    bool IsMinimized() const;

    /** @brief Queries whether the native window is maximized. */
    bool IsMaximized() const;

    /** @brief Queries whether this window is in system full-screen mode. */
    bool IsFullscreen() const;

    /** @brief Queries whether the window is at the floating native level. */
    bool IsFloating() const;

    /** @brief Queries whether the user can resize the window by dragging its edges. */
    bool IsResizable() const;

    /** @brief Queries whether the window's pointer input is passed to windows below. */
    bool IsMousePassthrough() const;

    /** @brief Queries whether the window currently has keyboard focus. */
    bool IsFocused() const;

    /** @brief Reads the native window's current logical-point-to-pixel display scale. */
    float GetDisplayScale() const;

    /** @brief Reads the hit region of the custom-drawn title bar. */
    Rect GetTitlebarRegion() const;

    /** @brief Reads the window backdrop effect configuration. */
    Backdrop GetBackdrop() const;

    /** @brief Reads the framebuffer's current physical pixel size. Canvas::GetPixelSize reads the presented canvas extent. */
    PixelSize GetPixelSize() const;

    /** @brief Reads the content area's top-left corner in screen logical coordinates; coordinates may be negative. */
    Point GetPosition() const;

    /** @brief Reads the logical size of the window's content area. */
    Size GetSize() const;

    /** @brief Reads the content area's current logical width and height limits. */
    SizeLimits GetSizeLimits() const;

    /** @brief Returns a borrowed NSWindow pointer for native integration.
     * @return Handle represented as void*, valid until the Window is destroyed. */
    void* GetNativeHandle() const;

    /** @brief Borrows the drawing interface for this window's lifetime. */
    Canvas& GetCanvas() noexcept;
    const Canvas& GetCanvas() const noexcept;
    /** @brief Borrows the input interface for this window's lifetime. */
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
