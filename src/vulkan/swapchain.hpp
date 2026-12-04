#pragma once

#include <cstdint>
#include <vector>

#include "platform.hpp"
#include "vulkan/image.hpp"

namespace vk_window_lib
{
struct DeviceResources;

// Owns the window's Metal surface, swapchain, and a linear canvas independent of the swapchain images.
struct SwapchainResources
{

    // Stores the window's transparency configuration.
    explicit SwapchainResources(bool transparent);
    SwapchainResources(const SwapchainResources&) = delete;
    SwapchainResources& operator=(const SwapchainResources&) = delete;

    // Stores the validated present mode before the swapchain is created.
    void SetPresentMode(VkPresentModeKHR mode) noexcept;
    // Installs a Metal layer on GLFW's NSWindow and creates the Vulkan surface.
    void AttachWindow(VkInstance instance, void* window);
    // Submits the present request for the current image and updates canvas validity.
    // `full_frame` — Whether the submitted recording covers the whole canvas.
    void Present(VkQueue queue, bool full_frame);
    // Registers a swapchain rebuild request to handle before the next frame acquisition.
    void RequestRebuild() noexcept;
    // Confirms recording started and clears the temporary rebuild flag; a suboptimal acquire defers the surface extent check.
    void MarkFrameRecordingStarted(VkResult acquire_result) noexcept;
    // Synchronizes the Metal layer drawable size and requests a rebuild when it changes.
    void SetDrawableSize(PixelSize size);

    // Prepares the surface extent or swapchain for acquisition as needed.
    // Returns false while the surface has no valid size.
    bool PrepareForAcquire(DeviceResources& device, VkQueue queue, VkRenderPass render_pass);
    // Checks whether the swapchain has been flagged for rebuild.
    bool NeedsRetry() const noexcept;

    // Returns the physical width and height actually used by the swapchain.
    VkExtent2D GetExtent() const noexcept;

    // Borrows the linear canvas this window keeps across frames.
    const ImageAttachment& GetCanvas() const;
    // Whether the last presented canvas can serve as the base for a partial redraw.
    bool CanRedrawRegion() const noexcept;
    // Requires the entire canvas to be redrawn first.
    void InvalidateCanvas() noexcept;
    // Borrows the swapchain image acquired this frame.
    VkImage GetCurrentImage() const;

    // Acquires the next swapchain image and records its index.
    VkResult Acquire(VkDevice device, VkSemaphore available);

    // Borrows the render-finished semaphore paired with the current image index.
    VkSemaphore GetRenderFinished() const;

    // Borrows the Vulkan surface handle of this window.
    VkSurfaceKHR GetSurface() const noexcept;

  private:
    // The render-finished semaphore can only be reused after the same image is acquired again.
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

    // Creates the swapchain and its resources, replacing the current ones once everything is ready.
    void RebuildSwapchain(DeviceResources& resources, VkQueue queue, VkRenderPass render_pass, const VkSurfaceCapabilitiesKHR& caps,
                          VkExtent2D extent);

    const bool transparent_ = false;
    void* native_window_ = nullptr;

    MetalLayer layer_;
    SurfaceOwner surface_;
    Swapchain swapchain_;
    VkPresentModeKHR present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
    VkExtent2D swapchain_extent_ = {0, 0};
    ImageAttachment canvas_;
    VkExtent2D canvas_extent_ = {0, 0};
    bool canvas_valid_ = false;

    PixelSize drawable_size_{};
    uint32_t image_index_ = 0;
    // Set when the swapchain is invalid or recording was aborted; a rebuild is required before reuse.
    bool swapchain_dirty_ = false;
    // After a suboptimal result the surface extent must be checked; the swapchain can be reused when it is unchanged.
    bool surface_extent_check_pending_ = false;
};
}
