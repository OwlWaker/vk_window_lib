#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "vulkan/device.hpp"
#include "vulkan/frame_scheduler.hpp"
#include "vulkan/presentation.hpp"
#include "vulkan/surface.hpp"

namespace vk_window_lib
{
class SwapchainPresenter final : public WindowPresenter
{
  public:
    SwapchainPresenter(DeviceResources& device, GLFWwindow* window, bool transparent, bool vsync);

  private:
    // Reacquiring an image permits reuse of its render-finished semaphore.
    struct PresentationImage
    {
        VkImage image = VK_NULL_HANDLE;
        SemaphoreOwner render_finished;
    };

    struct Swapchain
    {
        SwapchainOwner handle;
        std::vector<PresentationImage> images;
    };

    void OnDrawableSizeChanged(PixelSize size) override;
    bool PrepareTarget(DeviceResources& device, VkRenderPass render_pass, PixelSize size, bool rebuild) override;
    bool BeginRecording(const DeviceResources& device, FrameScheduler& frames) override;
    FrameResult Present(const DeviceResources& device, FrameScheduler& frames) override;
    void RebuildSwapchain(DeviceResources& device, VkRenderPass render_pass, const VkSurfaceCapabilitiesKHR& caps, VkExtent2D extent);

    const bool transparent_;
    WindowSurface surface_;
    Swapchain swapchain_;
    VkPresentModeKHR present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
    uint32_t image_index_ = 0;
    bool surface_extent_check_pending_ = false;
};

std::unique_ptr<WindowPresenter> CreateSurfacePresenter(DeviceResources& device, GLFWwindow* window, bool transparent, bool vsync)
{
    return std::make_unique<SwapchainPresenter>(device, window, transparent, vsync);
}

SwapchainPresenter::SwapchainPresenter(DeviceResources& device, GLFWwindow* window, bool transparent, bool vsync) : transparent_(transparent)
{
    const VkInstance instance = device.GetInstance();
    surface_.Attach(instance, window, transparent_);
    if (device.GetDevice())
    {
        present_mode_ = ChoosePresentMode(device.GetPhysicalDevice(), device.GetSharedQueueFamily(), surface_.handle, vsync);
    }
    else
    {
        const PresentationDevice selected = SelectPresentationDevice(instance, surface_.handle, vsync);
        device.InitializeDevice(selected.physical, selected.queue_family);
        present_mode_ = selected.present_mode;
    }
}

void SwapchainPresenter::OnDrawableSizeChanged(PixelSize size)
{
    surface_.SetDrawableSize(size);
}

bool SwapchainPresenter::BeginRecording(const DeviceResources& device, FrameScheduler& frames)
{
    const VkSemaphore available = frames.GetImageAvailable(frames.GetCurrentSlot());
    const VkResult result = vkAcquireNextImageKHR(device.GetDevice(), swapchain_.handle, UINT64_MAX, available, VK_NULL_HANDLE, &image_index_);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RequestRebuild();
        return false;
    }

    if (result == VK_TIMEOUT || result == VK_NOT_READY) return false;

    if (result != VK_SUBOPTIMAL_KHR) Check(result, "Cannot acquire the swapchain image");

    surface_extent_check_pending_ = result == VK_SUBOPTIMAL_KHR;
    // An acquired image and its signaled semaphore need recovery even if command recording fails to start.
    frames.MarkSlotForSyncRecovery();
    try
    {
        frames.BeginRecording();
    }
    catch (...)
    {
        RequestRebuild();
        throw;
    }
    return true;
}

FrameResult SwapchainPresenter::Present(const DeviceResources& device, FrameScheduler& frames)
{
    const uint32_t slot = frames.GetCurrentSlot();
    const VkCommandBuffer cmd = frames.GetCommandBuffer(slot);
    const PresentationImage& image = swapchain_.images[image_index_];
    TransitionImage(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    BlitCanvas(cmd, GetCanvas().image, image.image, GetExtent());
    TransitionImage(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
    Check(frames.EndRecording(), "Cannot end the command buffer");

    const VkSemaphore available = frames.GetImageAvailable(slot);
    const VkSemaphore finished = image.render_finished.Get();
    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &available;
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &finished;
    const VkQueue queue = device.GetSharedQueue();
    frames.Submit(device.GetDevice(), queue, submit);

    const VkSwapchainKHR chain = swapchain_.handle.Get();
    VkPresentInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    info.waitSemaphoreCount = 1;
    info.pWaitSemaphores = &finished;
    info.swapchainCount = 1;
    info.pSwapchains = &chain;
    info.pImageIndices = &image_index_;
    const VkResult result = vkQueuePresentKHR(queue, &info);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RequestRebuild();
        return FrameResult::NeedsFullRedraw;
    }

    if (result == VK_SUBOPTIMAL_KHR) surface_extent_check_pending_ = true;

    else Check(result, "Cannot present the frame");

    return FrameResult::Submitted;
}

VkExtent2D ClampSwapchainExtent(const VkSurfaceCapabilitiesKHR& caps, PixelSize drawable_size)
{
    const uint32_t min_width = std::max(1u, caps.minImageExtent.width);
    const uint32_t min_height = std::max(1u, caps.minImageExtent.height);
    const uint32_t max_width = std::max(min_width, caps.maxImageExtent.width);
    const uint32_t max_height = std::max(min_height, caps.maxImageExtent.height);
    return {std::clamp(static_cast<uint32_t>(drawable_size.width), min_width, max_width),
            std::clamp(static_cast<uint32_t>(drawable_size.height), min_height, max_height)};
}

static uint32_t ChooseSwapchainImageCount(const VkSurfaceCapabilitiesKHR& caps)
{
    uint32_t count = 2;

    if (count < caps.minImageCount) count = caps.minImageCount;

    if (caps.maxImageCount > 0 && count > caps.maxImageCount) count = caps.maxImageCount;

    return count;
}

VkCompositeAlphaFlagBitsKHR ChoosePreferredCompositeAlpha(const VkSurfaceCapabilitiesKHR& caps, bool transparent)
{
    constexpr std::array transparent_preference{VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
                                                VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR};
    constexpr std::array opaque_preference{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                                           VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};
    const std::array<VkCompositeAlphaFlagBitsKHR, 4>* preferred = &opaque_preference;

    if (transparent) preferred = &transparent_preference;

    for (const VkCompositeAlphaFlagBitsKHR mode : *preferred)
    {
        if (caps.supportedCompositeAlpha & mode) return mode;
    }
    throw SurfaceError("The surface supports no composite alpha mode");
}

bool SwapchainPresenter::PrepareTarget(DeviceResources& resources, VkRenderPass render_pass, PixelSize size, bool rebuild)
{
    const bool rebuild_required = rebuild || !swapchain_.handle;

    if (!rebuild_required && !surface_extent_check_pending_) return true;

    if (!surface_.handle) throw SurfaceError("Cannot create a swapchain without a surface");

    VkSurfaceCapabilitiesKHR caps{};
    Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(resources.GetPhysicalDevice(), surface_.handle, &caps), "Cannot query the surface capabilities");

    if (caps.maxImageExtent.width == 0 || caps.maxImageExtent.height == 0) return false;

    const VkExtent2D extent = WindowSurface::ChooseExtent(caps, size);

    if (!extent.width || !extent.height) return false;

    // MoltenVK can report suboptimal when the layer's natural size differs from the drawable; rebuilding at the same size does not help.
    if (rebuild_required || extent.width != GetExtent().width || extent.height != GetExtent().height)
    {
        RebuildSwapchain(resources, render_pass, caps, extent);
    }

    surface_extent_check_pending_ = false;
    return true;
}

static std::vector<VkImage> GetSwapchainImages(VkDevice device, VkSwapchainKHR swapchain)
{
    uint32_t count = 0;
    Check(vkGetSwapchainImagesKHR(device, swapchain, &count, nullptr), "Cannot query the swapchain images");

    if (count == 0) throw SurfaceError("The swapchain has no images");

    std::vector<VkImage> images(count);
    Check(vkGetSwapchainImagesKHR(device, swapchain, &count, images.data()), "Cannot get the swapchain images");
    images.resize(count);
    return images;
}

void SwapchainPresenter::RebuildSwapchain(DeviceResources& resources, VkRenderPass render_pass, const VkSurfaceCapabilitiesKHR& caps,
                                          VkExtent2D extent)
{
    const VkDevice device = resources.GetDevice();
    const VkResult wait_result = vkQueueWaitIdle(resources.GetSharedQueue());
    resources.ObserveResult(wait_result);
    Check(wait_result, "Cannot wait for the window queue");

    const VkCompositeAlphaFlagBitsKHR composite = WindowSurface::ChooseCompositeAlpha(caps, transparent_);

    // MoltenVK may implement format conversion with a draw, so declare both color attachment and transfer destination usage.
    constexpr VkImageUsageFlags kImageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    if ((caps.supportedUsageFlags & kImageUsage) != kImageUsage) throw SurfaceError("The surface does not support the required image usage");

    VkSwapchainCreateInfoKHR create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    create_info.surface = surface_.handle;
    create_info.minImageCount = ChooseSwapchainImageCount(caps);
    create_info.imageFormat = kPresentationFormat;
    create_info.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    create_info.imageExtent = extent;
    create_info.imageArrayLayers = 1;
    create_info.imageUsage = kImageUsage;
    create_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    create_info.preTransform = caps.currentTransform;
    create_info.compositeAlpha = composite;
    create_info.presentMode = present_mode_;
    create_info.clipped = VK_TRUE;
    create_info.oldSwapchain = swapchain_.handle;

    Swapchain next_swapchain;
    next_swapchain.handle.SetDeleter({device});
    try
    {
        Check(vkCreateSwapchainKHR(device, &create_info, nullptr, next_swapchain.handle.Put()), "Cannot create the swapchain");
        surface_.OnSwapchainCreated();
        const std::vector<VkImage> images = GetSwapchainImages(device, next_swapchain.handle);

        VkSemaphoreCreateInfo semaphore_info{};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        next_swapchain.images.resize(images.size());
        for (std::size_t i = 0; i < images.size(); ++i)
        {
            PresentationImage& entry = next_swapchain.images[i];
            entry.image = images[i];
            entry.render_finished.SetDeleter({device});
            Check(vkCreateSemaphore(device, &semaphore_info, nullptr, entry.render_finished.Put()), "Cannot create a render finished semaphore");
        }

        ResizeCanvas(resources, extent, render_pass);

        // Everything is ready; after the swap the local object releases the replaced resources.
        std::swap(swapchain_, next_swapchain);
    }
    catch (...)
    {
        // The old swapchain is retired once passed to the creation call, so release it even if creation or a later allocation fails.
        swapchain_.images.clear();
        swapchain_.handle.Reset();
        RequestRebuild();
        throw;
    }
}
}
