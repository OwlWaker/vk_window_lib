#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "vulkan_context.hpp"
#include "vulkan_shared_resources.hpp"
#include "vulkan_state.hpp"

namespace vk_window_lib
{
static std::uint8_t LinearToSrgb(float value)
{
    value = std::clamp(value, 0.0f, 1.0f);
    if (value <= 0.0031308f) return static_cast<std::uint8_t>(value * 12.92f * 255.0f + 0.5f);

    return static_cast<std::uint8_t>((1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f);
}

std::vector<std::uint8_t> VulkanContext::ReadPixels(PixelRegion region) const
{
    VulkanContextState& s = *state_;
    s.RequireUsable();

    if (s.frames.IsActive()) throw UsageError("ReadPixels requires an idle window");

    auto& swapchain = s.swapchain_resources;

    if (!swapchain.CanRedrawRegion()) throw UsageError("ReadPixels requires a presented frame");

    const auto extent = swapchain.GetExtent();
    if (region.x < 0 || region.y < 0 || region.width <= 0 || region.height <= 0 || static_cast<uint32_t>(region.x + region.width) > extent.width ||
        static_cast<uint32_t>(region.y + region.height) > extent.height)
    {
        throw UsageError("ReadPixels region exceeds the canvas");
    }

    auto& device_resources = *s.shared->device_resources;
    const VkDevice device = device_resources.GetDevice();
    const VkQueue queue = s.GetQueue();
    const VkResult wait_result = vkQueueWaitIdle(queue);
    device_resources.ObserveResult(wait_result);
    Check(wait_result, "Cannot wait for the window queue before reading pixels");

    const VkDeviceSize bytes = VkDeviceSize(region.width) * VkDeviceSize(region.height) * 8;
    BufferAllocation buffer = CreateBuffer(device_resources.GetPhysicalDevice(), device, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    CommandPoolOwner pool({device});
    VkCommandPoolCreateInfo pool_ci{};
    pool_ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_ci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    pool_ci.queueFamilyIndex = s.GetQueueFamily();
    Check(vkCreateCommandPool(device, &pool_ci, nullptr, pool.Put()), "Cannot create the readback command pool");

    CommandBufferOwner command({device, pool.Get()});
    VkCommandBufferAllocateInfo command_ci{};
    command_ci.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    command_ci.commandPool = pool.Get();
    command_ci.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    command_ci.commandBufferCount = 1;
    Check(vkAllocateCommandBuffers(device, &command_ci, command.Put()), "Cannot allocate the readback command buffer");

    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    Check(vkBeginCommandBuffer(command, &begin), "Cannot begin the readback command buffer");

    const auto& canvas = swapchain.GetCanvas();
    const VkImageLayout canvas_layout = swapchain.GetCanvasLayout();
    VkAccessFlags source_access = VK_ACCESS_TRANSFER_READ_BIT;
    VkPipelineStageFlags source_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;

    if (canvas_layout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
    {
        source_access = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        source_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    }
    TransitionImage(command, canvas.image, canvas_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, source_access, source_stage,
                    VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    swapchain.SetCanvasLayout(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageOffset = {region.x, region.y, 0};
    copy.imageExtent = {static_cast<uint32_t>(region.width), static_cast<uint32_t>(region.height), 1};
    vkCmdCopyImageToBuffer(command, canvas.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &copy);
    Check(vkEndCommandBuffer(command), "Cannot end the readback command buffer");

    VkFenceCreateInfo fence_ci{};
    fence_ci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    FenceOwner fence({device});
    Check(vkCreateFence(device, &fence_ci, nullptr, fence.Put()), "Cannot create the readback fence");
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    const VkCommandBuffer command_buffer = command;
    submit.pCommandBuffers = &command_buffer;
    const VkFence readback_fence = fence;
    Check(vkQueueSubmit(queue, 1, &submit, readback_fence), "Cannot submit the readback command");
    Check(vkWaitForFences(device, 1, &readback_fence, VK_TRUE, UINT64_MAX), "Cannot wait for the readback fence");

    const auto* source = static_cast<const std::uint16_t*>(buffer.mapped);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height) * 4);

    for (std::size_t index = 0; index < pixels.size(); index += 4)
    {
        const float alpha = float(source[index + 3]) / 65535.0f;
        float red = float(source[index + 0]) / 65535.0f;
        float green = float(source[index + 1]) / 65535.0f;
        float blue = float(source[index + 2]) / 65535.0f;

        if (alpha > 0.0f)
        {
            red /= alpha;
            green /= alpha;
            blue /= alpha;
        }
        pixels[index + 0] = LinearToSrgb(red);
        pixels[index + 1] = LinearToSrgb(green);
        pixels[index + 2] = LinearToSrgb(blue);
        pixels[index + 3] = static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    }
    return pixels;
}
}
