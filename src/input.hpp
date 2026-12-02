#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <vk_window_lib/input.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
/** @brief Reads and clears the current thread's GLFW error immediately.
 * @exception WindowError GLFW reported an error. The exception contains the call name and original error code. */
void CheckWindowApi(const char* operation);

/** @brief Returns the borrowed Cocoa window, checking for GLFW errors. */
void* GetCheckedCocoaWindow(GLFWwindow* window);

/** @brief Calls a GLFW function and checks its thread error immediately, preserving the original return value. */
template <class Function, class... Args> auto CallWindowApi(const char* operation, Function function, Args&&... args)
{
    if constexpr (std::is_void_v<std::invoke_result_t<Function, Args...>>)
    {
        std::invoke(function, std::forward<Args>(args)...);
        CheckWindowApi(operation);
    }
    else
    {
        auto result = std::invoke(function, std::forward<Args>(args)...);
        CheckWindowApi(operation);
        return result;
    }
}

class WindowEvents;
struct VulkanSharedResources;

/** @brief Records and restores the native event dispatch context, preventing event loop reentry or object destruction during dispatch. */
class EventDispatchScope
{
  public:
    /** @brief Records and restores the native event dispatch context. */
    EventDispatchScope() noexcept;
    EventDispatchScope(const EventDispatchScope&) = delete;
    /** @brief Restores the outer dispatch flag. */
    ~EventDispatchScope();
    EventDispatchScope& operator=(const EventDispatchScope&) = delete;

    /** @brief If window destruction starts during native event dispatch, prints a diagnostic and terminates the process. */
    static void RequireWindowDestructionAllowed() noexcept;
    /** @brief If Application destruction starts during native event dispatch, prints a diagnostic and terminates the process. */
    static void RequireApplicationDestructionAllowed() noexcept;

  private:
    bool was_dispatching_;
};

/** @brief Owns the GLFW runtime shared by all Application and Window instances. */
class Runtime
{
  public:
    /** @brief Acquires the process-wide runtime state on the creating thread. */
    Runtime();
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    /** @brief Registers borrowed event state and the window's size synchronization until UnregisterWindow. */
    void RegisterWindow(WindowEvents& events, std::function<void()> synchronize_drawable_size);
    /** @brief Removes a window being destroyed so later polls no longer access it. */
    void UnregisterWindow(WindowEvents& events) noexcept;
    /** @brief Pumps GLFW events, publishes input for all windows and finally reports the first pending exception. */
    void PollEventsAndPublishInput() const;
    /** @brief Waits for GLFW events; an empty timeout means no time limit. Waiting never publishes snapshots. */
    void WaitEvents(std::optional<double> timeout) const;
    /** @brief Rejects event loop calls from threads other than the creator. @exception UsageError The current thread did not create the runtime. */
    void RequireMainThread() const;
    /** @brief Reports whether the calling thread owns the runtime without throwing. */
    bool IsMainThread() const noexcept;

    /** @brief Reads the quit flag recorded by the native application observer. */
    bool IsQuitRequested() const;

    /** @brief Borrows the most recently published shared Vulkan device group. */
    std::shared_ptr<VulkanSharedResources> AcquireSharedVulkanResources() const;
    /** @brief Publishes the shared Vulkan device group for later windows. */
    void PublishSharedVulkanResources(std::shared_ptr<VulkanSharedResources> resources);
    /** @brief Reserves a monotonic generation for a new shared device. */
    uint64_t NextDeviceGeneration();

  private:
    struct State;

    std::shared_ptr<State> state_;
};

/** @brief Accumulates native input and publishes snapshots that stay stable for one main-loop iteration. */
class InputState
{
  public:
    /** @brief Writes a logical key's hold state and edges into the pending snapshot. */
    void RecordKey(Input::Key key, bool press, bool release);
    /** @brief Writes a mouse button's hold state and edges into the pending snapshot. */
    void RecordMouseButton(Input::MouseButton button, bool press, bool release);
    /** @brief Appends a committed Unicode codepoint to the pending text. */
    void RecordText(char32_t codepoint);
    /** @brief Accumulates both axes of one native scroll event. */
    void RecordScroll(Point delta);
    /** @brief Publishes pending input, keeping hold states for the next round and clearing transient values. */
    void PublishSnapshot();
    /** @brief Clears unpublished hold and transient input, used when the window loses focus. */
    void ClearPendingInput();

    /** @brief Returns a view of the text from the latest published round; valid until the next publish. */
    std::u32string_view GetTextInput() const;
    /** @brief Returns the total two-axis scroll from the latest published round. */
    Point GetScrollDelta() const;
    /** @brief Looks up a logical key's state in the published snapshot. */
    const Input::State& GetKeyState(Input::Key key) const;
    /** @brief Looks up a mouse button's state in the published snapshot. */
    const Input::State& GetMouseButtonState(Input::MouseButton button) const;

  private:
    struct Snapshot
    {
        std::array<Input::State, static_cast<std::size_t>(Input::Key::Count)> keys{};
        std::array<Input::State, static_cast<std::size_t>(Input::MouseButton::Count)> buttons{};
        Point scroll{};
        std::u32string text;
    };

    /** @brief Updated continuously by native callbacks and published on the next poll. */
    Snapshot pending_;
    /** @brief Input published in the previous round; fixed for the duration of queries. */
    Snapshot current_;
};


/** @brief Converts GLFW's integer content-area size to a public floating-point logical size. */
Size ToLogicalSize(int width, int height);

/** @brief Handles native callbacks and queues input for one window. */
class WindowEvents
{
  public:
    /** @brief Borrows the native window. Native callbacks are installed by BindNativeCallbacks. */
    WindowEvents(GLFWwindow* window, std::size_t event_queue_capacity);
    WindowEvents(const WindowEvents&) = delete;
    /** @brief Detaches callbacks from this instance before releasing the state and native window. */
    ~WindowEvents();
    WindowEvents& operator=(const WindowEvents&) = delete;

    /** @brief Sets the self-drawn title-bar hit region in content-area logical coordinates. */
    void SetTitlebarRegion(Rect region) noexcept;
    /** @brief Returns the current self-drawn title-bar hit region. */
    Rect GetTitlebarRegion() const noexcept;

    /** @brief Sets or clears the native live-resize callback. */
    void SetLiveResizeCallback(std::function<void()> callback);
    InputState input;

    /** @brief Installs the GLFW callbacks and binds this object as the user pointer. */
    void BindNativeCallbacks();
    /** @brief Removes the front event; returns false when the queue is empty. */
    bool PollEvent(Input::Event& event);
    /** @brief Queues a close request in this window's event queue. */
    void RequestClose();
    /** @brief Returns the number of dropped events in the event queue. */
    std::size_t GetDroppedEventCount() const noexcept;

    /// @brief Maps a GLFW key to a logical key, updates pending state and dispatches KeyPress or KeyRelease.
    /// @param key GLFW key code.
    /// @param scancode GLFW scancode, unused by this implementation.
    /// @param action Press, release or system auto-repeat. Repeats only dispatch events.
    /// @param mods GLFW modifier key bit mask.
    void OnKey(int key, int scancode, int action, int mods);
    /** @brief Records a supported mouse button press or release and dispatches the matching event with the event position.
     * @param button GLFW mouse button code.
     * @param action Press or release.
     * @param mods GLFW modifier key bit mask; this callback does not place it in the event payload. */
    void OnMouseButton(int button, int action, int mods);
    /** @brief Writes the Unicode codepoint submitted by GLFW to the input buffer and dispatches TextInput. */
    void OnCharacter(unsigned int codepoint);
    /** @brief Dispatches Scroll and accumulates the delta. Cocoa precise scrolling is restored to logical points, wheel steps are kept. */
    void OnScroll(double x, double y);
    /** @brief Dispatches focus gain or loss. Pending input is cleared when focus is lost. */
    void OnFocus(int focused);
    /** @brief Dispatches PointerMove with the in-window logical coordinates provided by GLFW. */
    void OnCursor(double x, double y);
    /** @brief Dispatches ContentScaleChanged, then queues one Refresh. */
    void OnContentScale(float x_scale, float y_scale);
    /** @brief Queues FramebufferResized carrying the physical pixel size. */
    void OnFramebufferSize(int width, int height);
    /** @brief Dispatches PointerEnter or PointerLeave depending on whether the pointer entered the content area. */
    void OnCursorEnter(int entered);
    /** @brief Queues Refresh when the native window needs redrawing. */
    void OnRefresh();
    /** @brief Dispatches Moved with the screen logical coordinates of the content area's top-left corner. */
    void OnMove(int x, int y);
    /** @brief Dispatches Resized with the new content-area logical width and height. */
    void OnResize(int width, int height);
    /** @brief Dispatches Maximized or Unmaximized from the current maximized flag. */
    void OnMaximize(int maximized);
    /** @brief Dispatches Minimized or Restored from the current minimized flag. */
    void OnIconify(int iconified);

    /** @brief Returns the current pointer position relative to the content area in logical points. */
    Point GetCursorPosition() const;
    /** @brief Takes and clears the first exception deferred across a GLFW callback boundary. */
    std::exception_ptr TakeEventError() noexcept;

  private:
    /** @brief Finds the instance from the GLFW user pointer and invokes the member handler.
     * C callbacks cannot propagate exceptions, so the exception is saved for the global poll to rethrow. */
    template <auto Handler, class... Args> static void DispatchNativeCallback(GLFWwindow* handle, Args... args) noexcept
    {
        auto* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(handle));

        if (!events) return;

        const EventDispatchScope dispatch;
        try
        {
            (events->*Handler)(args...);
        }
        catch (...)
        {
            events->DeferError(std::current_exception());
        }
    }

    /** @brief Appends an event, coalescing consecutive pointer moves, repeated refreshes and close requests. */
    void EnqueueEvent(const Input::Event& event);
    /** @brief Stores the first pending exception for the event loop to report after publishing input snapshots. */
    void DeferError(std::exception_ptr error) noexcept;

    /** @brief Prefers the current AppKit event's logical position and falls back to GLFW's cursor position when needed. */
    Point GetEventPosition() const;
    GLFWwindow* window_;
    void MaybeInvokeLiveResizeCallback();
    void HandleLeftButtonPress(Point position);
    std::shared_ptr<std::function<void()>> live_resize_callback_;
    bool invoking_live_resize_ = false;
    Rect titlebar_region_{};
    std::deque<Input::Event> events_;
    std::size_t capacity_;
    std::size_t dropped_ = 0;
    std::exception_ptr event_error_;
};
}
