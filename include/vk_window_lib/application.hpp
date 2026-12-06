#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// Pumps events for all windows on the main thread.
class Application
{
  public:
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
    // Throws UsageError if called again from inside native event dispatch.
    // Exceptions captured in native callbacks are rethrown after the snapshot is published.
    void PumpEvents();

    // Blocks waiting for native events; notifications enter each window's event queue.
    // Call outside native event dispatch.
    // The input snapshot for this round is published only by a later PumpEvents call.
    void WaitEvents() const;

    // Waits for native events for the given time limit; notifications enter each window's event queue.
    // `seconds` — Maximum wait time in seconds; must be finite and greater than zero.
    // Call outside native event dispatch.
    void WaitEvents(double seconds) const;

    // Posts a wake-up event to a still-running event loop. May be called from worker threads.
    static void Wake() noexcept;

    // Reads the shared window environment's GLFW clock.
    // Returns seconds for measuring intervals.
    static double Now();

    // Queries the logical rectangle of the primary screen's usable work area on screen.
    // Throws Error if a valid work area cannot be obtained.
    static Rect GetPrimaryWorkArea();

    // Queries the refresh rate of the primary screen's current display mode.
    // Returns integer hertz, or empty if no monitor or mode is reported. A native query error throws WindowError.
    static std::optional<int> GetPrimaryRefreshRate();

  private:
    struct Impl;

    std::unique_ptr<Impl> impl_;
};
}
