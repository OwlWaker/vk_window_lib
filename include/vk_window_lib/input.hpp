#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Window;

/** @brief Reads one window's events and input snapshots. */
class Input
{
  public:
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    /** @brief Logical key identifiers used by the library. Count is used only to compute the number of entries. */
    enum class Key
    {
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
    /** @brief Mouse button identifiers that can be queried. Count is used only to compute the number of entries. */
    enum class MouseButton
    {
        Left,
        Right,
        Middle,
        Count
    };

    /** @brief Hold and edge state of one input button within a single snapshot round. */
    struct State
    {
        /** @brief Whether the button is still held when the snapshot is published. */
        bool down = false;
        /** @brief Whether a press edge occurred since the last publish. */
        bool pressed = false;
        /** @brief Whether a release edge occurred since the last publish. */
        bool released = false;
    };

    /** @brief One notification payload in the event queue. */
    struct Event
    {
        /** @brief Identifies the event source and the WindowEvent fields that can be read. */
        enum class Type
        {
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

        /** @brief Event category, which determines the payload. */
        Type type = Type::Refresh;
        /** @brief Logical coordinates within the window when pointer, mouse button, scroll, and key events occur. */
        Point position{};
        /** @brief Mouse button that raised MousePress or MouseRelease. */
        MouseButton button = MouseButton::Left;
        /** @brief Scroll delta in the native direction. Precise gestures are measured in logical points and ordinary wheels in steps. */
        Point scroll{};
        /** @brief Whether Scroll provides a precise delta. */
        bool precise = false;
        /** @brief Logical key that received KeyPress or KeyRelease. */
        Key key = Key::Escape;
        /** @brief Whether Shift was held when the event fired. */
        bool shift = false;
        /** @brief Whether Control was held when the event fired. */
        bool control = false;
        /** @brief Whether Alt or Option was held when the event fired. */
        bool alt = false;
        /** @brief Whether Super or Command was held when the event fired. */
        bool super = false;
        /** @brief Whether KeyPress came from system auto-repeat. */
        bool repeat = false;
        /** @brief Unicode code point submitted by TextInput; pre-edit text does not raise this event. */
        char32_t codepoint = 0;
        /** @brief Screen logical coordinates of the content area's top-left corner for Moved events. */
        Point window_position{};
        /** @brief Logical content area size for Resized events. */
        Size size{};
        /** @brief Physical pixel size for FramebufferResized events. */
        PixelSize pixel_size{};
        /** @brief Horizontal and vertical display scale factors for ContentScaleChanged events. */
        Point content_scale{};
    };

    /// @brief Retrieves the next event from this window's event queue.
    /// @return true when the queue is not empty, writing the event to the parameter; false when the queue is empty.
    /// @exception UsageError Called from another thread.
    /// @note Events are collected in native callbacks by Application::PollEvents, WaitEvents, or window operations.
    bool PollEvent(Event& event);

    /// @brief Retrieves the next event from this window's event queue.
    /// @return The event when the queue is not empty, otherwise an empty value.
    /// @exception UsageError Called from another thread.
    std::optional<Event> PollEvent();

    /** @brief Queries whether the pointer is currently over the window's content area. */
    bool IsHovered() const;

    /** @brief Reads the most recently published committed Unicode code points, including repeated input.
     * @return Borrows the window's text buffer, valid until the next global PollEvents or until the window is destroyed. */
    std::u32string_view GetTextInput() const;

    /** @brief Reads the pointer position in logical coordinates relative to the content area's top-left corner, possibly outside the content area. */
    Point GetMousePosition() const;

    /** @brief Converts the current mouse position with the current display scale, matching the logical-to-pixel mapping used by drawing. */
    Point GetMousePixelPosition() const;

    /** @brief Reads the cumulative scroll delta published by the last poll.
     * Units depend on the native scroll type and can be distinguished from individual Scroll events. */
    Point GetScrollDelta() const;

    /** @brief Reads the number of events dropped by this window because of the event queue capacity limit. @pre Call on the main thread. */
    std::size_t GetDroppedEventCount() const noexcept;

    /** @brief Reads the held, pressed, and released flags for a key in the latest input snapshot. */
    State GetState(Key key) const;
    /** @brief Reads the held, pressed, and released flags for a mouse button in the latest input snapshot. */
    State GetState(MouseButton button) const;

  private:
    friend class Window;
    explicit Input(Window& window) noexcept : window_(window) {}

    Window& window_;
};
}
