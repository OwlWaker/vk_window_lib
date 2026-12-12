#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

#include "vulkan/device.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
static VkResult WaitForReadback(VkDevice device, VkFence fence) noexcept
{
    const VkResult result = vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);

    if (result == VK_SUCCESS || result == VK_ERROR_DEVICE_LOST) return result;

    // A failed host wait does not cancel a submission. Keep command storage alive until completion or device loss.
    const VkResult idle = vkDeviceWaitIdle(device);

    if (idle == VK_SUCCESS) return result;

    if (idle == VK_ERROR_DEVICE_LOST) return idle;

    for (;;)
    {
        const VkResult status = vkGetFenceStatus(device, fence);

        if (status == VK_SUCCESS) return result;

        if (status == VK_ERROR_DEVICE_LOST) return status;

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

static std::uint8_t LinearToSrgb(float value)
{
    value = std::clamp(value, 0.0f, 1.0f);

    if (value <= 0.0031308f) return static_cast<std::uint8_t>(value * 12.92f * 255.0f + 0.5f);

    return static_cast<std::uint8_t>((1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f);
}

std::vector<std::uint8_t> ReadImagePixels(const DeviceResources& device_resources, VkImage image, VkImageLayout layout, PixelRegion region)
{
    const VkDevice device = device_resources.GetDevice();
    const VkQueue queue = device_resources.GetSharedQueue();

    const VkDeviceSize bytes = VkDeviceSize(region.width) * VkDeviceSize(region.height) * 4 * sizeof(std::uint16_t);
    BufferAllocation buffer = CreateBuffer(device_resources.GetPhysicalDevice(), device, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    CommandPoolOwner pool({device});
    VkCommandPoolCreateInfo pool_ci{};
    pool_ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_ci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    pool_ci.queueFamilyIndex = device_resources.GetSharedQueueFamily();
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

    if (layout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
    {
        TransitionImage(command, image, layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    }
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageOffset = {region.x, region.y, 0};
    copy.imageExtent = {static_cast<uint32_t>(region.width), static_cast<uint32_t>(region.height), 1};
    vkCmdCopyImageToBuffer(command, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &copy);

    // The fence waits for completion. Make the copy visible to host reads of the coherent mapping.
    VkMemoryBarrier host_read{};
    host_read.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    host_read.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    host_read.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host_read, 0, nullptr, 0, nullptr);

    if (layout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
    {
        TransitionImage(command, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, layout, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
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
    Check(WaitForReadback(device, readback_fence), "Cannot wait for the readback fence");

    const std::uint16_t* source = static_cast<const std::uint16_t*>(buffer.mapped);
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
