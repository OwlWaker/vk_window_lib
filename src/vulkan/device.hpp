#pragma once

#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <thread>
#include <vector>

#include "vulkan/common.hpp"

namespace vk_window_lib
{
// Owns the Vulkan instance, device, and atlas sampling resources.
struct DeviceResources
{

    // Owns the Vulkan instance, device, and atlas sampling resources.
    DeviceResources() = default;
    DeviceResources(const DeviceResources&) = delete;
    DeviceResources& operator=(const DeviceResources&) = delete;
    // Creates a Vulkan instance that supports native window surfaces and requests the available portability extensions.
    void CreateInstance();
    // Acquires the selected queue, adopting the logical device used to validate native interop or creating one for the surface.
    void InitializeDevice(VkPhysicalDevice physical, uint32_t queue_family, DeviceOwner candidate = {});
    // Creates the atlas descriptor layout, samplers, and initial resource pool.
    void CreateFontDescriptors();
    // Rejects device work from threads other than the creating thread.
    void RequireMainThread(std::string_view operation) const;
    // Records a device loss status returned by Vulkan.
    void ObserveResult(VkResult result) noexcept;
    // Checks whether a captured exception carries a Vulkan result that invalidated the device.
    void ObserveException(const std::exception_ptr& error) noexcept;
    // Switches to a new pool. Existing atlases keep retaining the pool that actually allocated their descriptors.
    void GrowDescriptorPool();

    // Queries whether the device has reported VK_ERROR_DEVICE_LOST.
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

    // Borrows the logical device handle.
    VkDevice GetDevice() const noexcept;

    // Borrows the selected physical device handle.
    VkPhysicalDevice GetPhysicalDevice() const noexcept;

    // Shares ownership of the current descriptor pool.
    std::shared_ptr<DescriptorPoolOwner> RetainDescriptorPool() const noexcept;

  private:
    // Binds the parent handle used by the deleters of members that depend on the logical device.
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
    // Keeps validation active through logical device destruction.
    VulkanHandleOwner<VkDebugUtilsMessengerEXT, DebugMessengerDeleter> debug_messenger_;
    DeviceOwner device_;
    VkPhysicalDevice physical_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    uint32_t queue_family_ = VK_QUEUE_FAMILY_IGNORED;
    DescriptorSetLayoutOwner font_set_layout_;
    SamplerOwner atlas_sampler_;
    SamplerOwner nearest_sampler_;
    // Owns only the current pool. Allocated atlases independently retain the pools they use.
    std::shared_ptr<DescriptorPoolOwner> descriptor_pool_;
    bool lost_ = false;
    const std::thread::id owner_thread_ = std::this_thread::get_id();
};

std::vector<VkExtensionProperties> GetDeviceExtensions(VkPhysicalDevice physical);
bool HasVulkanExtension(std::span<const VkExtensionProperties> available, const char* name);
void AppendNativeDeviceExtensions(VkPhysicalDevice physical, std::span<const VkExtensionProperties> available, std::vector<const char*>& enabled);

// Physical device, graphics queue family, and mode chosen for the initial window surface.
struct PresentationDevice
{
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    uint32_t queue_family = VK_QUEUE_FAMILY_IGNORED;
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
};

// Selects a device and a graphics queue family that can present to the surface.
PresentationDevice SelectPresentationDevice(VkInstance instance, VkSurfaceKHR surface, bool vsync);
DeviceOwner CreateLogicalDevice(VkPhysicalDevice physical, uint32_t queue_family);
// Validates presentation support for an existing device and chooses the surface's mode.
VkPresentModeKHR ChoosePresentMode(VkPhysicalDevice physical, uint32_t queue_family, VkSurfaceKHR surface, bool vsync);
}
