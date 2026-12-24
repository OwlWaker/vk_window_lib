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
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "platform/window.hpp"
#include "platform/windows/native.hpp"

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
    bool extend_frame;
    UINT dpi;
    Window::SizeLimits limits;
    COLORREF background = 0;
    bool resizing = false;
    bool backdrop = false;
    bool has_drawable = false;
    WINDOWPLACEMENT windowed_placement{};
};

// COLOR_WINDOW tracks the system palette, which can stay white in dark app mode.
// Preserve the user's actual palette in high contrast and on lookup failure.
void UpdateAppearance(HWND hwnd, WindowStyle& style)
{
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    DWORD light = 1;
    DWORD bytes = sizeof(light);
    const BOOL dark = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) && !(contrast.dwFlags & HCF_HIGHCONTRASTON) &&
                      RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
                                   RRF_RT_REG_DWORD, nullptr, &light, &bytes) == ERROR_SUCCESS &&
                      light == 0;
    style.background = dark ? RGB(32, 32, 32) : GetSysColor(COLOR_WINDOW);
    // Older DWM versions can decline the title bar preference.
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
}

HRESULT UpdateFrameMargins(HWND hwnd, const WindowStyle& style)
{
    if (!style.extend_frame) return S_OK;
    const MARGINS margins{0, 0, GetSystemMetricsForDpi(SM_CYCAPTION, style.dpi), 0};
    return DwmExtendFrameIntoClientArea(hwnd, &margins);
}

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
    const Window::SizeLimits::Extent minimum = style.limits.minimum.value_or(Window::SizeLimits::Extent{1, 1});
    info.ptMinTrackSize.x = TrackSize(minimum.width, style.dpi, width);
    info.ptMinTrackSize.y = TrackSize(minimum.height, style.dpi, height);
    if (style.limits.maximum)
    {
        info.ptMaxTrackSize.x = TrackSize(style.limits.maximum->width, style.dpi, width);
        info.ptMaxTrackSize.y = TrackSize(style.limits.maximum->height, style.dpi, height);
    }
}

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data)
{
    WindowStyle& style = *reinterpret_cast<WindowStyle*>(data);
    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(hwnd, WindowProcedure, id);
        delete &style;
        return DefSubclassProc(hwnd, message, wparam, lparam);
    }
    if (message == WM_POINTERDOWN || message == WM_POINTERUPDATE || message == WM_POINTERUP || message == WM_POINTERCAPTURECHANGED)
    {
        HandleTouchMessage(hwnd, style.window, style.dpi, message, wparam);
    }
    if (message == WM_DPICHANGED)
    {
        style.dpi = HIWORD(wparam);
        UpdateFrameMargins(hwnd, style);
    }
    if (message == WM_THEMECHANGED || message == WM_SYSCOLORCHANGE || message == WM_SETTINGCHANGE || message == WM_DWMCOMPOSITIONCHANGED)
    {
        UpdateAppearance(hwnd, style);
        UpdateFrameMargins(hwnd, style);
        // WM_PAINT goes through GLFW's refresh callback, including for event-driven apps.
        InvalidateRect(hwnd, nullptr, !style.has_drawable);
    }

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
        RECT& bounds = reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam)->rgrc[0];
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
        WindowEvents* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(style.window));
        const float scale = static_cast<float>(dpi) / 96.0f;

        if (events && events->GetTitlebarRegion().Contains({point.x / scale, point.y / scale})) return HTCAPTION;

        return hit;
    }
    if (message == WM_ERASEBKGND && !style.transparent && !style.has_drawable)
    {
        RECT client{};
        GetClientRect(hwnd, &client);
        const HDC dc = reinterpret_cast<HDC>(wparam);
        const COLORREF previous = SetDCBrushColor(dc, style.background);
        FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetDCBrushColor(dc, previous);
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
    GLFWmonitor* monitor = CallWindowApi("glfwGetPrimaryMonitor", &glfwGetPrimaryMonitor);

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
    GLFWmonitor** monitors = CallWindowApi("glfwGetMonitors", &glfwGetMonitors, &count);
    return {monitors, static_cast<std::size_t>(count)};
}

std::vector<Application::Display> QueryNativeDisplays()
{
    std::vector<Application::Display> displays;
    const std::span<GLFWmonitor*> monitors = GetConnectedMonitors();

    if (monitors.empty()) return displays;

    const float scale = GetScreenCoordinateScale();
    for (GLFWmonitor* monitor : monitors)
    {
        Application::Display display{};
        const char* name = CallWindowApi("glfwGetMonitorName", &glfwGetMonitorName, monitor);

        if (name) display.name = name;

        const GLFWvidmode* mode = CallWindowApi("glfwGetVideoMode", &glfwGetVideoMode, monitor);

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
    WINDOWPLACEMENT& placement = GetStyle(hwnd).windowed_placement;
    if (enabled)
    {
        const std::span<GLFWmonitor*> monitors = GetConnectedMonitors();

        if (display_index >= monitors.size()) throw WindowError("The selected display is disconnected");

        GLFWmonitor* monitor = monitors[display_index];
        const GLFWvidmode* mode = CallWindowApi("glfwGetVideoMode", &glfwGetVideoMode, monitor);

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

Color GetNativeWindowBackground(GLFWwindow* window)
{
    const WindowStyle& style = GetStyle(static_cast<HWND>(GetNativeWindowHandle(window)));
    if (style.transparent) return MakeColor(0, 0, 0, 0);

    const COLORREF color = style.background;
    return MakeColor(GetRValue(color) / 255.0f, GetGValue(color) / 255.0f, GetBValue(color) / 255.0f, 1);
}

void ConfigureWindowStyle(GLFWwindow* window, const Window::Options& options)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    std::unique_ptr<WindowStyle> state = std::make_unique<WindowStyle>(
        WindowStyle{window, options.transparent, options.full_size_content, options.decorated && !options.window_controls_visible,
                    options.decorated && (options.titlebar_transparent || options.full_size_content), GetDpiForWindow(hwnd), options.size_limits});
    UpdateAppearance(hwnd, *state);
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
    if (FAILED(UpdateFrameMargins(hwnd, GetStyle(hwnd)))) throw WindowError("Cannot extend the window frame");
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

void BackdropRelease::operator()(void*) const noexcept
{
    // DWM holds the backdrop as a window attribute.
}

struct NativeBackdrop
{
    Window::BackdropSupport::Effect effect;
    DWM_SYSTEMBACKDROP_TYPE type;
};

static NativeBackdrop GetNativeBackdrop(Window::Backdrop::Material material)
{
    using Material = Window::Backdrop::Material;
    using Effect = Window::BackdropSupport::Effect;
    switch (material)
    {
    case Material::None: return {Effect::None, DWMSBT_NONE};
    case Material::Mica: return {Effect::Mica, DWMSBT_MAINWINDOW};
    case Material::MicaAlt: return {Effect::MicaAlt, DWMSBT_TABBEDWINDOW};
    case Material::Acrylic: return {Effect::Acrylic, DWMSBT_TRANSIENTWINDOW};
    default: throw ArgumentError("Invalid Windows backdrop material");
    }
}

Window::BackdropSupport GetNativeBackdropSupport(Window::Backdrop::Material material)
{
    return {.effect = GetNativeBackdrop(material).effect};
}

void ApplyNativeBackdrop(GLFWwindow* window, const Window::Backdrop& backdrop, std::unique_ptr<void, BackdropRelease>&)
{
    HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));
    WindowStyle& style = GetStyle(hwnd);
    const DWM_SYSTEMBACKDROP_TYPE type = GetNativeBackdrop(backdrop.material).type;
    if (type == DWMSBT_NONE && !style.backdrop) return;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &type, sizeof(type))))
    {
        throw WindowError("The requested DWM backdrop is unavailable");
    }
    style.backdrop = type != DWMSBT_NONE;
}

void MarkWindowDrawable(GLFWwindow* window)
{
    GetStyle(static_cast<HWND>(GetNativeWindowHandle(window))).has_drawable = true;
}
}
