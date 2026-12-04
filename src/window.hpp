#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include <vk_window_lib/window.hpp>

#include "platform.hpp"
#include "canvas.hpp"
#include "input.hpp"

namespace vk_window_lib
{
// Deleter that releases a GLFW window on its owning main thread.
struct DestroyWindow
{
    void operator()(GLFWwindow* window) const noexcept;
};

// Stores the runtime, GLFW window, renderer, interaction policy and event context in dependency order, releasing them in reverse order on
// destruction.
struct Window::Impl
{
    Runtime runtime;
    std::unique_ptr<GLFWwindow, DestroyWindow> window;
    Renderer renderer;
    WindowEvents events;
    Window::SizeLimits size_limits_;
    Window& owner_;
    bool transparent_framebuffer_;
    std::unique_ptr<void, BackdropRelease> backdrop_;
    Window::Backdrop backdrop_options_{};

    Impl(Window& owner, const Window::Options& options);

    // Binds native callbacks and applies initial window options after Window owns the implementation object.
    void ConfigureNativeWindow(const Window::Options& options);

    // Synchronizes the current GLFW framebuffer pixel size to the drawing target.
    void SynchronizeDrawableSize();

    // Checks that the window is outside a frame, then synchronizes the current display scale to the renderer.
    Renderer& SynchronizeScale(std::string_view operation);

    // Synchronizes the display scale and drawable size, then asks the renderer to begin a frame.
    bool Redraw(Color background, std::optional<Rect> region = std::nullopt);

    // Applies logical size limits to GLFW. Empty upper bounds map to GLFW_DONT_CARE.
    void SetNativeSizeLimits(const Window::SizeLimits& limits);
    // Updates the native and library size limits and clamps the current size in windowed mode.
    void ApplySizeLimits(const Window::SizeLimits& limits);
    // Shows the window and applies the requested activation policy.
    void Show(bool activate);
    // Rejects operations only allowed in normal windowed mode.
    // Throws UsageError if the window is fullscreen.
    void RequireWindowed() const;

    // Reads the NSWindow's system fullscreen state.
    bool IsFullscreen() const;
    // Reads GLFW's window edge resize flag.
    bool IsResizable() const;
    // Replaces and rebuilds the window backdrop; removes the existing view when options.material is None.
    void ApplyBackdrop(const Window::Backdrop& options);

    // Gets the NSWindow pointer borrowed from GLFW and checks for native call errors.
    void* GetCheckedNativeWindow() const;
};

}
