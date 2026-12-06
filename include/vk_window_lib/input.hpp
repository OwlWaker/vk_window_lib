#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Window;

// Reads one window's events and input snapshots.
class Input
{
  public:
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    // Physical key identifiers named for the standard US keyboard layout. Count is used only to compute the number of entries.
    enum class Key
    {
        None = -1,
        Escape,
        Space,
        Enter,
        Left,
        Right,
        Up,
        Down,
        A,
        D,
        S,
        W,
        B,
        C,
        E,
        F,
        G,
        H,
        I,
        J,
        K,
        L,
        M,
        N,
        O,
        P,
        Q,
        R,
        T,
        U,
        V,
        X,
        Y,
        Z,
        Zero,
        One,
        Two,
        Three,
        Four,
        Five,
        Six,
        Seven,
        Eight,
        Nine,
        Tab,
        Backspace,
        Insert,
        Delete,
        Home,
        End,
        PageUp,
        PageDown,
        LeftShift,
        RightShift,
        LeftControl,
        RightControl,
        LeftAlt,
        RightAlt,
        LeftSuper,
        RightSuper,
        F1,
        F2,
        F3,
        F4,
        F5,
        F6,
        F7,
        F8,
        F9,
        F10,
        F11,
        F12,
        Apostrophe,
        Comma,
        Minus,
        Period,
        Slash,
        Semicolon,
        Equal,
        LeftBracket,
        Backslash,
        RightBracket,
        Grave,
        Count
    };
    // Mouse button identifiers that can be queried. Count is used only to compute the number of entries.
    enum class MouseButton
    {
        None = -1,
        Left,
        Right,
        Middle,
        Count
    };

    // Hold and edge state of one input button within a single snapshot round.
    struct State
    {
        // Whether the button is still held when the snapshot is published.
        bool down = false;
        // Whether a press edge occurred since the last publish.
        bool pressed = false;
        // Whether a release edge occurred since the last publish.
        bool released = false;
    };

    // Two-axis totals in native scroll direction, accumulated separately in their original units.
    struct ScrollDelta
    {
        Point precise_points{};
        Point wheel_steps{};
    };

    // One notification payload in the event queue.
    struct Event
    {
        // Identifies the event and the payload fields it carries.
        enum class Type
        {
            None = -1,
            PointerMove,
            MousePress,
            MouseRelease,
            Scroll,
            KeyPress,
            TextInput,
            FocusLost,
            Refresh,
            Minimized,
            Restored,
            KeyRelease,
            FocusGained,
            PointerEnter,
            PointerLeave,
            CloseRequested,
            Moved,
            Resized,
            FramebufferResized,
            ContentScaleChanged,
            Maximized,
            Unmaximized
        };

        // Event category, which determines the payload.
        Type type = Type::None;
        // Window logical coordinates for pointer, mouse button and scroll events. Key callbacks sample the current pointer position.
        Point position{};
        // Mouse button that raised MousePress or MouseRelease.
        MouseButton button = MouseButton::None;
        // Scroll delta in the native direction. Precise gestures are measured in logical points and ordinary wheels in steps.
        Point scroll{};
        // Whether Scroll provides a precise delta.
        bool precise = false;
        // Physical key that received KeyPress or KeyRelease.
        Key key = Key::None;
        // Whether Shift was held at a key or mouse button event.
        bool shift = false;
        // Whether Control was held at a key or mouse button event.
        bool control = false;
        // Whether Alt or Option was held at a key or mouse button event.
        bool alt = false;
        // Whether Super or Command was held at a key or mouse button event.
        bool super = false;
        // Whether KeyPress came from system auto-repeat.
        bool repeat = false;
        // Unicode code point submitted by TextInput; pre-edit text does not raise this event.
        char32_t codepoint = 0;
        // Screen logical coordinates of the content area's top-left corner for Moved events.
        Point window_position{};
        // Logical content area size for Resized events.
        Size size{};
        // Physical pixel size for FramebufferResized events.
        PixelSize pixel_size{};
        // Horizontal and vertical display scale factors for ContentScaleChanged events.
        Point content_scale{1, 1};
    };

    // Removes the next event from this window's queue. The caller decides how to handle CloseRequested.
    // Returns true when the queue is not empty, writing the event to the parameter; false when the queue is empty.
    // Throws UsageError if called from another thread.
    // Events are collected in native callbacks by Application::PumpEvents, WaitEvents, or window operations.
    bool NextEvent(Event& event);

    // Removes the next event from this window's queue. The caller decides how to handle CloseRequested.
    // Returns the event when the queue is not empty, otherwise an empty value.
    // Throws UsageError if called from another thread.
    std::optional<Event> NextEvent();

    // Queries whether the pointer is currently over the window's content area.
    bool IsHovered() const;

    // Reads committed UTF-8 text from the latest snapshot, including repeated input. The view size is measured in bytes.
    // Returns a borrowed view of the window's text buffer, valid until the next global PumpEvents or until the window is destroyed.
    std::string_view GetTextInput() const;

    // Reads the pointer position in logical coordinates relative to the content area's top-left corner, possibly outside the content area.
    Point GetMousePosition() const;

    // Converts the current mouse position with the current display scale, matching the logical-to-pixel mapping used by drawing.
    Point GetMousePixelPosition() const;

    // Reads the precise gesture points and ordinary wheel steps accumulated for the latest snapshot.
    ScrollDelta GetScrollDelta() const;

    // Reads the number of events dropped by this window because of the event queue capacity limit.
    // Call on the main thread.
    std::size_t GetDroppedEventCount() const noexcept;

    // Reads the held, pressed, and released flags for a key in the latest input snapshot.
    State GetState(Key key) const;
    // Reads the held, pressed, and released flags for a mouse button in the latest input snapshot.
    State GetState(MouseButton button) const;

    // Read button edges and held states from the current frame without consuming them.
    bool IsKeyPressed(Key key) const;
    bool IsKeyDown(Key key) const;
    bool IsKeyReleased(Key key) const;
    bool IsKeyUp(Key key) const;
    bool IsMouseButtonPressed(MouseButton button) const;
    bool IsMouseButtonDown(MouseButton button) const;
    bool IsMouseButtonReleased(MouseButton button) const;
    bool IsMouseButtonUp(MouseButton button) const;

  private:
    friend class Window;
    explicit Input(Window& window) noexcept : window_(window) {}

    Window& window_;
};
}
