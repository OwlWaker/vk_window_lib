#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Window;
class InputState;
class WindowEvents;

// Hold and edge state of one input button within a single snapshot round.
struct ButtonState
{
    // Whether the button is still held when the snapshot is published.
    bool down = false;
    // Whether a press edge occurred since the last publish.
    bool pressed = false;
    // Whether a release edge occurred since the last publish.
    bool released = false;
};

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
        CapsLock,
        ScrollLock,
        NumLock,
        PrintScreen,
        Pause,
        Menu,
        Keypad0,
        Keypad1,
        Keypad2,
        Keypad3,
        Keypad4,
        Keypad5,
        Keypad6,
        Keypad7,
        Keypad8,
        Keypad9,
        KeypadDecimal,
        KeypadDivide,
        KeypadMultiply,
        KeypadSubtract,
        KeypadAdd,
        KeypadEnter,
        KeypadEqual,
        Count
    };
    // Mouse button identifiers that can be queried. Count is used only to compute the number of entries.
    enum class MouseButton
    {
        None = -1,
        Left,
        Right,
        Middle,
        Button4,
        Button5,
        Button6,
        Button7,
        Button8,
        Count
    };

    enum class CursorShape
    {
        Arrow,
        Text,
        Crosshair,
        Hand,
        ResizeHorizontal,
        ResizeVertical,
        ResizeNWSE,
        ResizeNESW,
        ResizeAll,
        NotAllowed
    };

    enum class CursorMode
    {
        Normal,
        Hidden,
        Locked
    };

    // Two-axis totals in native scroll direction, accumulated separately in their original units.
    struct ScrollDelta
    {
        Point precise_points{};
        Point wheel_steps{};
    };

    enum class TouchSurface
    {
        Screen,
        Trackpad
    };

    struct TouchPoint
    {
        std::uint64_t id = 0;
        TouchSurface surface = TouchSurface::Screen;
        // Screen coordinates are window logical points. Trackpad coordinates are normalized surface coordinates. Both origins are top-left.
        Point position{};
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
            Unmaximized,
            FilesDropped,
            TouchBegan,
            TouchMoved,
            TouchEnded,
            TouchCancelled,
            Magnify,
            Rotate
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
        // Owned UTF-8 paths for a FilesDropped event.
        std::vector<std::string> paths{};
        TouchPoint touch{};
        // Gesture increment: relative magnification for Magnify or counterclockwise degrees for Rotate.
        float gesture_delta = 0;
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

    // A window snapshot is published once per PumpEvents call. Copy it to retain an independent round.
    class Snapshot
    {
      public:
        bool IsHovered() const noexcept
        {
            return hovered_;
        }
        Point GetMousePosition() const noexcept
        {
            return position_;
        }
        float GetDisplayScale() const noexcept
        {
            return scale_;
        }
        Point GetMousePixelPosition() const noexcept
        {
            return {position_.x * scale_, position_.y * scale_};
        }
        Point GetMouseDelta() const noexcept
        {
            return motion;
        }
        ScrollDelta GetScrollDelta() const noexcept
        {
            return scroll;
        }
        std::string_view GetTextInput() const noexcept
        {
            return text;
        }
        ButtonState GetState(Key key) const;
        ButtonState GetState(MouseButton button) const;

      private:
        friend class InputState;
        friend class WindowEvents;
        Point position_{};
        float scale_ = 1;
        bool hovered_ = false;
        std::array<ButtonState, static_cast<std::size_t>(Key::Count)> keys{};
        std::array<ButtonState, static_cast<std::size_t>(MouseButton::Count)> buttons{};
        ScrollDelta scroll{};
        Point motion{};
        std::string text;
    };

    const Snapshot& GetSnapshot() const;
    Point QueryMousePositionNow() const;
    bool QueryHoveredNow() const;
    void SetCursorShape(CursorShape shape);
    void SetCursorMode(CursorMode mode);
    CursorMode GetCursorMode() const;
    // Locked mode automatically enables unaccelerated motion where the platform supports it.
    bool IsRawMouseMotionSupported() const;
    // Backend capabilities, independent of which devices are currently connected.
    bool IsMouseButtonSupported(MouseButton button) const;
    bool IsTrackpadInputSupported() const;

    // Reads the number of events dropped by this window because of the event queue capacity limit.
    // Call on the main thread.
    std::size_t GetDroppedEventCount() const noexcept;

  private:
    friend class Window;
    explicit Input(Window& window) noexcept : window_(window) {}

    Window& window_;
};
}
