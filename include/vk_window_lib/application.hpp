#pragma once

#include <memory>
#include <optional>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
/** @brief Manages the shared window environment's event pump and application quit state on the main thread. */
class Application
{
  public:
    /** @brief Acquires the native window environment shared by the main thread. */
    Application();
    Application(const Application&) = delete;
    /** @brief Releases the reference to the shared environment. The environment shuts down when the last window or Application is released.
     * Destroying on a non-owning thread or during native event dispatch prints diagnostics and terminates the process. */
    ~Application();
    Application& operator=(const Application&) = delete;

    /** @brief Blocks waiting for native events; notifications enter each window's event queue.
     * @pre Call outside native event dispatch.
     * @note The input snapshot for this round is published only by a later PollEvents call. */
    void WaitEvents() const;
    /** @brief Waits for native events for the given time limit; notifications enter each window's event queue.
     * @param seconds Maximum wait time in seconds; must be finite and greater than zero.
     * @pre Call outside native event dispatch. */
    void WaitEvents(double seconds) const;
    /** @brief Posts a wake-up event to a still-running event loop. May be called from worker threads. */
    static void Wake() noexcept;
    /** @brief Pumps native events into each window's queue, then publishes the input snapshot and synchronizes drawing sizes.
     * @return false when the application has received a quit request.
     * @exception UsageError Polling again from inside native event dispatch.
     * @note Exceptions captured in native callbacks are rethrown after the snapshot is published. */
    bool PollEvents();
    /** @brief Reads the application-level quit flag. A single window's close request is read through its event queue. */
    bool IsQuitRequested() const;

    /** @brief Reads the shared window environment's GLFW clock. @return Seconds for measuring intervals. */
    static double Now();

    /** @brief Queries the logical rectangle of the primary screen's usable work area on screen.
     * @exception Error A valid work area cannot be obtained. */
    static Rect GetPrimaryWorkArea();

    /** @brief Queries the refresh rate of the primary screen's current display mode.
     * @return Integer hertz, or empty when the mode cannot be obtained. */
    static std::optional<int> GetPrimaryRefreshRate();

  private:
    struct Impl;

    std::unique_ptr<Impl> impl_;
};
}
