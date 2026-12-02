#pragma once

#include <cstdint>
#include <exception>
#include <memory>
#include <thread>
#include <vector>

#include "vulkan/common.hpp"

namespace vk_window_lib
{
/** @brief Owns the Vulkan instance, device, and atlas sampling resources. */
struct DeviceResources
{

    /** @brief Owns the Vulkan instance, device, and atlas sampling resources. */
    DeviceResources() = default;
    DeviceResources(const DeviceResources&) = delete;
    DeviceResources& operator=(const DeviceResources&) = delete;
    /** @brief Creates a Vulkan instance that supports Metal surfaces and requests the available portability extensions. */
    void CreateInstance();
    /** @brief Creates a logical device and acquires the queue chosen during surface validation. */
    void CreateDevice(VkPhysicalDevice physical, uint32_t queue_family);
    /** @brief Creates the atlas descriptor layout, samplers, and initial resource pool. */
    void CreateFontDescriptors();
    /** @brief Rejects device work from threads other than the creating thread. */
    void RequireMainThread(std::string_view operation) const;
    /** @brief Permanently marks the device as unusable. */
    void MarkUnusable() noexcept;
    /** @brief Marks the device as lost; device loss is unrecoverable. */
    void MarkLost() noexcept;
    /** @brief Records a device loss status returned by Vulkan. */
    void ObserveResult(VkResult result) noexcept;
    /** @brief Checks whether a captured exception carries a Vulkan result that invalidated the device. */
    void ObserveException(const std::exception_ptr& error) noexcept;
    /** @brief Switches to a new pool. Existing atlases keep retaining the pool that actually allocated their descriptors. */
    void GrowDescriptorPool();

    /** @brief Queries whether the device has permanently failed. */
    bool IsUnusable() const noexcept;
    /** @brief Queries whether the device has reported VK_ERROR_DEVICE_LOST. */
    bool IsLost() const noexcept;

    VkInstance GetInstance() const noexcept
    {
        return instance_.Get();
    }
    VkQueue GetSharedQueue() const noexcept
    {
        return queue_;
    }
    uint32_t GetSharedQueueFamily() const noexcept
    {
        return queue_family_;
    }
    VkDescriptorSetLayout GetFontSetLayout() const noexcept
    {
        return font_set_layout_.Get();
    }
    VkSampler GetLinearSampler() const noexcept
    {
        return atlas_sampler_.Get();
    }
    VkSampler GetNearestSampler() const noexcept
    {
        return nearest_sampler_.Get();
    }

    /** @brief Borrows the logical device handle. */
    VkDevice GetDevice() const noexcept;

    /** @brief Borrows the selected physical device handle. */
    VkPhysicalDevice GetPhysicalDevice() const noexcept;

    /** @brief Shares ownership of the current descriptor pool. */
    std::shared_ptr<DescriptorPoolOwner> RetainDescriptorPool() const noexcept;

  private:
    /** @brief Binds the parent handle used by the deleters of members that depend on the logical device. */
    void BindDevice(VkDevice parent);

    struct DebugMessengerDeleter
    {
        VkInstance instance = VK_NULL_HANDLE;
        PFN_vkDestroyDebugUtilsMessengerEXT destroy = nullptr;

        void operator()(VkDebugUtilsMessengerEXT messenger) const noexcept
        {
            if (messenger != VK_NULL_HANDLE) destroy(instance, messenger, nullptr);
        }
    };

    InstanceOwner instance_;
    /** @brief Keeps validation active through logical device destruction. */
    VulkanHandleOwner<VkDebugUtilsMessengerEXT, DebugMessengerDeleter> debug_messenger_;
    DeviceOwner device_;
    VkPhysicalDevice physical_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    uint32_t queue_family_ = 0;
    DescriptorSetLayoutOwner font_set_layout_;
    SamplerOwner atlas_sampler_;
    SamplerOwner nearest_sampler_;
    /** @brief Owns only the current pool. Allocated atlases independently retain the pools they use. */
    std::shared_ptr<DescriptorPoolOwner> descriptor_pool_;
    bool unusable_ = false;
    bool lost_ = false;
    const std::thread::id owner_thread_ = std::this_thread::get_id();
};

/** @brief Physical device, graphics queue family, and mode chosen for the initial window surface. */
struct PresentationDevice
{
    VkPhysicalDevice physical;
    uint32_t queue_family;
    VkPresentModeKHR present_mode;
};

/** @brief Selects a device and a graphics queue family that can present to the surface. */
PresentationDevice SelectPresentationDevice(VkInstance instance, VkSurfaceKHR surface, bool vsync);
/** @brief Validates presentation support for an existing device and chooses the surface's mode. */
VkPresentModeKHR ChoosePresentMode(VkPhysicalDevice physical, uint32_t queue_family, VkSurfaceKHR surface, bool vsync);
}
