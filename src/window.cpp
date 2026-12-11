#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <vk_window_lib/errors.hpp>

#include "geometry.hpp"
#include "platform/window.hpp"
#include "vulkan/presentation.hpp"
#include "window.hpp"

namespace vk_window_lib
{
static int ToGlfwBool(bool value)
{
    if (value) return GLFW_TRUE;

    return GLFW_FALSE;
}

static int ScaleCoordinate(int value, float scale)
{
    const double result = std::round(double(value) * scale);
    if (result < std::numeric_limits<int>::min() || result > std::numeric_limits<int>::max())
    {
        throw ArgumentError("Scaled window coordinate exceeds the integer range");
    }
    return static_cast<int>(result);
}

static void SetWindowPosition(GLFWwindow* window, int x, int y)
{
    const float scale = GetScreenCoordinateScale();
    SetNativeClientPosition(window, ScaleCoordinate(x, scale), ScaleCoordinate(y, scale));
}

static void SetWindowContentSize(GLFWwindow* window, int width, int height)
{
    const float scale = GetClientCoordinateScale(window);
    SetNativeClientSize(window, ScaleCoordinate(width, scale), ScaleCoordinate(height, scale));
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
    const auto minimum = limits.minimum.value_or(Window::SizeLimits::Extent{1, 1});

    if (minimum.width <= 0 || minimum.height <= 0 ||
        (limits.maximum && (limits.maximum->width < minimum.width || limits.maximum->height < minimum.height)))
    {
        throw ArgumentError("Window size limits must be positive and ordered in both dimensions");
    }
}

static Window::SizeLimits::Extent ClampWindowSize(int width, int height, const Window::SizeLimits& limits)
{
    const auto minimum = limits.minimum.value_or(Window::SizeLimits::Extent{1, 1});
    const auto maximum = limits.maximum.value_or(Window::SizeLimits::Extent{std::numeric_limits<int>::max(), std::numeric_limits<int>::max()});
    return {std::clamp(width, minimum.width, maximum.width), std::clamp(height, minimum.height, maximum.height)};
}

static bool IsWindowSizeAllowed(int width, int height, const Window::SizeLimits& limits)
{
    const auto size = ClampWindowSize(width, height, limits);
    return width == size.width && height == size.height;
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

void DestroyWindow::operator()(GLFWwindow* window) const noexcept
{
    glfwDestroyWindow(window);
}

static int ToWindowCoordinate(float value)
{
    if (!std::isfinite(value) || double(value) < std::numeric_limits<int>::min() || double(value) > std::numeric_limits<int>::max())
    {
        throw ArgumentError("Window coordinates and dimensions must be finite and within the integer range");
    }
    return static_cast<int>(value);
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
    RequireRegion(options.titlebar_region);
    ValidateBackdropOptions(options.backdrop);

    if (!options.transparent && options.backdrop.material != Window::Backdrop::Material::None)
    {
        throw ArgumentError("A window backdrop requires transparent to be true");
    }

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
        ToWindowCoordinate(options.position->x);
        ToWindowCoordinate(options.position->y);
    }
}

static std::unique_ptr<GLFWwindow, DestroyWindow> CreateNativeWindow(const Window::Options& options, WindowPresentationPath path)
{
    CallWindowApi("glfwDefaultWindowHints", &glfwDefaultWindowHints);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_CLIENT_API, GLFW_NO_API);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_RESIZABLE, ToGlfwBool(options.resizable));
    SetPresentationWindowHints(path);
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

Window::Impl::Impl(Window& owner, const Window::Options& options, WindowPresentationPath path)
    : transparent_framebuffer_(options.transparent), allow_fullscreen_(options.allow_fullscreen), window(CreateNativeWindow(options, path)),
      renderer(window.get(), path, options.vsync, options.font, options.device, runtime), events(window.get(), options.event_queue_capacity),
      size_limits_(options.size_limits), owner_(owner)
{
}

void Window::Impl::ConfigureNativeWindow(const Window::Options& options)
{
    // Applying initial attributes may trigger callbacks synchronously; Window already owns the implementation object at this point.
    events.BindNativeCallbacks();
    ConfigureWindowStyle(window.get(), options);
    touch_observer_ = ObserveNativeTouchInput(window.get());
    events.SetTitlebarRegion(options.titlebar_region);
    SetWindowContentSize(window.get(), options.width, options.height);
    ApplySizeLimits(options.size_limits);
    CallWindowApi("glfwSetWindowAttrib", &glfwSetWindowAttrib, window.get(), GLFW_MOUSE_PASSTHROUGH, ToGlfwBool(options.mouse_passthrough));
    if (options.position)
    {
        SetWindowPosition(window.get(), static_cast<int>(options.position->x), static_cast<int>(options.position->y));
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

void Window::Impl::ApplySizeLimits(const Window::SizeLimits& limits)
{
    SetNativeSizeLimits(window.get(), limits);
    size_limits_ = limits;
    if (!IsFullscreen())
    {
        int width = 0, height = 0;
        GetWindowContentSize(window.get(), width, height);
        const float scale = GetClientCoordinateScale(window.get());
        width = ScaleCoordinate(width, 1.0f / scale);
        height = ScaleCoordinate(height, 1.0f / scale);
        const auto next = ClampWindowSize(width, height, limits);

        if (width != next.width || height != next.height) SetWindowContentSize(window.get(), next.width, next.height);
    }
}

void Window::Impl::Show(bool activate)
{
    if (activate && owner_.IsMinimized()) CallWindowApi("glfwRestoreWindow", &glfwRestoreWindow, window.get());

    // Temporarily override GLFW's FOCUS_ON_SHOW to implement the requested activation policy.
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

bool Window::Impl::IsFullscreen() const
{
    return IsNativeWindowFullscreen(window.get());
}

bool Window::Impl::IsResizable() const
{
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window.get(), GLFW_RESIZABLE) == GLFW_TRUE;
}

void Window::Impl::ApplyBackdrop(const Window::Backdrop& options)
{
    ApplyNativeBackdrop(window.get(), options, backdrop_);
    backdrop_options_ = options;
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

BeginFrameResult Window::Impl::Redraw(Color background, std::optional<Rect> region)
{
    auto& target = SynchronizeScale("Render");
    const bool visible_and_not_minimized = owner_.IsVisible() && !owner_.IsMinimized();

    if (visible_and_not_minimized) SynchronizeDrawableSize();

    return target.Redraw(background, visible_and_not_minimized, region);
}

Window::Window() : Window(Options{}) {}

Window::Window(const Window::Options& options)
{
    ValidateWindowOptions(options);
    impl_ = Impl::Create(*this, options);
    impl_->ConfigureNativeWindow(options);
    impl_->runtime.RegisterWindow(impl_->events, [impl = impl_.get()] { impl->SynchronizeDrawableSize(); });
}

Window::~Window()
{
    if (!impl_->runtime.IsMainThread())
    {
        std::fputs("vk_window_lib: Destroy Window on the thread that created it.\n", stderr);
        std::terminate();
    }

    if (impl_->renderer.in_render_callback_)
    {
        std::fputs("vk_window_lib: Destroy Window after its Render callback returns.\n", stderr);
        std::terminate();
    }

    EventDispatchScope::RequireWindowDestructionAllowed();
    impl_->runtime.UnregisterWindow(impl_->events);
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

GraphicsDevice Window::GetDevice() const
{
    impl_->runtime.RequireMainThread();
    return impl_->renderer.GetDevice();
}

void* Window::GetNativeHandle() const
{
    impl_->runtime.RequireMainThread();
    return GetNativeWindowHandle(impl_->window.get());
}

void Window::RequestClose()
{
    impl_->runtime.RequireMainThread();
    impl_->events.RequestClose();
}

void Window::Show()
{
    impl_->renderer.RequireIdle("Show");
    impl_->Show(true);
}

void Window::ShowWithoutActivating()
{
    impl_->renderer.RequireIdle("ShowWithoutActivating");
    impl_->Show(false);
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

void Window::Focus()
{
    impl_->runtime.RequireMainThread();

    if (!IsVisible()) throw StateError("Show the window before focusing it");

    CallWindowApi("glfwFocusWindow", &glfwFocusWindow, impl_->window.get());
}

bool Window::IsFocused() const
{
    impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, impl_->window.get(), GLFW_FOCUSED) == GLFW_TRUE;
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
    // SW_RESTORE would also show and activate an ordinary hidden window.
    if (!IsMinimized() && !IsMaximized()) return;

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

void Window::SetFullscreen(bool enabled)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("SetFullscreen");

    if (enabled && !impl_->allow_fullscreen_) throw StateError("This window does not allow fullscreen");

    if (IsFullscreen() == enabled) return;

    std::size_t index = 0;

    if (enabled) index = GetDisplayIndex();

    SetNativeWindowFullscreen(impl_->window.get(), index, enabled);
    impl_->SynchronizeDrawableSize();
}

std::size_t Window::GetDisplayIndex() const
{
    impl_->runtime.RequireMainThread();
    const auto displays = QueryNativeDisplays();

    if (displays.empty()) throw WindowError("No display is connected");

    const auto position = GetPosition();
    int width = 0, height = 0;
    GetWindowContentSize(impl_->window.get(), width, height);
    const double scale = GetScreenCoordinateScale();
    const double right = position.x + width / scale, bottom = position.y + height / scale;
    double best_area = 0;
    std::size_t best = 0;
    for (std::size_t i = 0; i < displays.size(); ++i)
    {
        const auto bounds = displays[i].bounds;
        const auto w = std::min(right, double(bounds.x) + bounds.w) - std::max(position.x, bounds.x);
        const auto h = std::min(bottom, double(bounds.y) + bounds.h) - std::max(position.y, bounds.y);

        if (w <= 0 || h <= 0) continue;

        if (w * h > best_area)
        {
            best = i;
            best_area = w * h;
        }
    }
    return best;
}

void Window::SetDisplay(std::size_t index)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("SetDisplay");
    impl_->RequireWindowed();
    const auto displays = QueryNativeDisplays();

    if (index >= displays.size()) throw ArgumentError("Invalid display index");

    const auto area = displays[index].work_area;
    const double scale = GetScreenCoordinateScale();
    const bool maximized = IsMaximized();

    if (maximized || IsMinimized()) Restore();

    // The client size in native coordinates may change while moving between monitors with different scales.
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        int w = 0, h = 0;
        GetWindowContentSize(impl_->window.get(), w, h);
        const auto left = std::round((double(area.x) + area.w * 0.5) * scale - w * 0.5);
        const auto top = std::round((double(area.y) + area.h * 0.5) * scale - h * 0.5);
        if (left < std::numeric_limits<int>::min() || left > std::numeric_limits<int>::max() || top < std::numeric_limits<int>::min() ||
            top > std::numeric_limits<int>::max())
        {
            throw WindowError("Display center exceeds the native window coordinate range");
        }
        SetNativeClientPosition(impl_->window.get(), static_cast<int>(left), static_cast<int>(top));
    }

    if (maximized) Maximize();

    impl_->SynchronizeDrawableSize();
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
    SetWindowPosition(impl_->window.get(), x, y);
}

void Window::Move(Point position)
{
    Move(ToWindowCoordinate(position.x), ToWindowCoordinate(position.y));
}

Point Window::GetPosition() const
{
    impl_->runtime.RequireMainThread();
    int x = 0, y = 0;
    CallWindowApi("glfwGetWindowPos", &glfwGetWindowPos, impl_->window.get(), &x, &y);
    const float scale = GetScreenCoordinateScale();
    return {x / scale, y / scale};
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

void Window::Resize(Size size)
{
    Resize(ToWindowCoordinate(size.width), ToWindowCoordinate(size.height));
}

Size Window::GetSize() const
{
    impl_->runtime.RequireMainThread();
    int width = 0, height = 0;
    GetWindowContentSize(impl_->window.get(), width, height);
    return ToLogicalSize(impl_->window.get(), width, height);
}

PixelSize Window::GetFramebufferSize() const
{
    impl_->runtime.RequireMainThread();
    return GetWindowFramebufferSize(impl_->window.get());
}

float Window::GetDisplayScale() const
{
    impl_->runtime.RequireMainThread();
    return GetNativeDisplayScale(impl_->window.get());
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

void Window::SetLiveResizeCallback(std::function<void()> callback)
{
    impl_->runtime.RequireMainThread();

    impl_->events.SetLiveResizeCallback(std::move(callback));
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
    RequireRegion(region);
    impl_->events.SetTitlebarRegion(region);
}

Rect Window::GetTitlebarRegion() const
{
    impl_->runtime.RequireMainThread();
    return impl_->events.GetTitlebarRegion();
}

void Window::SetBackdrop(const Window::Backdrop& options)
{
    impl_->runtime.RequireMainThread();
    impl_->renderer.RequireIdle("SetBackdrop");
    ValidateBackdropOptions(options);

    if (options.material != Window::Backdrop::Material::None && !impl_->transparent_framebuffer_)
    {
        throw StateError("A backdrop requires a window created with transparent enabled");
    }
    impl_->ApplyBackdrop(options);
}

Color Window::GetDefaultBackground() const
{
    impl_->runtime.RequireMainThread();
    return GetNativeWindowBackground(impl_->window.get());
}

Window::Backdrop Window::GetBackdrop() const
{
    impl_->runtime.RequireMainThread();
    return impl_->backdrop_options_;
}

Window::BackdropSupport Window::GetBackdropSupport() const
{
    impl_->runtime.RequireMainThread();
    return GetNativeBackdropSupport(impl_->backdrop_options_.material);
}
}
