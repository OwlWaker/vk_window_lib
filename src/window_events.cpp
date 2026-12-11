#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <numbers>
#include <string_view>
#include <utility>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "window.hpp"

namespace vk_window_lib
{
void WindowEvents::PublishSnapshot()
{
    const Point position = GetCursorPosition();
    const float scale = GetNativeDisplayScale(window_);
    const bool hovered = CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window_, GLFW_HOVERED) == GLFW_TRUE;
    auto& snapshot = input.PublishSnapshot();
    snapshot.position_ = position;
    snapshot.scale_ = scale;
    snapshot.hovered_ = hovered;
}

WindowEvents::WindowEvents(GLFWwindow* window, std::size_t event_queue_capacity) : window_(window), capacity_(event_queue_capacity)
{
    if (capacity_ == 0) throw ArgumentError("EventQueue capacity must be positive");
}

WindowEvents::~WindowEvents()
{
    glfwSetWindowUserPointer(window_, nullptr);
}

void WindowEvents::BindNativeCallbacks()
{
    CallWindowApi("glfwSetWindowUserPointer", &glfwSetWindowUserPointer, window_, this);
    CallWindowApi("glfwSetKeyCallback", &glfwSetKeyCallback, window_, DispatchNativeCallback<&WindowEvents::OnKey, int, int, int, int>);
    CallWindowApi("glfwSetMouseButtonCallback", &glfwSetMouseButtonCallback, window_,
                  DispatchNativeCallback<&WindowEvents::OnMouseButton, int, int, int>);
    CallWindowApi("glfwSetDropCallback", &glfwSetDropCallback, window_, DispatchNativeCallback<&WindowEvents::OnDrop, int, const char**>);
    ResetCursorBaseline();
    CallWindowApi("glfwSetCharCallback", &glfwSetCharCallback, window_, DispatchNativeCallback<&WindowEvents::OnCharacter, unsigned int>);
    CallWindowApi("glfwSetScrollCallback", &glfwSetScrollCallback, window_, DispatchNativeCallback<&WindowEvents::OnScroll, double, double>);
    CallWindowApi("glfwSetCursorEnterCallback", &glfwSetCursorEnterCallback, window_, DispatchNativeCallback<&WindowEvents::OnCursorEnter, int>);
    CallWindowApi("glfwSetWindowCloseCallback", &glfwSetWindowCloseCallback, window_, DispatchNativeCallback<&WindowEvents::RequestClose>);
    CallWindowApi("glfwSetWindowPosCallback", &glfwSetWindowPosCallback, window_, DispatchNativeCallback<&WindowEvents::OnMove, int, int>);
    CallWindowApi("glfwSetWindowSizeCallback", &glfwSetWindowSizeCallback, window_, DispatchNativeCallback<&WindowEvents::OnResize, int, int>);
    CallWindowApi("glfwSetWindowMaximizeCallback", &glfwSetWindowMaximizeCallback, window_, DispatchNativeCallback<&WindowEvents::OnMaximize, int>);
    CallWindowApi("glfwSetWindowFocusCallback", &glfwSetWindowFocusCallback, window_, DispatchNativeCallback<&WindowEvents::OnFocus, int>);
    CallWindowApi("glfwSetCursorPosCallback", &glfwSetCursorPosCallback, window_, DispatchNativeCallback<&WindowEvents::OnCursor, double, double>);
    CallWindowApi("glfwSetWindowRefreshCallback", &glfwSetWindowRefreshCallback, window_, DispatchNativeCallback<&WindowEvents::OnRefresh>);
    CallWindowApi("glfwSetFramebufferSizeCallback", &glfwSetFramebufferSizeCallback, window_,
                  DispatchNativeCallback<&WindowEvents::OnFramebufferSize, int, int>);
    CallWindowApi("glfwSetWindowIconifyCallback", &glfwSetWindowIconifyCallback, window_, DispatchNativeCallback<&WindowEvents::OnIconify, int>);
    CallWindowApi("glfwSetWindowContentScaleCallback", &glfwSetWindowContentScaleCallback, window_,
                  DispatchNativeCallback<&WindowEvents::OnContentScale, float, float>);
}

static bool CanReplaceBack(Input::Event::Type type, const Input::Event& back)
{
    if (back.type != type) return false;

    switch (type)
    {
    case Input::Event::Type::PointerMove:
    case Input::Event::Type::Resized:
    case Input::Event::Type::FramebufferResized:
    case Input::Event::Type::Moved:
    case Input::Event::Type::ContentScaleChanged: return true;
    default: return false;
    }
}

void WindowEvents::EnqueueEvent(Input::Event event)
{
    if (!events_.empty() && events_.back().type == event.type &&
        (event.type == Input::Event::Type::Refresh || event.type == Input::Event::Type::CloseRequested))
        return;

    if (!events_.empty() && CanReplaceBack(event.type, events_.back()))
    {
        events_.back() = std::move(event);
        return;
    }
    if (events_.size() >= capacity_)
    {
        // A close request must not be displaced by a burst of pointer or scroll notifications.
        if (events_.front().type == Input::Event::Type::CloseRequested)
        {
            ++dropped_;
            return;
        }
        events_.pop_front();
        ++dropped_;
    }
    events_.push_back(std::move(event));
}

bool WindowEvents::NextEvent(Input::Event& event)
{
    if (events_.empty()) return false;

    event = std::move(events_.front());
    events_.pop_front();
    return true;
}

std::size_t WindowEvents::GetDroppedEventCount() const noexcept
{
    return dropped_;
}

Size ToLogicalSize(GLFWwindow* window, int width, int height)
{
    const float scale = GetClientCoordinateScale(window);
    return {width / scale, height / scale};
}

static Point ToLogicalCursorPosition(GLFWwindow* window, double x, double y)
{
    const float scale = GetClientCoordinateScale(window);
    return {static_cast<float>(x / scale), static_cast<float>(y / scale)};
}

void WindowEvents::OnFocus(int focused)
{
    previous_cursor_.reset();

    if (focused) ResetCursorBaseline();

    if (!focused)
    {
        input.ClearPendingInput();
        while (!contacts_.empty())
        {
            OnTouch(Input::Event::Type::TouchCancelled, contacts_.back());
        }
    }

    Input::Event::Type type = Input::Event::Type::FocusLost;

    if (focused) type = Input::Event::Type::FocusGained;

    EnqueueEvent({.type = type});
}

void WindowEvents::OnCursor(double x, double y)
{
    if (previous_cursor_)
    {
        input.RecordMotion(ToLogicalCursorPosition(window_, x - (*previous_cursor_)[0], y - (*previous_cursor_)[1]));
    }
    previous_cursor_ = std::array{x, y};
    EnqueueEvent({.type = Input::Event::Type::PointerMove, .position = ToLogicalCursorPosition(window_, x, y)});
}

void WindowEvents::OnContentScale(float x, float y)
{
    previous_cursor_.reset();
    EnqueueEvent({.type = Input::Event::Type::ContentScaleChanged, .content_scale = {x, y}});
    EnqueueEvent({.type = Input::Event::Type::Refresh});
}

void WindowEvents::OnFramebufferSize(int width, int height)
{
    EnqueueEvent({.type = Input::Event::Type::FramebufferResized, .pixel_size = {width, height}});

    if (!event_error_) MaybeInvokeLiveResizeCallback();
}

void WindowEvents::OnRefresh()
{
    EnqueueEvent({.type = Input::Event::Type::Refresh});
}

void WindowEvents::OnCursorEnter(int entered)
{
    if (GetCursorMode() != Input::CursorMode::Locked) previous_cursor_.reset();

    Input::Event::Type type = Input::Event::Type::PointerLeave;
    if (entered) type = Input::Event::Type::PointerEnter;

    EnqueueEvent({.type = type});
}

void WindowEvents::OnMove(int x, int y)
{
    const float scale = GetScreenCoordinateScale();
    EnqueueEvent({.type = Input::Event::Type::Moved, .window_position = {x / scale, y / scale}});
}

void WindowEvents::OnResize(int width, int height)
{
    EnqueueEvent({.type = Input::Event::Type::Resized, .size = ToLogicalSize(window_, width, height)});
}

void WindowEvents::OnMaximize(int maximized)
{
    Input::Event::Type type = Input::Event::Type::Unmaximized;
    if (maximized) type = Input::Event::Type::Maximized;

    EnqueueEvent({.type = type});
}

void WindowEvents::OnIconify(int iconified)
{
    Input::Event::Type type = Input::Event::Type::Restored;

    if (iconified) type = Input::Event::Type::Minimized;

    EnqueueEvent({.type = type});
}

void WindowEvents::OnDrop(int count, const char** paths)
{
    Input::Event event{.type = Input::Event::Type::FilesDropped, .position = GetCursorPosition()};
    event.paths.assign(paths, paths + count);
    EnqueueEvent(std::move(event));
}

void WindowEvents::OnTouch(Input::Event::Type type, Input::TouchPoint point) noexcept
{
    const EventDispatchScope dispatch;
    try
    {
        auto contact = std::ranges::find_if(
            contacts_, [point](const auto& candidate) { return candidate.surface == point.surface && candidate.id == point.id; });
        if (type == Input::Event::Type::TouchBegan)
        {
            if (contact != contacts_.end()) return;

            contacts_.push_back(point);
        }
        else
        {
            if (contact == contacts_.end()) return;

            if (type == Input::Event::Type::TouchCancelled) point = *contact;

            if (type == Input::Event::Type::TouchMoved)
            {
                const Point previous = contact->position;
                *contact = point;
                EnqueueEvent({.type = type, .touch = point});
                if (point.surface == Input::TouchSurface::Screen)
                {
                    const Input::TouchPoint* other = nullptr;
                    for (const auto& candidate : contacts_)
                    {
                        if (candidate.surface != point.surface || candidate.id == point.id) continue;
                        if (other) return;
                        other = &candidate;
                    }
                    if (other) RecordTwoFingerGestures(previous, point.position, other->position);
                }
                return;
            }
            contacts_.erase(contact);
        }
        EnqueueEvent({.type = type, .touch = point});
    }
    catch (...)
    {
        DeferError(std::current_exception());
    }
}

void WindowEvents::RecordTwoFingerGestures(Point previous, Point current, Point other)
{
    const double ax = double(previous.x) - other.x, ay = double(previous.y) - other.y;
    const double bx = double(current.x) - other.x, by = double(current.y) - other.y;
    const double before = std::hypot(ax, ay), after = std::hypot(bx, by);

    if (before == 0 || after == 0) return;

    const Point center{(current.x + other.x) * 0.5f, (current.y + other.y) * 0.5f};
    const float zoom = static_cast<float>(after / before - 1);
    const float rotation = static_cast<float>(std::atan2(ay * bx - ax * by, ax * bx + ay * by) * 180 / std::numbers::pi);

    if (zoom != 0) EnqueueEvent({.type = Input::Event::Type::Magnify, .position = center, .gesture_delta = zoom});

    if (rotation != 0) EnqueueEvent({.type = Input::Event::Type::Rotate, .position = center, .gesture_delta = rotation});
}

void WindowEvents::OnPreciseScroll(Point delta) noexcept
{
    const EventDispatchScope dispatch;
    try
    {
        input.RecordScroll(delta, true);
        EnqueueEvent({.type = Input::Event::Type::Scroll, .position = GetCursorPosition(), .scroll = delta, .precise = true});
    }
    catch (...)
    {
        DeferError(std::current_exception());
    }
}

void WindowEvents::OnGesture(Input::Event::Type type, float delta) noexcept
{
    const EventDispatchScope dispatch;
    try
    {
        EnqueueEvent({.type = type, .position = GetCursorPosition(), .gesture_delta = delta});
    }
    catch (...)
    {
        DeferError(std::current_exception());
    }
}

void WindowEvents::CursorRelease::operator()(GLFWcursor* cursor) const noexcept
{
    glfwDestroyCursor(cursor);
}

void WindowEvents::SetCursorShape(Input::CursorShape shape)
{
    constexpr std::array shapes{GLFW_ARROW_CURSOR,      GLFW_IBEAM_CURSOR,      GLFW_CROSSHAIR_CURSOR,   GLFW_POINTING_HAND_CURSOR,
                                GLFW_RESIZE_EW_CURSOR,  GLFW_RESIZE_NS_CURSOR,  GLFW_RESIZE_NWSE_CURSOR, GLFW_RESIZE_NESW_CURSOR,
                                GLFW_RESIZE_ALL_CURSOR, GLFW_NOT_ALLOWED_CURSOR};
    const auto index = static_cast<std::size_t>(shape);

    if (index >= shapes.size()) throw ArgumentError("Invalid cursor shape");

    std::unique_ptr<GLFWcursor, CursorRelease> cursor(CallWindowApi("glfwCreateStandardCursor", &glfwCreateStandardCursor, shapes[index]));

    if (!cursor) throw WindowError("Cannot create the requested cursor");

    CallWindowApi("glfwSetCursor", &glfwSetCursor, window_, cursor.get());
    cursor_ = std::move(cursor);
}

void WindowEvents::ResetCursorBaseline()
{
    std::array<double, 2> position{};
    CallWindowApi("glfwGetCursorPos", &glfwGetCursorPos, window_, &position[0], &position[1]);
    previous_cursor_ = position;
}

void WindowEvents::SetCursorMode(Input::CursorMode mode)
{
    constexpr std::array modes{GLFW_CURSOR_NORMAL, GLFW_CURSOR_HIDDEN, GLFW_CURSOR_DISABLED};
    const auto index = static_cast<std::size_t>(mode);

    if (index >= modes.size()) throw ArgumentError("Invalid cursor mode");

    if (GetCursorMode() == mode) return;

    CallWindowApi("glfwSetInputMode", &glfwSetInputMode, window_, GLFW_CURSOR, modes[index]);
    ResetCursorBaseline();
    if (CallWindowApi("glfwRawMouseMotionSupported", &glfwRawMouseMotionSupported))
    {
        CallWindowApi("glfwSetInputMode", &glfwSetInputMode, window_, GLFW_RAW_MOUSE_MOTION, mode == Input::CursorMode::Locked);
    }
}

Input::CursorMode WindowEvents::GetCursorMode() const
{
    switch (CallWindowApi("glfwGetInputMode", &glfwGetInputMode, window_, GLFW_CURSOR))
    {
    case GLFW_CURSOR_NORMAL: return Input::CursorMode::Normal;
    case GLFW_CURSOR_HIDDEN: return Input::CursorMode::Hidden;
    case GLFW_CURSOR_DISABLED: return Input::CursorMode::Locked;
    default: throw StateError("Unsupported native cursor mode");
    }
}

Point WindowEvents::GetEventPosition() const
{
    double x = 0, y = 0;

    if (!TryGetPointerEventPosition(window_, x, y)) return GetCursorPosition();

    return ToLogicalCursorPosition(window_, x, y);
}

Point WindowEvents::GetCursorPosition() const
{
    double x = 0, y = 0;
    CallWindowApi("glfwGetCursorPos", &glfwGetCursorPos, window_, &x, &y);
    return ToLogicalCursorPosition(window_, x, y);
}

void WindowEvents::RequestClose()
{
    EnqueueEvent({.type = Input::Event::Type::CloseRequested});
    // AppKit can deliver Quit inside glfwWaitEvents without returning a window event to wake that wait.
    Application::Wake();
}

void WindowEvents::DeferError(std::exception_ptr error) noexcept
{
    if (!event_error_) event_error_ = std::move(error);
}

std::exception_ptr WindowEvents::TakeEventError() noexcept
{
    return std::exchange(event_error_, {});
}

void WindowEvents::SetTitlebarRegion(Rect region) noexcept
{
    titlebar_region_ = region;
}

Rect WindowEvents::GetTitlebarRegion() const noexcept
{
    return titlebar_region_;
}

void WindowEvents::SetLiveResizeCallback(std::function<void()> callback)
{
    if (callback) live_resize_callback_ = std::make_shared<std::function<void()>>(std::move(callback));

    else live_resize_callback_.reset();
}

void WindowEvents::MaybeInvokeLiveResizeCallback()
{
    if (!live_resize_callback_ || invoking_live_resize_ || !IsNativeWindowLiveResizing(window_)) return;

    // Keep the running callable alive when it replaces or clears its registration.
    const auto callback = live_resize_callback_;
    invoking_live_resize_ = true;
    try
    {
        (*callback)();
    }
    catch (...)
    {
        invoking_live_resize_ = false;
        throw;
    }
    invoking_live_resize_ = false;
}

void WindowEvents::HandleLeftButtonPress(Point position)
{
    if (!titlebar_region_.Contains(position)) return;

    if (HandleNativeTitlebarPress(window_)) input.RecordMouseButton(Input::MouseButton::Left, false, true);
}
}
