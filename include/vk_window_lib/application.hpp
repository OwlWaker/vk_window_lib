#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/input.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// Pumps events for all windows on the main thread.
class Application
{
  public:
    struct Display
    {
        std::string name;
        Rect bounds;    // Entire display in desktop logical coordinates.
        Rect work_area; // Usable desktop area in the same coordinates.
        Point scale;
        std::optional<int> refresh_rate{};
    };

    enum class GamepadButton
    {
        A,
        B,
        X,
        Y,
        LeftBumper,
        RightBumper,
        Back,
        Start,
        Guide,
        LeftThumb,
        RightThumb,
        DpadUp,
        DpadRight,
        DpadDown,
        DpadLeft,
        Count
    };

    enum class GamepadAxis
    {
        LeftX,
        LeftY,
        RightX,
        RightY,
        LeftTrigger,
        RightTrigger,
        Count
    };

    struct GamepadSnapshot
    {
        int id = 0;
        std::string name;
        std::array<ButtonState, static_cast<std::size_t>(GamepadButton::Count)> buttons{};
        std::array<float, static_cast<std::size_t>(GamepadAxis::Count)> axes{};
        std::array<bool, static_cast<std::size_t>(GamepadButton::Count)> mapped_buttons{};

        ButtonState GetState(GamepadButton button) const;
        // Whether this device mapping provides a source for the requested button.
        bool IsButtonMapped(GamepadButton button) const;
        float GetAxis(GamepadAxis axis) const;
    };

    // Acquires the native window environment shared by the main thread.
    Application();
    Application(const Application&) = delete;
    // Releases the reference to the shared environment. The environment shuts down when the last window or Application is released. Destroying on a
    // non-owning thread or during native event dispatch prints diagnostics and terminates the process.
    ~Application();
    Application& operator=(const Application&) = delete;

    // Publishes input for all windows before each callback. Returning false from the callback ends the loop.
    void Run(const std::function<bool()>& frame);

    // Pumps native events into each window's queue, then publishes the input snapshot and synchronizes drawing sizes.
    // A macOS quit request delivers CloseRequested to each open window for the caller to handle.
    // Throws StateError inside native event dispatch or a Render callback.
    // Exceptions captured in native callbacks are rethrown after the snapshot is published.
    void PumpEvents();

    // Blocks waiting for native events; notifications enter each window's event queue.
    // Call outside native event dispatch and Render callbacks.
    // The input snapshot for this round is published only by a later PumpEvents call.
    void WaitEvents() const;

    // Waits for native events for the given time limit; notifications enter each window's event queue.
    // `seconds` — Maximum wait time in seconds; must be finite and greater than zero.
    // Call outside native event dispatch and Render callbacks.
    void WaitEvents(double seconds) const;

    // Posts a wake-up event to a still-running event loop. May be called from worker threads.
    static void Wake() noexcept;

    // Reads the shared window environment's GLFW clock.
    // Returns seconds for measuring intervals.
    static double Now();

    // Returns the first display in the current topology, or no value if no displays are available.
    std::optional<Display> GetPrimaryDisplay() const;

    // Returns connected displays in the current topology. The primary display is first.
    std::vector<Display> GetDisplays() const;

    // Borrows the mapped controllers sampled by the last pump until the next pump or runtime destruction.
    std::span<const GamepadSnapshot> GetGamepadSnapshots() const;

    // Returns owned UTF-8 text, or an empty optional when the clipboard does not contain text.
    std::optional<std::string> GetClipboardText() const;
    void SetClipboardText(std::string_view text) const;

  private:
    struct Impl;

    std::unique_ptr<Impl> impl_;
};
}
