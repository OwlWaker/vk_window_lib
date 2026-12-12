#include <algorithm>
#include <cmath>
#include <limits>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <vk_window_lib/errors.hpp>

#include "platform/window.hpp"
#include "window.hpp"

namespace vk_window_lib
{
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
    const std::vector<Application::Display> displays = QueryNativeDisplays();

    if (displays.empty()) throw WindowError("No display is connected");

    const Point position = GetPosition();
    int width = 0, height = 0;
    impl_->GetContentSize(width, height);
    const double scale = GetScreenCoordinateScale();
    const double right = position.x + width / scale, bottom = position.y + height / scale;
    double best_area = 0;
    std::size_t best = 0;
    for (std::size_t i = 0; i < displays.size(); ++i)
    {
        const Rect bounds = displays[i].bounds;
        const double w = std::min(right, double(bounds.x) + bounds.w) - std::max(position.x, bounds.x);
        const double h = std::min(bottom, double(bounds.y) + bounds.h) - std::max(position.y, bounds.y);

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
    const std::vector<Application::Display> displays = QueryNativeDisplays();

    if (index >= displays.size()) throw ArgumentError("Invalid display index");

    const Rect area = displays[index].work_area;
    const double scale = GetScreenCoordinateScale();
    const bool maximized = IsMaximized();

    if (maximized || IsMinimized()) Restore();

    // The client size in native coordinates may change while moving between monitors with different scales.
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        int w = 0, h = 0;
        impl_->GetContentSize(w, h);
        const double left = std::round((double(area.x) + area.w * 0.5) * scale - w * 0.5);
        const double top = std::round((double(area.y) + area.h * 0.5) * scale - h * 0.5);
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
}
