#include <array>
#include <cstddef>
#include <optional>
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
    for (ButtonState& state : states)
    {
        state.pressed = false;
        state.released = false;
    }
}

template <class States, class Enum> static decltype(std::declval<States&>()[0]) GetCheckedInputState(States& states, Enum value)
{
    const std::size_t index = static_cast<std::size_t>(value);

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
}
