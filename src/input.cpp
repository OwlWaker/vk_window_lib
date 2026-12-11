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
bool Input::NextEvent(Input::Event& event)
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->events.NextEvent(event);
}

std::optional<Input::Event> Input::NextEvent()
{
    Input::Event event;

    if (!NextEvent(event)) return std::nullopt;

    return event;
}

const Input::Snapshot& Input::GetSnapshot() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->events.input.GetSnapshot();
}

Point Input::QueryMousePositionNow() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->events.GetCursorPosition();
}

void Input::SetCursorShape(CursorShape shape)
{
    window_.impl_->runtime.RequireMainThread();
    window_.impl_->events.SetCursorShape(shape);
}

void Input::SetCursorMode(CursorMode mode)
{
    window_.impl_->runtime.RequireMainThread();
    window_.impl_->events.SetCursorMode(mode);
}

Input::CursorMode Input::GetCursorMode() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->events.GetCursorMode();
}

bool Input::IsRawMouseMotionSupported() const
{
    window_.impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwRawMouseMotionSupported", &glfwRawMouseMotionSupported) == GLFW_TRUE;
}

bool Input::IsMouseButtonSupported(MouseButton button) const
{
    window_.impl_->runtime.RequireMainThread();
    if (button < MouseButton::Left || button >= MouseButton::Count) throw ArgumentError("Invalid mouse button");
    return IsNativeMouseButtonSupported(button);
}

bool Input::IsTrackpadInputSupported() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->touch_observer_ != nullptr;
}

bool Input::QueryHoveredNow() const
{
    window_.impl_->runtime.RequireMainThread();
    return CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window_.impl_->window.get(), GLFW_HOVERED);
}

std::size_t Input::GetDroppedEventCount() const noexcept
{
    return window_.impl_->events.GetDroppedEventCount();
}

static void ApplyButtonEdges(ButtonState& state, bool press, bool release)
{
    if (press)
    {
        state.down = true;
        state.pressed = true;
    }
    if (release && state.down)
    {
        state.down = false;
        state.released = true;
    }
}

template <std::size_t N> static void ClearButtonEdges(std::array<ButtonState, N>& states)
{
    for (auto& state : states)
    {
        state.pressed = false;
        state.released = false;
    }
}

template <class States, class Enum> static decltype(auto) GetCheckedInputState(States& states, Enum value)
{
    const auto index = static_cast<std::size_t>(value);

    if (index >= states.size()) throw ArgumentError("Invalid input identifier");

    return states[index];
}

void InputState::RecordKey(Input::Key key, bool press, bool release)
{
    ApplyButtonEdges(GetCheckedInputState(pending_.keys, key), press, release);
}

void InputState::RecordMouseButton(Input::MouseButton button, bool press, bool release)
{
    ApplyButtonEdges(GetCheckedInputState(pending_.buttons, button), press, release);
}

void InputState::RecordText(char32_t codepoint)
{
    // Append each encoded scalar as one unit so a failed allocation cannot publish a partial sequence.
    char bytes[4];
    std::size_t length;
    if (codepoint <= 0x7f)
    {
        bytes[0] = static_cast<char>(codepoint);
        length = 1;
    }
    else if (codepoint <= 0x7ff)
    {
        bytes[0] = static_cast<char>(0xc0 | (codepoint >> 6));
        bytes[1] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 2;
    }
    else if (codepoint <= 0xffff)
    {
        bytes[0] = static_cast<char>(0xe0 | (codepoint >> 12));
        bytes[1] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        bytes[2] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 3;
    }
    else
    {
        bytes[0] = static_cast<char>(0xf0 | (codepoint >> 18));
        bytes[1] = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
        bytes[2] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        bytes[3] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 4;
    }
    pending_.text.append(bytes, length);
}

void InputState::RecordScroll(Point delta, bool precise)
{
    if (precise)
    {
        pending_.scroll.precise_points.x += delta.x;
        pending_.scroll.precise_points.y += delta.y;
    }
    else
    {
        pending_.scroll.wheel_steps.x += delta.x;
        pending_.scroll.wheel_steps.y += delta.y;
    }
}

void InputState::RecordMotion(Point delta)
{
    pending_.motion = pending_.motion + delta;
}

Input::Snapshot& InputState::PublishSnapshot()
{
    current_.keys = pending_.keys;
    current_.buttons = pending_.buttons;
    current_.scroll = pending_.scroll;
    current_.motion = std::exchange(pending_.motion, {});
    // Swaps the pending and published strings to reuse both storage buffers.
    current_.text.swap(pending_.text);
    ClearButtonEdges(pending_.keys);
    ClearButtonEdges(pending_.buttons);
    pending_.scroll = {};
    pending_.text.clear();
    return current_;
}

void InputState::ClearPendingInput()
{
    pending_.keys = {};
    pending_.buttons = {};
    pending_.motion = {};
    pending_.scroll = {};
    pending_.text.clear();
}

ButtonState Input::Snapshot::GetState(Key key) const
{
    return GetCheckedInputState(keys, key);
}

ButtonState Input::Snapshot::GetState(MouseButton button) const
{
    return GetCheckedInputState(buttons, button);
}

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

// Maps the public physical key identifiers to GLFW's US-layout key tokens.
constexpr std::array kKeyBindings{std::pair{Input::Key::Escape, GLFW_KEY_ESCAPE},
                                  std::pair{Input::Key::Space, GLFW_KEY_SPACE},
                                  std::pair{Input::Key::Enter, GLFW_KEY_ENTER},
                                  std::pair{Input::Key::Left, GLFW_KEY_LEFT},
                                  std::pair{Input::Key::Right, GLFW_KEY_RIGHT},
                                  std::pair{Input::Key::Up, GLFW_KEY_UP},
                                  std::pair{Input::Key::Down, GLFW_KEY_DOWN},
                                  std::pair{Input::Key::A, GLFW_KEY_A},
                                  std::pair{Input::Key::D, GLFW_KEY_D},
                                  std::pair{Input::Key::S, GLFW_KEY_S},
                                  std::pair{Input::Key::W, GLFW_KEY_W},
                                  std::pair{Input::Key::B, GLFW_KEY_B},
                                  std::pair{Input::Key::C, GLFW_KEY_C},
                                  std::pair{Input::Key::E, GLFW_KEY_E},
                                  std::pair{Input::Key::F, GLFW_KEY_F},
                                  std::pair{Input::Key::G, GLFW_KEY_G},
                                  std::pair{Input::Key::H, GLFW_KEY_H},
                                  std::pair{Input::Key::I, GLFW_KEY_I},
                                  std::pair{Input::Key::J, GLFW_KEY_J},
                                  std::pair{Input::Key::K, GLFW_KEY_K},
                                  std::pair{Input::Key::L, GLFW_KEY_L},
                                  std::pair{Input::Key::M, GLFW_KEY_M},
                                  std::pair{Input::Key::N, GLFW_KEY_N},
                                  std::pair{Input::Key::O, GLFW_KEY_O},
                                  std::pair{Input::Key::P, GLFW_KEY_P},
                                  std::pair{Input::Key::Q, GLFW_KEY_Q},
                                  std::pair{Input::Key::R, GLFW_KEY_R},
                                  std::pair{Input::Key::T, GLFW_KEY_T},
                                  std::pair{Input::Key::U, GLFW_KEY_U},
                                  std::pair{Input::Key::V, GLFW_KEY_V},
                                  std::pair{Input::Key::X, GLFW_KEY_X},
                                  std::pair{Input::Key::Y, GLFW_KEY_Y},
                                  std::pair{Input::Key::Z, GLFW_KEY_Z},
                                  std::pair{Input::Key::Zero, GLFW_KEY_0},
                                  std::pair{Input::Key::One, GLFW_KEY_1},
                                  std::pair{Input::Key::Two, GLFW_KEY_2},
                                  std::pair{Input::Key::Three, GLFW_KEY_3},
                                  std::pair{Input::Key::Four, GLFW_KEY_4},
                                  std::pair{Input::Key::Five, GLFW_KEY_5},
                                  std::pair{Input::Key::Six, GLFW_KEY_6},
                                  std::pair{Input::Key::Seven, GLFW_KEY_7},
                                  std::pair{Input::Key::Eight, GLFW_KEY_8},
                                  std::pair{Input::Key::Nine, GLFW_KEY_9},
                                  std::pair{Input::Key::Tab, GLFW_KEY_TAB},
                                  std::pair{Input::Key::Backspace, GLFW_KEY_BACKSPACE},
                                  std::pair{Input::Key::Insert, GLFW_KEY_INSERT},
                                  std::pair{Input::Key::Delete, GLFW_KEY_DELETE},
                                  std::pair{Input::Key::Home, GLFW_KEY_HOME},
                                  std::pair{Input::Key::End, GLFW_KEY_END},
                                  std::pair{Input::Key::PageUp, GLFW_KEY_PAGE_UP},
                                  std::pair{Input::Key::PageDown, GLFW_KEY_PAGE_DOWN},
                                  std::pair{Input::Key::LeftShift, GLFW_KEY_LEFT_SHIFT},
                                  std::pair{Input::Key::RightShift, GLFW_KEY_RIGHT_SHIFT},
                                  std::pair{Input::Key::LeftControl, GLFW_KEY_LEFT_CONTROL},
                                  std::pair{Input::Key::RightControl, GLFW_KEY_RIGHT_CONTROL},
                                  std::pair{Input::Key::LeftAlt, GLFW_KEY_LEFT_ALT},
                                  std::pair{Input::Key::RightAlt, GLFW_KEY_RIGHT_ALT},
                                  std::pair{Input::Key::LeftSuper, GLFW_KEY_LEFT_SUPER},
                                  std::pair{Input::Key::RightSuper, GLFW_KEY_RIGHT_SUPER},
                                  std::pair{Input::Key::F1, GLFW_KEY_F1},
                                  std::pair{Input::Key::F2, GLFW_KEY_F2},
                                  std::pair{Input::Key::F3, GLFW_KEY_F3},
                                  std::pair{Input::Key::F4, GLFW_KEY_F4},
                                  std::pair{Input::Key::F5, GLFW_KEY_F5},
                                  std::pair{Input::Key::F6, GLFW_KEY_F6},
                                  std::pair{Input::Key::F7, GLFW_KEY_F7},
                                  std::pair{Input::Key::F8, GLFW_KEY_F8},
                                  std::pair{Input::Key::F9, GLFW_KEY_F9},
                                  std::pair{Input::Key::F10, GLFW_KEY_F10},
                                  std::pair{Input::Key::F11, GLFW_KEY_F11},
                                  std::pair{Input::Key::F12, GLFW_KEY_F12},
                                  std::pair{Input::Key::Apostrophe, GLFW_KEY_APOSTROPHE},
                                  std::pair{Input::Key::Comma, GLFW_KEY_COMMA},
                                  std::pair{Input::Key::Minus, GLFW_KEY_MINUS},
                                  std::pair{Input::Key::Period, GLFW_KEY_PERIOD},
                                  std::pair{Input::Key::Slash, GLFW_KEY_SLASH},
                                  std::pair{Input::Key::Semicolon, GLFW_KEY_SEMICOLON},
                                  std::pair{Input::Key::Equal, GLFW_KEY_EQUAL},
                                  std::pair{Input::Key::LeftBracket, GLFW_KEY_LEFT_BRACKET},
                                  std::pair{Input::Key::Backslash, GLFW_KEY_BACKSLASH},
                                  std::pair{Input::Key::RightBracket, GLFW_KEY_RIGHT_BRACKET},
                                  std::pair{Input::Key::Grave, GLFW_KEY_GRAVE_ACCENT},
                                  std::pair{Input::Key::CapsLock, GLFW_KEY_CAPS_LOCK},
                                  std::pair{Input::Key::ScrollLock, GLFW_KEY_SCROLL_LOCK},
                                  std::pair{Input::Key::NumLock, GLFW_KEY_NUM_LOCK},
                                  std::pair{Input::Key::PrintScreen, GLFW_KEY_PRINT_SCREEN},
                                  std::pair{Input::Key::Pause, GLFW_KEY_PAUSE},
                                  std::pair{Input::Key::Menu, GLFW_KEY_MENU},
                                  std::pair{Input::Key::Keypad0, GLFW_KEY_KP_0},
                                  std::pair{Input::Key::Keypad1, GLFW_KEY_KP_1},
                                  std::pair{Input::Key::Keypad2, GLFW_KEY_KP_2},
                                  std::pair{Input::Key::Keypad3, GLFW_KEY_KP_3},
                                  std::pair{Input::Key::Keypad4, GLFW_KEY_KP_4},
                                  std::pair{Input::Key::Keypad5, GLFW_KEY_KP_5},
                                  std::pair{Input::Key::Keypad6, GLFW_KEY_KP_6},
                                  std::pair{Input::Key::Keypad7, GLFW_KEY_KP_7},
                                  std::pair{Input::Key::Keypad8, GLFW_KEY_KP_8},
                                  std::pair{Input::Key::Keypad9, GLFW_KEY_KP_9},
                                  std::pair{Input::Key::KeypadDecimal, GLFW_KEY_KP_DECIMAL},
                                  std::pair{Input::Key::KeypadDivide, GLFW_KEY_KP_DIVIDE},
                                  std::pair{Input::Key::KeypadMultiply, GLFW_KEY_KP_MULTIPLY},
                                  std::pair{Input::Key::KeypadSubtract, GLFW_KEY_KP_SUBTRACT},
                                  std::pair{Input::Key::KeypadAdd, GLFW_KEY_KP_ADD},
                                  std::pair{Input::Key::KeypadEnter, GLFW_KEY_KP_ENTER},
                                  std::pair{Input::Key::KeypadEqual, GLFW_KEY_KP_EQUAL}};
constexpr std::array kButtonBindings{
    std::pair{Input::MouseButton::Left, GLFW_MOUSE_BUTTON_LEFT},     std::pair{Input::MouseButton::Right, GLFW_MOUSE_BUTTON_RIGHT},
    std::pair{Input::MouseButton::Middle, GLFW_MOUSE_BUTTON_MIDDLE}, std::pair{Input::MouseButton::Button4, GLFW_MOUSE_BUTTON_4},
    std::pair{Input::MouseButton::Button5, GLFW_MOUSE_BUTTON_5},     std::pair{Input::MouseButton::Button6, GLFW_MOUSE_BUTTON_6},
    std::pair{Input::MouseButton::Button7, GLFW_MOUSE_BUTTON_7},     std::pair{Input::MouseButton::Button8, GLFW_MOUSE_BUTTON_8}};

// Checks at compile time that the mapping covers every public enum value and that logical entries and native codes are each unique.
template <class Enum, size_t N> constexpr bool HasCompleteInputBindings(const std::array<std::pair<Enum, int>, N>& bindings)
{
    if constexpr (N != static_cast<size_t>(Enum::Count)) return false;

    std::array<bool, static_cast<size_t>(Enum::Count)> seen{};
    for (size_t i = 0; i < N; ++i)
    {
        const auto index = static_cast<size_t>(bindings[i].first);

        if (index >= seen.size() || seen[index]) return false;

        seen[index] = true;
        for (size_t j = 0; j < i; ++j)
        {
            if (bindings[j].second == bindings[i].second) return false;
        }
    }
    return true;
}
static_assert(HasCompleteInputBindings(kKeyBindings));
static_assert(HasCompleteInputBindings(kButtonBindings));

static void SetEventModifiers(Input::Event& event, int mods)
{
    event.shift = (mods & GLFW_MOD_SHIFT) != 0;
    event.control = (mods & GLFW_MOD_CONTROL) != 0;
    event.alt = (mods & GLFW_MOD_ALT) != 0;
    event.super = (mods & GLFW_MOD_SUPER) != 0;
}

void WindowEvents::OnKey(int key, int, int action, int mods)
{
    for (const auto& [identifier, native_code] : kKeyBindings)
    {
        if (native_code != key) continue;

        input.RecordKey(identifier, action == GLFW_PRESS, action == GLFW_RELEASE);

        Input::Event::Type type = Input::Event::Type::KeyPress;

        if (action == GLFW_RELEASE) type = Input::Event::Type::KeyRelease;

        Input::Event event{.type = type, .position = GetCursorPosition(), .key = identifier, .repeat = action == GLFW_REPEAT};
        SetEventModifiers(event, mods);
        EnqueueEvent(event);
        return;
    }
}

void WindowEvents::OnMouseButton(int button, int action, int mods)
{
    for (const auto& [identifier, native_code] : kButtonBindings)
    {
        if (native_code != button) continue;

        input.RecordMouseButton(identifier, action == GLFW_PRESS, action == GLFW_RELEASE);

        Input::Event::Type type = Input::Event::Type::MouseRelease;

        if (action == GLFW_PRESS) type = Input::Event::Type::MousePress;

        const Point position = GetEventPosition();
        Input::Event event{.type = type, .position = position, .button = identifier};
        SetEventModifiers(event, mods);
        EnqueueEvent(event);

        if (action == GLFW_PRESS && identifier == Input::MouseButton::Left && !event_error_)
        {
            HandleLeftButtonPress(position);
        }

        return;
    }
}

void WindowEvents::OnCharacter(unsigned int codepoint)
{
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) codepoint = 0xfffd;

    const auto character = static_cast<char32_t>(codepoint);
    input.RecordText(character);
    EnqueueEvent({.type = Input::Event::Type::TextInput, .codepoint = character});
}

void WindowEvents::OnScroll(double x, double y)
{
    bool precise = false;
    const Point scroll = GetNativeScrollDelta(x, y, precise);
    input.RecordScroll(scroll, precise);
    EnqueueEvent({.type = Input::Event::Type::Scroll, .position = GetEventPosition(), .scroll = scroll, .precise = precise});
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
        auto contact = std::ranges::find_if(contacts_, [point](const auto& candidate) {
            return candidate.surface == point.surface && candidate.id == point.id;
        });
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
