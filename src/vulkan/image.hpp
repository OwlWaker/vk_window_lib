#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <vk_window_lib/image.hpp>

#include "vulkan/common.hpp"

namespace vk_window_lib
{
struct DeviceResources;

// RGBA16 canvas format blended in linear space.
constexpr VkFormat kCanvasFormat = VK_FORMAT_R16G16B16A16_UNORM;
// sRGB BGRA8 swapchain format used for presentation.
constexpr VkFormat kPresentationFormat = VK_FORMAT_B8G8R8A8_SRGB;

// Resource bundle releasing the framebuffer, view, image, and memory in reverse order.
struct ImageAttachment
{
    MemoryOwner memory;
    ImageOwner image;
    ImageViewOwner view;
    FramebufferOwner framebuffer;
};

// Creates a linear canvas and framebuffer for the given extent and render pass.
ImageAttachment CreateColorAttachment(const DeviceResources& device, VkExtent2D extent, VkRenderPass pass);
// Copies the whole canvas between transfer layouts, converting to the presentation target's format.
void BlitCanvas(VkCommandBuffer cmd, VkImage source, VkImage target, VkExtent2D extent);

// Sampled image shared by frame slots, upload slots, and shared texture handles.
struct VulkanTexture
{
    // Stores the pixel size, sampling descriptor, and image resources.
    VulkanTexture(PixelSize size, int bytes_per_pixel, std::shared_ptr<DeviceResources> owner, std::shared_ptr<DescriptorPoolOwner> pool);
    const PixelSize size;
    // Bytes per texel of the device image (R8 glyphs or linear premultiplied RGBA16).
    const int bytes_per_pixel;
    // Exact readback retains straight RGBA8 bytes. An empty source selects GPU readback for public textures.
    Image source{};
    // Extends the lifetime of the logical device used by the image and descriptor.
    std::shared_ptr<DeviceResources> device_owner;
    // Retains the pool that actually allocated the descriptor set so the set is destroyed first.
    std::shared_ptr<DescriptorPoolOwner> pool_owner;
    ImageAttachment attachment;
    DescriptorSetOwner set;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    // Set from the start of offscreen recording until its submission or cancellation on the owning thread.
    bool recording = false;
    // Number of unsubmitted sampling references in all renderers on the owner thread.
    std::size_t pending_reads = 0;
    bool CanSample() const noexcept
    {
        return !recording && layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    // Number of mip levels in the image view, at least one.
    std::uint32_t mip_levels = 1;
};

// Synchronously copies the base mip and restores the original layout.
std::vector<std::uint8_t> ReadImagePixels(const DeviceResources& device, VkImage image, VkImageLayout layout, PixelRegion region);

// Records an image access barrier that can also change the layout. The caller supplies the access masks and pipeline stages.
void TransitionImage(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to, VkAccessFlags src_access,
                     VkPipelineStageFlags src_stage, VkAccessFlags dst_access, VkPipelineStageFlags dst_stage, std::uint32_t base_mip_level = 0,
                     std::uint32_t level_count = 1);
}
