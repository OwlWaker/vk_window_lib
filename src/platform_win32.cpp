#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <span>
#include <vector>
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_WIN32
#include <vulkan/vulkan_core.h>
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "platform.hpp"
#include "vulkan/presentation.hpp"

namespace vk_window_lib
{
namespace
{
struct WindowStyle
{
    GLFWwindow* window;
    bool transparent;
    bool full_content;
    bool hide_controls;
    UINT dpi;
    Window::SizeLimits limits;
    bool resizing = false;
    bool backdrop = false;
    bool has_drawable = false;
    WINDOWPLACEMENT windowed_placement{};
};

LONG TrackSize(int logical, UINT dpi, LONG frame)
{
    const double pixels = std::round(double(logical) * dpi / 96.0) + frame;
    return static_cast<LONG>(std::min(pixels, double(std::numeric_limits<LONG>::max())));
}

void ApplyTrackLimits(HWND hwnd, const WindowStyle& style, MINMAXINFO& info)
{
    RECT frame{};
    if (!AdjustWindowRectExForDpi(&frame, static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE)), FALSE,
                                  static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)), style.dpi))
    {
        return;
    }

    if (style.full_content) frame.top = 0;

    const LONG width = frame.right - frame.left;
    const LONG height = frame.bottom - frame.top;
    const auto minimum = style.limits.minimum.value_or(Window::SizeLimits::Extent{1, 1});
    info.ptMinTrackSize.x = TrackSize(minimum.width, style.dpi, width);
    info.ptMinTrackSize.y = TrackSize(minimum.height, style.dpi, height);
    if (style.limits.maximum)
    {
        info.ptMaxTrackSize.x = TrackSize(style.limits.maximum->width, style.dpi, width);
        info.ptMaxTrackSize.y = TrackSize(style.limits.maximum->height, style.dpi, height);
    }
}

void HandleTouchMessage(HWND hwnd, const WindowStyle& style, UINT message, WPARAM wparam)
{
    auto* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(style.window));

    if (!events) return;

    const UINT32 id = GET_POINTERID_WPARAM(wparam);
    Input::TouchPoint point{.id = id};
    if (message == WM_POINTERCAPTURECHANGED)
    {
        events->OnTouch(Input::Event::Type::TouchCancelled, point);
        return;
    }

    POINTER_INFO info{};

    if (!GetPointerInfo(id, &info) || info.pointerType != PT_TOUCH) return;

    if (info.pointerFlags & POINTER_FLAG_CANCELED)
    {
        events->OnTouch(Input::Event::Type::TouchCancelled, point);
        return;
    }

    POINT position = info.ptPixelLocation;

    if (!ScreenToClient(hwnd, &position)) return;

    const float scale = static_cast<float>(style.dpi) / 96;
    point.position = {position.x / scale, position.y / scale};
    Input::Event::Type type = Input::Event::Type::TouchMoved;

    if (message == WM_POINTERDOWN) type = Input::Event::Type::TouchBegan;

    else if (message == WM_POINTERUP) type = Input::Event::Type::TouchEnded;

    events->OnTouch(type, point);
}

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data)
{
    auto& style = *reinterpret_cast<WindowStyle*>(data);
    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(hwnd, WindowProcedure, id);
        delete &style;
        return DefSubclassProc(hwnd, message, wparam, lparam);
    }
    if (message == WM_POINTERDOWN || message == WM_POINTERUPDATE || message == WM_POINTERUP || message == WM_POINTERCAPTURECHANGED)
    {
        HandleTouchMessage(hwnd, style, message, wparam);
    }
    if (message == WM_DPICHANGED) style.dpi = HIWORD(wparam);

    if (message == WM_GETMINMAXINFO && !glfwGetWindowMonitor(style.window))
    {
        const LRESULT result = DefSubclassProc(hwnd, message, wparam, lparam);
        ApplyTrackLimits(hwnd, style, *reinterpret_cast<MINMAXINFO*>(lparam));
        return result;
    }
    if (message == WM_STYLECHANGING && wparam == static_cast<WPARAM>(GWL_STYLE) && style.hide_controls)
    {
        reinterpret_cast<STYLESTRUCT*>(lparam)->styleNew &= ~(WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    }
    if (message == WM_ENTERSIZEMOVE) style.resizing = true;

    if (message == WM_EXITSIZEMOVE) style.resizing = false;

    if (message == WM_NCCALCSIZE && wparam && style.full_content)
    {
        auto& bounds = reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam)->rgrc[0];
        const LONG top = bounds.top;
        const LRESULT result = DefSubclassProc(hwnd, message, wparam, lparam);
        bounds.top = top;
        if (IsZoomed(hwnd))
        {
            const UINT dpi = GetDpiForWindow(hwnd);
            bounds.top += GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
        }
        return result;
    }
    if (message == WM_NCHITTEST && !glfwGetWindowMonitor(style.window))
    {
        LRESULT hit = HTCLIENT;

        if (style.full_content && DwmDefWindowProc(hwnd, message, wparam, lparam, &hit)) return hit;

        hit = DefSubclassProc(hwnd, message, wparam, lparam);

        if (hit != HTCLIENT) return hit;

        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};

        if (!ScreenToClient(hwnd, &point)) return hit;

        const UINT dpi = GetDpiForWindow(hwnd);

        if (!dpi) return hit;

        if (style.full_content && !IsZoomed(hwnd) && (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_THICKFRAME) &&
            point.y < GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi))
        {
            return HTTOP;
        }
        auto* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(style.window));
        const float scale = static_cast<float>(dpi) / 96.0f;

        if (events && events->GetTitlebarRegion().Contains({point.x / scale, point.y / scale})) return HTCAPTION;

        return hit;
    }
    if (message == WM_ERASEBKGND && !style.transparent && !style.has_drawable)
    {
        RECT client{};
        GetClientRect(hwnd, &client);
        FillRect(reinterpret_cast<HDC>(wparam), &client, GetSysColorBrush(COLOR_WINDOW));
        return 1;
    }
    return DefSubclassProc(hwnd, message, wparam, lparam);
}

WindowStyle& GetStyle(HWND hwnd)
{
    DWORD_PTR data = 0;

    if (!GetWindowSubclass(hwnd, WindowProcedure, 1, &data)) throw WindowError("Cannot query the window style");

    return *reinterpret_cast<WindowStyle*>(data);
}
}

void* GetNativeWindowHandle(GLFWwindow* window)
{
    return CallWindowApi("glfwGetWin32Window", &glfwGetWin32Window, window);
}

float GetNativeDisplayScale(GLFWwindow* window)
{
    const UINT dpi = GetDpiForWindow(static_cast<HWND>(GetNativeWindowHandle(window)));

    if (!dpi) throw WindowError("Cannot query the window DPI");

    return static_cast<float>(dpi) / 96.0f;
}

float GetClientCoordinateScale(GLFWwindow* window)
{
    return GetNativeDisplayScale(window);
}

float GetScreenCoordinateScale()
{
    float x = 1, y = 1;
    auto* monitor = CallWindowApi("glfwGetPrimaryMonitor", &glfwGetPrimaryMonitor);

    if (!monitor) throw WindowError("Cannot query the primary monitor");

    CallWindowApi("glfwGetMonitorContentScale", &glfwGetMonitorContentScale, monitor, &x, &y);
    return x;
}

static int CheckedWindowDimension(int64_t value)
{
    if (value < INT_MIN || value > INT_MAX) throw ArgumentError("Window rectangle exceeds the integer range");

    return static_cast<int>(value);
}

void SetNativeClientSize(GLFWwindow* window, int width, int height)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    RECT outer{}, client{};

    if (!GetWindowRect(hwnd, &outer) || !GetClientRect(hwnd, &client)) throw WindowError("Cannot measure the window frame");

    const int w = CheckedWindowDimension(int64_t(width) + outer.right - outer.left - client.right);
    const int h = CheckedWindowDimension(int64_t(height) + outer.bottom - outer.top - client.bottom);

    if (!SetWindowPos(hwnd, nullptr, 0, 0, w, h, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE)) throw WindowError("Cannot resize the window");
}

void SetNativeClientPosition(GLFWwindow* window, int x, int y)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    // Moving to a different monitor can change the frame thickness during the first SetWindowPos.
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        POINT origin{};
        RECT outer{};

        if (!ClientToScreen(hwnd, &origin) || !GetWindowRect(hwnd, &outer)) throw WindowError("Cannot measure the window origin");

        if (origin.x == x && origin.y == y) return;

        const int left = CheckedWindowDimension(int64_t(x) + outer.left - origin.x);
        const int top = CheckedWindowDimension(int64_t(y) + outer.top - origin.y);

        if (!SetWindowPos(hwnd, nullptr, left, top, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE)) throw WindowError("Cannot move the window");
    }
}

void SetNativeSizeLimits(GLFWwindow* window, const Window::SizeLimits& limits)
{
    GetStyle(static_cast<HWND>(GetNativeWindowHandle(window))).limits = limits;
}

bool IsNativeWindowFullscreen(GLFWwindow* window)
{
    return CallWindowApi("glfwGetWindowMonitor", &glfwGetWindowMonitor, window) != nullptr;
}

static std::span<GLFWmonitor*> GetConnectedMonitors()
{
    int count = 0;
    auto** monitors = CallWindowApi("glfwGetMonitors", &glfwGetMonitors, &count);
    return {monitors, static_cast<std::size_t>(count)};
}

std::vector<Application::Display> QueryNativeDisplays()
{
    std::vector<Application::Display> displays;
    const auto monitors = GetConnectedMonitors();

    if (monitors.empty()) return displays;

    const float scale = GetScreenCoordinateScale();
    for (auto* monitor : monitors)
    {
        Application::Display display{};
        const char* name = CallWindowApi("glfwGetMonitorName", &glfwGetMonitorName, monitor);

        if (name) display.name = name;

        const auto* mode = CallWindowApi("glfwGetVideoMode", &glfwGetVideoMode, monitor);

        if (!mode) throw WindowError("Cannot query the monitor video mode");

        int x = 0, y = 0, width = 0, height = 0;
        CallWindowApi("glfwGetMonitorPos", &glfwGetMonitorPos, monitor, &x, &y);
        display.bounds = {x / scale, y / scale, mode->width / scale, mode->height / scale};
        if (mode->refreshRate > 0) display.refresh_rate = mode->refreshRate;

        CallWindowApi("glfwGetMonitorWorkarea", &glfwGetMonitorWorkarea, monitor, &x, &y, &width, &height);
        display.work_area = {x / scale, y / scale, width / scale, height / scale};
        CallWindowApi("glfwGetMonitorContentScale", &glfwGetMonitorContentScale, monitor, &display.scale.x, &display.scale.y);
        displays.push_back(std::move(display));
    }
    return displays;
}

void SetNativeWindowFullscreen(GLFWwindow* window, std::size_t display_index, bool enabled)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    auto& placement = GetStyle(hwnd).windowed_placement;
    if (enabled)
    {
        const auto monitors = GetConnectedMonitors();

        if (display_index >= monitors.size()) throw WindowError("The selected display is disconnected");

        auto* monitor = monitors[display_index];
        const auto* mode = CallWindowApi("glfwGetVideoMode", &glfwGetVideoMode, monitor);

        if (!mode) throw WindowError("Cannot query the display mode for fullscreen");

        placement.length = sizeof(placement);

        if (!GetWindowPlacement(hwnd, &placement)) throw WindowError("Cannot save window placement");

        CallWindowApi("glfwSetWindowMonitor", &glfwSetWindowMonitor, window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
        return;
    }

    // Give GLFW a windowed client area before restoring the OS-managed normal or maximized placement.
    int width = 0, height = 0;
    CallWindowApi("glfwGetWindowSize", &glfwGetWindowSize, window, &width, &height);
    CallWindowApi("glfwSetWindowMonitor", &glfwSetWindowMonitor, window, nullptr, placement.rcNormalPosition.left, placement.rcNormalPosition.top,
                  std::max(1, width), std::max(1, height), GLFW_DONT_CARE);

    if (!SetWindowPlacement(hwnd, &placement)) throw WindowError("Cannot restore window placement");
}

bool IsNativeWindowLiveResizing(GLFWwindow* window)
{
    return GetStyle(static_cast<HWND>(GetNativeWindowHandle(window))).resizing;
}

Point GetNativeScrollDelta(double x, double y, bool& precise)
{
    // GLFW reports WM_MOUSEWHEEL and WM_MOUSEHWHEEL offsets in wheel steps, including fractional steps.
    precise = false;
    return {static_cast<float>(x), static_cast<float>(y)};
}

bool TryGetPointerEventPosition(GLFWwindow* window, double& x, double& y)
{
    const DWORD pos = GetMessagePos();
    POINT point{GET_X_LPARAM(pos), GET_Y_LPARAM(pos)};

    if (!ScreenToClient(static_cast<HWND>(GetNativeWindowHandle(window)), &point)) return false;

    x = point.x;
    y = point.y;
    return true;
}

Color GetNativeWindowBackground(GLFWwindow* window)
{
    if (GetStyle(static_cast<HWND>(GetNativeWindowHandle(window))).transparent) return MakeColor(0, 0, 0, 0);

    const COLORREF color = GetSysColor(COLOR_WINDOW);
    return MakeColor(GetRValue(color) / 255.0f, GetGValue(color) / 255.0f, GetBValue(color) / 255.0f, 1);
}

bool HandleNativeTitlebarPress(GLFWwindow*)
{
    // Windows owns caption clicks after WM_NCHITTEST, before client mouse callbacks.
    return false;
}

void ConfigureWindowStyle(GLFWwindow* window, const Window::Options& options)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    auto state =
        std::make_unique<WindowStyle>(WindowStyle{window, options.transparent, options.full_size_content,
                                                  options.decorated && !options.window_controls_visible, GetDpiForWindow(hwnd), options.size_limits});
    if (!SetWindowSubclass(hwnd, WindowProcedure, 1, reinterpret_cast<DWORD_PTR>(state.get())))
    {
        throw WindowError("Cannot install the window procedure");
    }
    state.release();
    if (options.decorated && !options.window_controls_visible)
    {
        const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        SetLastError(0);
        if (!SetWindowLongPtrW(hwnd, GWL_STYLE, style & ~(WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) && GetLastError())
        {
            throw WindowError("Cannot hide the caption controls");
        }
    }
    if (options.decorated && !options.title_visible)
    {
        // Keep the native title available to the task switcher and accessibility clients.
        WTA_OPTIONS caption{WTNCA_NODRAWCAPTION, WTNCA_NODRAWCAPTION};

        if (FAILED(SetWindowThemeAttribute(hwnd, WTA_NONCLIENT, &caption, sizeof(caption)))) throw WindowError("Cannot hide the caption text");
    }
    if (options.decorated && (options.titlebar_transparent || options.full_size_content))
    {
        const MARGINS margins{0, 0, GetSystemMetricsForDpi(SM_CYCAPTION, GetDpiForWindow(hwnd)), 0};

        if (FAILED(DwmExtendFrameIntoClientArea(hwnd, &margins))) throw WindowError("Cannot extend the window frame");
    }
    if (!options.shadow)
    {
        const DWMNCRENDERINGPOLICY policy = DWMNCRP_DISABLED;
        if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy))))
        {
            throw WindowError("Cannot disable the window shadow");
        }
    }
    if (!SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED))
    {
        throw WindowError("Cannot apply the window frame");
    }
}

void TouchObserverRelease::operator()(void*) const noexcept {}

std::unique_ptr<void, TouchObserverRelease> ObserveNativeTouchInput(GLFWwindow*)
{
    // Windows delivers WM_POINTER to the installed window subclass.
    return {};
}

void BackdropRelease::operator()(void*) const noexcept
{
    // DWM holds the backdrop as a window attribute.
}

void ApplyNativeBackdrop(GLFWwindow* window, const Window::Backdrop& backdrop, std::unique_ptr<void, BackdropRelease>&)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    auto& style = GetStyle(hwnd);
    DWM_SYSTEMBACKDROP_TYPE type = DWMSBT_MAINWINDOW;
    switch (backdrop.material)
    {
    case Window::Backdrop::Material::None:

        if (!style.backdrop) return;

        type = DWMSBT_NONE;
        break;
    case Window::Backdrop::Material::Menu:
    case Window::Backdrop::Material::Popover:
    case Window::Backdrop::Material::ToolTip:
    case Window::Backdrop::Material::Glass: type = DWMSBT_TRANSIENTWINDOW; break;
    default: break;
    }
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &type, sizeof(type))))
    {
        throw WindowError("The requested DWM backdrop is unavailable");
    }
    style.backdrop = type != DWMSBT_NONE;
}

std::vector<const char*> GetSurfaceExtensions()
{
    uint32_t count = 0;
    const char** names = glfwGetRequiredInstanceExtensions(&count);
    if (!names || !count)
    {
        (void)glfwGetError(nullptr);
        throw SurfaceError("No Vulkan Win32 surface extensions are available");
    }
    return {names, names + count};
}

void WindowSurface::Attach(VkInstance instance, GLFWwindow* window, bool transparent)
{
    if (transparent && !CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window, GLFW_TRANSPARENT_FRAMEBUFFER))
    {
        throw SurfaceError("Window composition does not support framebuffer transparency");
    }
    window_ = window;
    handle.SetDeleter({instance});
    const VkResult result = glfwCreateWindowSurface(instance, window, nullptr, handle.Put());

    if (result != VK_SUCCESS) (void)glfwGetError(nullptr);

    Check(result, "Cannot create the Win32 surface");
}

void WindowSurface::SetDrawableSize(PixelSize) {}
void WindowSurface::OnSwapchainCreated()
{
    GetStyle(static_cast<HWND>(GetNativeWindowHandle(window_))).has_drawable = true;
}
}
