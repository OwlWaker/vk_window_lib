#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <vk_window_lib/application.hpp>

namespace vk_window_lib
{
class WindowEvents;
struct VulkanSharedResources;

// Native event dispatch must not replace input snapshots while any drawing callback is on the stack.
class RenderCallbackScope
{
  public:
    explicit RenderCallbackScope(bool& recording) noexcept : recording_(recording)
    {
        recording_ = true;
        ++depth_;
    }
    ~RenderCallbackScope()
    {
        --depth_;
        recording_ = false;
    }
    RenderCallbackScope(const RenderCallbackScope&) = delete;
    RenderCallbackScope& operator=(const RenderCallbackScope&) = delete;
    static bool IsActive() noexcept
    {
        return depth_ != 0;
    }

  private:
    bool& recording_;
    inline static thread_local unsigned depth_ = 0;
};

// Owns the GLFW runtime shared by all Application and Window instances.
class Runtime
{
  public:
    // Acquires the process-wide runtime state on the creating thread.
    Runtime();
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    // Registers borrowed event state and the window's size synchronization until UnregisterWindow.
    void RegisterWindow(WindowEvents& events, std::function<void()> synchronize_drawable_size);
    // Removes a window from event dispatch before its state is destroyed.
    void UnregisterWindow(WindowEvents& events) noexcept;
    // Pumps GLFW events, publishes input for all windows and finally reports the first pending exception.
    void PumpEventsAndPublishInput() const;
    std::span<const Application::GamepadSnapshot> GetGamepadSnapshots() const;
    // Waits for GLFW events; an empty timeout means no time limit. Waiting never publishes snapshots.
    void WaitEvents(std::optional<double> timeout) const;
    // Rejects event loop calls from threads other than the creator.
    // Throws UsageError if the current thread did not create the runtime.
    void RequireMainThread() const;
    // Reports whether the calling thread owns the runtime without throwing.
    bool IsMainThread() const noexcept;

    // Borrows the most recently published shared Vulkan device group.
    std::shared_ptr<VulkanSharedResources> AcquireSharedVulkanResources() const;
    // Publishes the shared Vulkan device group for later windows.
    void PublishSharedVulkanResources(std::shared_ptr<VulkanSharedResources> resources);
    // Reserves a monotonic generation for a new shared device.
    uint64_t NextDeviceGeneration();

  private:
    struct State;

    std::shared_ptr<State> state_;
};
}
