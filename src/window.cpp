#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "platform.hpp"
#include "window.hpp"

namespace vk_window_lib
{
static int ToGlfwBool(bool value)
{
    if (value) return GLFW_TRUE;

    return GLFW_FALSE;
}

void Window::RequestClose()
{
    impl_->runtime.RequireMainThread();
    impl_->events.RequestClose();
}
static void SetWindowContentSize(GLFWwindow* window, int width, int height)
{
    CallWindowApi("glfwSetWindowSize", &glfwSetWindowSize, window, width, height);
}

static void GetWindowContentSize(GLFWwindow* window, int& width, int& height)
{
    CallWindowApi("glfwGetWindowSize", &glfwGetWindowSize, window, &width, &height);
}

static PixelSize GetWindowFramebufferSize(GLFWwindow* window)
{
    PixelSize size;
    CallWindowApi("glfwGetFramebufferSize", &glfwGetFramebufferSize, window, &size.width, &size.height);
    return size;
}

static void ValidateWindowLimits(const Window::SizeLimits& limits)
{
    const int min_width = limits.min_width.value_or(1);
    const int min_height = limits.min_height.value_or(1);
    const int max_width = limits.max_width.value_or(std::numeric_limits<int>::max());
    const int max_height = limits.max_height.value_or(std::numeric_limits<int>::max());
    if (min_width <= 0 || min_height <= 0 || max_width < min_width || max_height < min_height)
    {
        throw ArgumentError("Window size limits must be positive and ordered when set");
    }
}

static int ClampWindowDimension(int value, std::optional<int> minimum, std::optional<int> maximum)
{
    return std::clamp(value, minimum.value_or(1), maximum.value_or(std::numeric_limits<int>::max()));
}

static bool IsWindowSizeAllowed(int width, int height, const Window::SizeLimits& limits)
{
    return width == ClampWindowDimension(width, limits.min_width, limits.max_width) &&
           height == ClampWindowDimension(height, limits.min_height, limits.max_height);
}

static void ValidateTitlebarRegion(const Rect& region)
{
    if (!std::isfinite(region.x) || !std::isfinite(region.y) || !std::isfinite(region.w) || !std::isfinite(region.h))
    {
        throw ArgumentError("Title bar region must be finite");
    }
}

static void ValidateBackdropOptions(const Window::Backdrop& options)
{
    if (options.material < Window::Backdrop::Material::None || options.material >= Window::Backdrop::Material::Count ||
        options.state < Window::Backdrop::State::FollowsWindowActiveState || options.state >= Window::Backdrop::State::Count)
    {
        throw ArgumentError("Backdrop options contain an invalid enum value");
    }
    if (!std::isfinite(options.corner_radius) || options.corner_radius < 0)
    {
        throw ArgumentError("Backdrop corner radius must be finite and non-negative");
    }
    if (options.tint &&
        (!std::isfinite(options.tint->r) || !std::isfinite(options.tint->g) || !std::isfinite(options.tint->b) || !std::isfinite(options.tint->a)))
    {
        throw ArgumentError("Backdrop tint must be finite");
    }
}

static bool UsesTransparentFramebuffer(const Window::Options& options)
{
    return options.transparent || options.backdrop.material != Window::Backdrop::Material::None;
}

static NativeBackdrop ToNativeBackdrop(const Window::Backdrop& options)
{
    NativeBackdrop result;

    switch (options.material)
    {
    case Window::Backdrop::Material::Titlebar: result.material = NativeBackdropMaterial::Titlebar; break;
    case Window::Backdrop::Material::Selection: result.material = NativeBackdropMaterial::Selection; break;
    case Window::Backdrop::Material::Menu: result.material = NativeBackdropMaterial::Menu; break;
    case Window::Backdrop::Material::Popover: result.material = NativeBackdropMaterial::Popover; break;
    case Window::Backdrop::Material::Sidebar: result.material = NativeBackdropMaterial::Sidebar; break;
    case Window::Backdrop::Material::HeaderView: result.material = NativeBackdropMaterial::HeaderView; break;
    case Window::Backdrop::Material::Sheet: result.material = NativeBackdropMaterial::Sheet; break;
    case Window::Backdrop::Material::WindowBackground: result.material = NativeBackdropMaterial::WindowBackground; break;
    case Window::Backdrop::Material::HudWindow: result.material = NativeBackdropMaterial::HudWindow; break;
    case Window::Backdrop::Material::FullScreenUI: result.material = NativeBackdropMaterial::FullScreenUI; break;
    case Window::Backdrop::Material::ToolTip: result.material = NativeBackdropMaterial::ToolTip; break;
    case Window::Backdrop::Material::ContentBackground: result.material = NativeBackdropMaterial::ContentBackground; break;
    case Window::Backdrop::Material::UnderWindowBackground: result.material = NativeBackdropMaterial::UnderWindowBackground; break;
    case Window::Backdrop::Material::UnderPageBackground: result.material = NativeBackdropMaterial::UnderPageBackground; break;
    case Window::Backdrop::Material::Glass: result.material = NativeBackdropMaterial::Glass; break;
    case Window::Backdrop::Material::None:
    case Window::Backdrop::Material::Count: break;
    }

    switch (options.state)
    {
    case Window::Backdrop::State::Active: result.state = NativeBackdropState::Active; break;
    case Window::Backdrop::State::Inactive: result.state = NativeBackdropState::Inactive; break;
    case Window::Backdrop::State::FollowsWindowActiveState:
    case Window::Backdrop::State::Count: break;
    }

    result.within_window = options.within_window;
    result.emphasized = options.emphasized;
    result.corner_radius = options.corner_radius;
    result.clear_glass = options.clear_glass;
    result.tint = options.tint;
    result.interactive = options.interactive;
    return result;
}

void Window::Impl::SetNativeSizeLimits(const Window::SizeLimits& limits)
{
    const int min_width = limits.min_width.value_or(1);
    const int min_height = limits.min_height.value_or(1);
    const int max_width = limits.max_width.value_or(GLFW_DONT_CARE);
    const int max_height = limits.max_height.value_or(GLFW_DONT_CARE);

    CallWindowApi("glfwSetWindowSizeLimits", &glfwSetWindowSizeLimits, window.get(), min_width, min_height, max_width, max_height);
}

void Window::Impl::ApplySizeLimits(const Window::SizeLimits& limits)
{
    SetNativeSizeLimits(limits);
    size_limits_ = limits;
    if (!IsFullscreen())
    {
        int width = 0, height = 0;
        GetWindowContentSize(window.get(), width, height);
        const int next_width = ClampWindowDimension(width, limits.min_width, limits.max_width);
        const int next_height = ClampWindowDimension(height, limits.min_height, limits.max_height);

        if (width != next_width || height != next_height) SetWindowContentSize(window.get(), next_width, next_height);
    }
}

void Window::Impl::Show(bool activate)
{
    if (activate && owner_.IsMinimized()) CallWindowApi("glfwRestoreWindow", &glfwRestoreWindow, window.get());

    // Temporarily override GLFW's FOCUS_ON_SHOW so Show(false) does not steal focus.
    const int previous_focus = CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window.get(), GLFW_FOCUS_ON_SHOW);
    try
    {
        CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, window.get(), GLFW_FOCUS_ON_SHOW, ToGlfwBool(activate));
        CallWindowApi("glfwShowWindow", &glfwShowWindow, window.get());
    }
    catch (...)
    {
        glfwSetWindowAttrib(window.get(), GLFW_FOCUS_ON_SHOW, previous_focus);
        (void)glfwGetError(nullptr);
        throw;
    }
    CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, window.get(), GLFW_FOCUS_ON_SHOW, previous_focus);
}

void Window::Impl::RequireWindowed() const
{
    if (IsFullscreen()) throw StateError("This operation requires a windowed window");
}

bool Window::Impl::IsResizable() const
{
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window.get(), GLFW_RESIZABLE) == GLFW_TRUE;
}

void Window::Impl::ApplyBackdrop(const Window::Backdrop& options)
{
    std::unique_ptr<void, BackdropRelease> next;
    if (options.material != Window::Backdrop::Material::None)
    {
        next.reset(CreateWindowBackdrop(GetCheckedNativeWindow(), ToNativeBackdrop(options)));

        if (!next) throw WindowError("Cannot create the window backdrop");
    }
    backdrop_ = std::move(next);
    backdrop_options_ = options;
}

bool Window::Impl::IsFullscreen() const
{
    return IsNativeWindowFullscreen(GetCheckedNativeWindow());
}

void Window::Show(bool activate)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("Show");
    impl_->Show(activate);
}
void Window::Hide()
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("Hide");
    CallWindowApi("glfwHideWindow", &glfwHideWindow, impl_->window.get());
}
bool Window::IsVisible() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_VISIBLE);
}
bool Window::IsPresentable() const
{
    return IsVisible() && !IsMinimized();
}
void Window::Focus()
{
    impl_->runtime.RequireMainThread();

    if (!IsVisible()) throw StateError("Show the window before focusing it");

    CallWindowApi("glfwFocusWindow", &glfwFocusWindow, impl_->window.get());
}
void Window::RequestAttention()
{
    impl_->runtime.RequireMainThread();
    CallWindowApi("glfwRequestWindowAttention", &glfwRequestWindowAttention, impl_->window.get());
}
void Window::Minimize()
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("Minimize");
    CallWindowApi("glfwIconifyWindow", &glfwIconifyWindow, impl_->window.get());
}
void Window::Maximize()
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("Maximize");
    impl_->RequireWindowed();

    if (!IsResizable()) throw StateError("Maximization requires a resizable window");

    CallWindowApi("glfwMaximizeWindow", &glfwMaximizeWindow, impl_->window.get());
    impl_->SynchronizeDrawableSize();
}
void Window::Restore()
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("Restore");
    CallWindowApi("glfwRestoreWindow", &glfwRestoreWindow, impl_->window.get());
    impl_->SynchronizeDrawableSize();
}
bool Window::IsMinimized() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_ICONIFIED) == GLFW_TRUE;
}
bool Window::IsMaximized() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_MAXIMIZED) == GLFW_TRUE;
}
bool Window::IsFullscreen() const
{
    impl_->runtime.RequireMainThread();
    return impl_->IsFullscreen();
}
void Window::SetFloating(bool enabled)
{
    impl_->runtime.RequireMainThread();
    CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, impl_->window.get(), GLFW_FLOATING, ToGlfwBool(enabled));
}
bool Window::IsFloating() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_FLOATING) == GLFW_TRUE;
}
void Window::SetResizable(bool enabled)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("SetResizable");
    impl_->RequireWindowed();

    if (!enabled && IsMaximized()) CallWindowApi("glfwRestoreWindow", &glfwRestoreWindow, impl_->window.get());

    CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, impl_->window.get(), GLFW_RESIZABLE, ToGlfwBool(enabled));
    impl_->ApplySizeLimits(impl_->size_limits_);
    impl_->SynchronizeDrawableSize();
}
bool Window::IsResizable() const
{
    impl_->runtime.RequireMainThread();
    return impl_->IsResizable();
}
void Window::SetMousePassthrough(bool enabled)
{
    impl_->runtime.RequireMainThread();
    CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, impl_->window.get(), GLFW_MOUSE_PASSTHROUGH, ToGlfwBool(enabled));
}
bool Window::IsMousePassthrough() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_MOUSE_PASSTHROUGH);
}
void Window::Move(int x, int y)
{
    impl_->runtime.RequireMainThread();
    impl_->RequireWindowed();
    CallWindowApi("glfwSetWindowPos", &glfwSetWindowPos, impl_->window.get(), x, y);
}
Point Window::GetPosition() const
{
    impl_->runtime.RequireMainThread();
    int x = 0, y = 0;
    CallWindowApi("glfwGetWindowPos", &glfwGetWindowPos, impl_->window.get(), &x, &y);
    return {static_cast<float>(x), static_cast<float>(y)};
}
void Window::Resize(int width, int height)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("Resize");

    if (width <= 0 || height <= 0) throw ArgumentError("Window dimensions must be positive");

    impl_->RequireWindowed();
    if (!IsWindowSizeAllowed(width, height, impl_->size_limits_))
    {
        throw ArgumentError("Window dimensions exceed the size limits");
    }
    SetWindowContentSize(impl_->window.get(), width, height);
    impl_->SynchronizeDrawableSize();
}
void Window::SetSizeLimits(const Window::SizeLimits& limits)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("SetSizeLimits");
    ValidateWindowLimits(limits);
    impl_->ApplySizeLimits(limits);
    impl_->SynchronizeDrawableSize();
}
Window::SizeLimits Window::GetSizeLimits() const
{
    impl_->runtime.RequireMainThread();
    return impl_->size_limits_;
}
void Window::SetTitle(std::string_view title)
{
    impl_->runtime.RequireMainThread();

    if (title.find('\0') != std::string_view::npos) throw ArgumentError("Window title must not contain NUL");

    CallWindowApi("glfwSetWindowTitle", &glfwSetWindowTitle, impl_->window.get(), std::string(title).c_str());
}
void Window::SetTitlebarRegion(Rect region)
{
    impl_->runtime.RequireMainThread();
    ValidateTitlebarRegion(region);
    impl_->events.SetTitlebarRegion(region);
}

void Window::SetLiveResizeCallback(std::function<void()> callback)
{
    impl_->runtime.RequireMainThread();

    if (!callback)
    {
        impl_->events.SetLiveResizeCallback({});
        return;
    }

    // A callback may start a frame and then throw. Cancel that frame before the native event layer defers the error.
    impl_->events.SetLiveResizeCallback([this, callback = std::move(callback)] {
        try
        {
            callback();
        }
        catch (...)
        {
            impl_->renderer.Cancel();
            throw;
        }
    });
}
void Window::SetBackdrop(const Window::Backdrop& options)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("SetBackdrop");
    ValidateBackdropOptions(options);

    if (options.material != Window::Backdrop::Material::None && !impl_->transparent_framebuffer_)
    {
        throw StateError("Background effects require a window created with transparent or backdrop enabled");
    }
    impl_->ApplyBackdrop(options);
}

bool Window::IsFocused() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_FOCUSED) == GLFW_TRUE;
}
Size Window::GetSize() const
{
    impl_->runtime.RequireMainThread();
    int width = 0, height = 0;
    GetWindowContentSize(impl_->window.get(), width, height);
    return ToLogicalSize(width, height);
}

void DestroyWindow::operator()(GLFWwindow* window) const noexcept
{
    glfwDestroyWindow(window);
}

static void ValidateWindowOptions(const Window::Options& options)
{
    if (options.width <= 0 || options.height <= 0 || options.event_queue_capacity == 0 || options.title.find('\0') != std::string::npos)
    {
        throw ArgumentError("Window requires positive dimensions, a positive event queue capacity, and a title without NUL");
    }
    if (!options.decorated && options.full_size_content)
    {
        throw ArgumentError("Titlebar extensions require a decorated window");
    }
    ValidateTitlebarRegion(options.titlebar_region);
    ValidateBackdropOptions(options.backdrop);
    if (options.font.path.find('\0') != std::string::npos)
    {
        throw FontConfigurationError("Font path must not contain NUL");
    }
    if (options.font.atlas_size < 16)
    {
        throw FontConfigurationError("Invalid font cache configuration");
    }

    ValidateWindowLimits(options.size_limits);
    if (!IsWindowSizeAllowed(options.width, options.height, options.size_limits))
    {
        throw ArgumentError("Initial window dimensions exceed the size limits");
    }
    if (options.maximized && !options.resizable) throw ArgumentError("Initial maximization requires a resizable window");

    if (options.position)
    {
        for (const float value : {options.position->x, options.position->y})
        {
            if (!std::isfinite(value) || static_cast<double>(value) < std::numeric_limits<int>::min() ||
                static_cast<double>(value) > std::numeric_limits<int>::max())
            {
                throw ArgumentError("Window position must be finite and representable as integers");
            }
        }
    }
}

static std::unique_ptr<GLFWwindow, DestroyWindow> CreateNativeWindow(const Window::Options& options)
{
    const bool transparent = UsesTransparentFramebuffer(options);
    CallWindowApi("glfwDefaultWindowHints", &glfwDefaultWindowHints);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_CLIENT_API, GLFW_NO_API);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_RESIZABLE, ToGlfwBool(options.resizable));
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_TRANSPARENT_FRAMEBUFFER, ToGlfwBool(transparent));
    // Creates the window hidden, then shows it once the native style and Vulkan resources are ready.
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_VISIBLE, GLFW_FALSE);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_FOCUSED, GLFW_FALSE);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_DECORATED, ToGlfwBool(options.decorated));
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_FLOATING, ToGlfwBool(options.floating));
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_FOCUS_ON_SHOW, ToGlfwBool(options.focus_on_show));
    std::unique_ptr<GLFWwindow, DestroyWindow> window(glfwCreateWindow(options.width, options.height, options.title.c_str(), nullptr, nullptr));
    CheckWindowApi("glfwCreateWindow");

    if (!window) throw WindowError("Cannot create window");

    return window;
}

Window::Impl::Impl(Window& owner, const Window::Options& options)
    : window(CreateNativeWindow(options)),
      renderer(GetCheckedNativeWindow(), UsesTransparentFramebuffer(options), options.vsync, options.font, options.device, runtime),
      events(window.get(), options.event_queue_capacity), size_limits_(options.size_limits), owner_(owner),
      transparent_framebuffer_(UsesTransparentFramebuffer(options))
{
}

void Window::Impl::ConfigureNativeWindow(const Window::Options& options)
{
    // Applying initial attributes may trigger callbacks synchronously; Window already owns the implementation object at this point.
    events.BindNativeCallbacks();
    const NativeWindowStyle style{options.title_visible, options.window_controls_visible, options.full_size_content,
                                  options.decorated,     options.allow_fullscreen,        options.shadow};
    ConfigureWindowStyle(GetCheckedNativeWindow(), style, transparent_framebuffer_);
    events.SetTitlebarRegion(options.titlebar_region);
    SetWindowContentSize(window.get(), options.width, options.height);
    ApplySizeLimits(options.size_limits);
    CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, window.get(), GLFW_MOUSE_PASSTHROUGH, ToGlfwBool(options.mouse_passthrough));
    if (options.position)
    {
        CallWindowApi("glfwSetWindowPos", &glfwSetWindowPos, window.get(), static_cast<int>(options.position->x),
                      static_cast<int>(options.position->y));
    }
    SynchronizeDrawableSize();
    ApplyBackdrop(options.backdrop);
    if (options.maximized)
    {
        CallWindowApi("glfwMaximizeWindow", &glfwMaximizeWindow, window.get());
        SynchronizeDrawableSize();
    }
    if (options.visible) Show(options.focus_on_show);
}

void* Window::Impl::GetCheckedNativeWindow() const
{
    return GetCheckedCocoaWindow(window.get());
}

Window::~Window()
{
    if (!impl_->runtime.IsMainThread())
    {
        std::fputs("vk_window_lib: Destroy Window on the thread that created it.\n", stderr);
        std::terminate();
    }

    EventDispatchScope::RequireWindowDestructionAllowed();
    impl_->runtime.UnregisterWindow(impl_->events);
}
Window::Window() : Window(Options{}) {}

Window::Window(const Window::Options& options)
{
    ValidateWindowOptions(options);
    impl_ = std::make_unique<Impl>(*this, options);
    impl_->ConfigureNativeWindow(options);
    impl_->runtime.RegisterWindow(impl_->events, [impl = impl_.get()] { impl->SynchronizeDrawableSize(); });
}

void* Window::GetNativeHandle() const
{
    impl_->runtime.RequireMainThread();
    return impl_->GetCheckedNativeWindow();
}

void Window::Impl::SynchronizeDrawableSize()
{
    renderer.SetDrawableSize(GetWindowFramebufferSize(window.get()));
}

Renderer& Window::Impl::SynchronizeScale(std::string_view operation)
{
    // Geometry and fonts in one frame share the same scale, so refreshing is only allowed outside a frame.
    renderer.RequireIdle(operation);
    renderer.SetDisplayScale(owner_.GetDisplayScale());
    return renderer;
}

bool Window::Impl::Redraw(Color background, std::optional<Rect> region)
{
    std::string_view operation = "Redraw";

    if (region) operation = "RedrawRegion";

    auto& target = SynchronizeScale(operation);
    const bool can_present = owner_.IsPresentable();

    if (can_present) SynchronizeDrawableSize();

    return target.Redraw(background, can_present, region);
}

GraphicsDevice Window::GetGraphicsDevice() const
{
    impl_->runtime.RequireMainThread();
    return impl_->renderer.GetGraphicsDevice();
}
float Window::GetDisplayScale() const
{
    impl_->runtime.RequireMainThread();
    return GetNativeDisplayScale(GetNativeHandle());
}
Rect Window::GetTitlebarRegion() const
{
    impl_->runtime.RequireMainThread();
    return impl_->events.GetTitlebarRegion();
}
Window::Backdrop Window::GetBackdrop() const
{
    impl_->runtime.RequireMainThread();
    return impl_->backdrop_options_;
}

PixelSize Window::GetPixelSize() const
{
    impl_->runtime.RequireMainThread();
    return GetWindowFramebufferSize(impl_->window.get());
}

Canvas& Window::GetCanvas() noexcept
{
    return canvas_;
}

const Canvas& Window::GetCanvas() const noexcept
{
    return canvas_;
}

Input& Window::GetInput() noexcept
{
    return input_;
}

const Input& Window::GetInput() const noexcept
{
    return input_;
}

void CheckWindowApi(const char* operation)
{
    const char* description = nullptr;
    const int code = glfwGetError(&description);
    if (code != GLFW_NO_ERROR)
    {
        const char* message = description;

        if (!message) message = "Unknown window error";

        throw WindowError(std::string(operation) + ": " + message + " (GLFW " + std::to_string(code) + ")", code);
    }
}

void* GetCheckedCocoaWindow(GLFWwindow* window)
{
    return CallWindowApi("glfwGetCocoaWindow", &glfwGetCocoaWindow, window);
}
}
