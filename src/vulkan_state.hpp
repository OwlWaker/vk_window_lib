#pragma once

#include <cstdint>
#include <memory>

#include "vulkan_device.hpp"
#include "vulkan_frame.hpp"
#include "vulkan_swapchain.hpp"

namespace vk_window_lib
{
struct VulkanSharedResources;

/** @brief Owns shared backend resources plus the window-specific swapchain and frame slots in dependency order. */
struct VulkanContextState
{

    /** @brief Retains the shared resources and initializes the window's swapchain state. */
    explicit VulkanContextState(std::shared_ptr<VulkanSharedResources> resources, bool transparent);
    /** @brief Waits for the device to stop, then destroys resources in reverse member order. */
    ~VulkanContextState();

    /** @brief Refuses further recording on a failed device, frame, or upload state. */
    void RequireUsable() const;

    /** @brief Checks whether the device and both command recording states can still be reused. */
    bool IsUsable() const noexcept;
    /** @brief Records the queue this window borrows exclusively or falls back to. */
    void SetQueue(QueueLease lease) noexcept;
    /** @brief Borrows the queue used for submission and presentation. */
    VkQueue GetQueue() const noexcept
    {
        return queue_.queue;
    }
    /** @brief Borrows the family index of the submission queue. */
    uint32_t GetQueueFamily() const noexcept
    {
        return queue_.family;
    }
    /** @brief Owns the shared backend resources; destroyed last. */
    const std::shared_ptr<VulkanSharedResources> shared;
    /** @brief Surface, presentable images, and linear canvas. Frame slots are destroyed before them. */
    SwapchainResources swapchain_resources;
    /** @brief Window frame slots using the shared upload context. */
    FrameScheduler frames;

  private:
    QueueLease queue_{};
};
}
