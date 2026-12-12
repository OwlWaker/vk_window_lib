#include <windows.h>
#include <windowsx.h>

#include "input.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "platform/windows/native.hpp"

namespace vk_window_lib
{
bool IsNativeMouseButtonSupported(Input::MouseButton button) noexcept
{
    return button <= Input::MouseButton::Button5;
}

void HandleTouchMessage(HWND hwnd, GLFWwindow* window, UINT dpi, UINT message, WPARAM wparam)
{
    WindowEvents* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(window));

    if (!events) return;

    const UINT32 id = GET_POINTERID_WPARAM(wparam);
    Input::TouchPoint point{.id = id};
    if (message == WM_POINTERCAPTURECHANGED)
    {
        POINTER_INPUT_TYPE type{};
        if (GetPointerType(id, &type))
        {
            if (type == PT_TOUCHPAD) point.surface = Input::TouchSurface::Trackpad;
            else if (type != PT_TOUCH) return;
        }
        else
        {
            // The pointer may already have been retired. Win32 IDs are unique across devices.
            events->OnTouch(Input::Event::Type::TouchCancelled, {id, Input::TouchSurface::Trackpad, {}});
        }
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

    const float scale = static_cast<float>(dpi) / 96;
    point.position = {position.x / scale, position.y / scale};
    Input::Event::Type type = Input::Event::Type::TouchMoved;

    if (message == WM_POINTERDOWN) type = Input::Event::Type::TouchBegan;

    else if (message == WM_POINTERUP) type = Input::Event::Type::TouchEnded;

    events->OnTouch(type, point);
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

bool HandleNativeTitlebarPress(GLFWwindow*)
{
    // Windows owns caption clicks after WM_NCHITTEST, before client mouse callbacks.
    return false;
}
}
