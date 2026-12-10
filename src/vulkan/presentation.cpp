#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <vulkan/vulkan_core.h>

#include <vk_window_lib/errors.hpp>

#include "vulkan/device.hpp"
#include "vulkan/presentation.hpp"

namespace vk_window_lib
{
void GeometryBatch::ValidatePushSize(uint32_t size)
{
    if (size > 256) throw ArgumentError("Push constants exceed batch storage");
}

void GeometryBatch::Reset(VkRect2D scissor) noexcept
{
    Discard();
    scissor_ = scissor;
    scissor_dirty_ = true;
    bound_pipeline_ = VK_NULL_HANDLE;
    bound_layout_ = VK_NULL_HANDLE;
    bound_descriptors_ = {};
}

void GeometryBatch::Discard() noexcept
{
    pending_geometry_.count = 0;
}

uint64_t GeometryBatch::SetScissor(VkCommandBuffer cmd, VkRect2D next)
{
    if (next.offset.x == scissor_.offset.x && next.offset.y == scissor_.offset.y && next.extent.width == scissor_.extent.width &&
        next.extent.height == scissor_.extent.height)
    {
        return 0;
    }
    // Emit the pending batch for the old scissor first, then write the new scissor into the dynamic state.
    const auto draws = Flush(cmd);
    scissor_ = next;
    scissor_dirty_ = true;
    return draws;
}

uint64_t GeometryBatch::Flush(VkCommandBuffer cmd)
{
    auto& pending = pending_geometry_;

    if (pending.count == 0) return 0;

    const auto pipeline = pending.pipeline;
    const auto layout = pending.layout;
    const auto& descriptors = pending.descriptors;
    const auto buffer = pending.buffer;
    const auto offset = pending.offset;

    if (scissor_dirty_)
    {
        vkCmdSetScissor(cmd, 0, 1, &scissor_);
        scissor_dirty_ = false;
    }

    const bool pipeline_changed = bound_pipeline_ != pipeline;
    if (pipeline_changed)
    {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        bound_pipeline_ = pipeline;
    }
    vkCmdBindVertexBuffers(cmd, 0, 1, &buffer, &offset);
    // Switching to a pipeline with a different layout can require rebinding the previously bound descriptor set.
    if (descriptors.front() != VK_NULL_HANDLE && (pipeline_changed || bound_descriptors_ != descriptors || bound_layout_ != layout))
    {
        bound_descriptors_ = descriptors;
        bound_layout_ = layout;
        const auto end = std::find(descriptors.begin(), descriptors.end(), VkDescriptorSet{});
        const auto count = static_cast<std::uint32_t>(end - descriptors.begin());
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, count, descriptors.data(), 0, nullptr);
    }
    vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, pending.push_size, pending.push.data());
    if (pending.indices.buffer)
    {
        vkCmdBindIndexBuffer(cmd, pending.indices.buffer, pending.indices.offset, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexed(cmd, pending.count, 1, 0, 0, 0);
    }

    else vkCmdDraw(cmd, pending.count, 1, 0, 0);

    pending.count = 0;
    return 1;
}

uint64_t GeometryBatch::QueueGeometry(VkCommandBuffer cmd, VkPipeline pipeline, VkPipelineLayout layout, const DrawDescriptorSets& descriptors,
                                      VkBuffer buffer, VkDeviceSize offset, VkDeviceSize vertex_bytes, uint32_t vertex_count, const void* push,
                                      uint32_t push_size, GeometrySlice indices)
{
    ValidatePushSize(push_size);
    auto& pending = pending_geometry_;
    // Only merge consecutive vertex ranges with identical state, preserving the order of translucent primitives.
    if (pending.count > 0 && pending.pipeline == pipeline && pending.layout == layout && pending.descriptors == descriptors && !indices.buffer &&
        !pending.indices.buffer && pending.buffer == buffer && pending.offset + pending.bytes == offset && pending.push_size == push_size &&
        std::memcmp(pending.push.data(), push, push_size) == 0 && uint64_t(pending.count) + uint64_t(vertex_count) <= UINT32_MAX)
    {
        pending.count += static_cast<uint32_t>(vertex_count);
        pending.bytes += vertex_bytes;
        return 0;
    }
    const auto draws = Flush(cmd);
    pending.pipeline = pipeline;
    pending.layout = layout;
    pending.descriptors = descriptors;
    pending.indices = indices;
    pending.buffer = buffer;
    pending.offset = offset;
    pending.bytes = vertex_bytes;
    pending.count = static_cast<uint32_t>(vertex_count);
    pending.push_size = push_size;
    std::memcpy(pending.push.data(), push, push_size);
    return draws;
}

void FrameScheduler::Initialize(const DeviceResources& device, uint32_t queue_family)
{
    if (command_pool_) throw StateError("Frame resources are already initialized");

    FrameScheduler next;
    next.command_pool_.SetDeleter({device.GetDevice()});
    VkCommandPoolCreateInfo pool_ci{};
    pool_ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_ci.queueFamilyIndex = queue_family;
    Check(vkCreateCommandPool(device.GetDevice(), &pool_ci, nullptr, next.command_pool_.Put()), "Cannot create the command pool");
    VkCommandBufferAllocateInfo cb_ci{};
    cb_ci.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cb_ci.commandPool = next.command_pool_;
    cb_ci.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cb_ci.commandBufferCount = 1;
    for (auto& slot : next.slots_)
    {
        slot.command_buffer.SetDeleter({device.GetDevice(), next.command_pool_});
        Check(vkAllocateCommandBuffers(device.GetDevice(), &cb_ci, slot.command_buffer.Put()), "Cannot allocate the command buffers");
    }

    VkFenceCreateInfo fence_ci{};
    fence_ci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence_ci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VkSemaphoreCreateInfo sem_ci{};
    sem_ci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (auto& slot : next.slots_)
    {
        slot.fence.SetDeleter({device.GetDevice()});
        slot.image_available.SetDeleter({device.GetDevice()});
        Check(vkCreateFence(device.GetDevice(), &fence_ci, nullptr, slot.fence.Put()), "Cannot create the frame fence");
        Check(vkCreateSemaphore(device.GetDevice(), &sem_ci, nullptr, slot.image_available.Put()), "Cannot create the image available semaphore");

        next.ReplaceVertexBuffer(device, slot, kInitialVertexCapacity);
    }

    *this = std::move(next);
}

void FrameScheduler::PrepareSlot(VkDevice device)
{
    cleanup_.RequireUsable("Frame");
    auto& slot = GetRecordingSlot();
    if (slot.needs_sync_rebuild)
    {
        RebuildSync(device, slot);
        slot.needs_sync_rebuild = false;
    }
    WaitAndRecycle(device);
}

void FrameScheduler::BeginRecording()
{
    cleanup_.RequireUsable("Frame");
    const auto cmd = GetRecordingSlot().command_buffer.Get();
    Check(vkResetCommandBuffer(cmd, 0), "Cannot reset the command buffer");
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    Check(vkBeginCommandBuffer(cmd, &begin), "Cannot begin the command buffer");
    phase_ = Phase::BeforeRenderPass;
}

void FrameScheduler::BeginPass(const VkRenderPassBeginInfo& pass, PixelSize size)
{
    const VkCommandBuffer command_buffer = GetRecordingSlot().command_buffer;
    vkCmdBeginRenderPass(command_buffer, &pass, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{};
    viewport.width = static_cast<float>(size.width);
    viewport.height = static_cast<float>(size.height);
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);

    resolution_ = {viewport.width, viewport.height};
    geometry_.Reset(pass.renderArea);
    vertex_cursor_ = 0;
    phase_ = Phase::InRenderPass;
    GetRecordingSlot().needs_sync_rebuild = false;
}

void FrameScheduler::SetScissor(VkRect2D scissor)
{
    stats_.recorded_draws += geometry_.SetScissor(GetRecordingSlot().command_buffer, scissor);
}

GeometrySlice FrameScheduler::AllocateVertices(const DeviceResources& device, const void* data, std::size_t bytes)
{
    auto& slot = GetRecordingSlot();
    const VkDeviceSize aligned = (vertex_cursor_ + 3) & ~VkDeviceSize(3);
    if (aligned + bytes > slot.vertex_buffer.capacity)
    {
        VkDeviceSize size = std::max<VkDeviceSize>(aligned + bytes, slot.vertex_buffer.capacity * 2);
        ReplaceVertexBuffer(device, slot, std::max(size, kInitialVertexCapacity));
        // Writing restarts at zero after replacing the vertex buffer; vertices recorded earlier remain in the old buffer.
        vertex_cursor_ = 0;
    }

    const VkDeviceSize offset = (vertex_cursor_ + 3) & ~VkDeviceSize(3);
    memcpy((char*)slot.vertex_buffer.mapped + offset, data, bytes);
    vertex_cursor_ = offset + bytes;
    return {slot.vertex_buffer.buffer.Get(), offset};
}

void FrameScheduler::QueueGeometry(VkPipeline pipeline, VkPipelineLayout layout, const DrawDescriptorSets& descriptors, VkBuffer buffer,
                                   VkDeviceSize offset, VkDeviceSize bytes, uint32_t count, const void* push, uint32_t push_size,
                                   GeometrySlice indices)
{
    stats_.recorded_draws += geometry_.QueueGeometry(GetRecordingSlot().command_buffer, pipeline, layout, descriptors, buffer, offset, bytes, count,
                                                     push, push_size, indices);
}

void FrameScheduler::FlushGeometry()
{
    stats_.recorded_draws += geometry_.Flush(GetRecordingSlot().command_buffer);
}

void FrameScheduler::RetainResource(const std::shared_ptr<void>& resource)
{
    GetRecordingSlot().retained_resources.insert(resource);
}

void FrameScheduler::EndPass()
{
    vkCmdEndRenderPass(GetRecordingSlot().command_buffer);
    phase_ = Phase::AfterRenderPass;
}

void FrameScheduler::RecordPresentationCopy(uint64_t pixels) noexcept
{
    stats_.presentation_copy_pixels += pixels;
}

VkResult FrameScheduler::EndRecording()
{
    const auto result = vkEndCommandBuffer(GetRecordingSlot().command_buffer);
    phase_ = Phase::RecordingEnded;

    if (result != VK_SUCCESS) GetRecordingSlot().needs_sync_rebuild = true;

    return result;
}

void FrameScheduler::Submit(VkDevice device, VkQueue queue, const VkSubmitInfo& info)
{
    // Reset the fence only just before submitting, so an aborted recording never waits on a signal that will not arrive.
    auto& slot = GetRecordingSlot();
    const VkFence fence = slot.fence.Get();
    const auto reset = vkResetFences(device, 1, &fence);
    if (reset != VK_SUCCESS)
    {
        slot.needs_sync_rebuild = true;
        Check(reset, "Cannot reset the frame fence");
    }
    const auto result = vkQueueSubmit(queue, 1, &info, fence);
    if (result != VK_SUCCESS)
    {
        slot.needs_sync_rebuild = true;
        Check(result, "Cannot submit the frame");
    }
    CompleteSubmission();
}

void FrameScheduler::CompleteSubmission() noexcept
{
    phase_ = Phase::Idle;
    recording_slot_ = (recording_slot_ + 1) % kFramesInFlight;
}

bool FrameScheduler::AbortRecording(DeviceResources& device) noexcept
{
    if (phase_ == Phase::Idle) return false;

    if (!device.IsLost())
    {
        if (phase_ == Phase::InRenderPass) EndPass();

        if (phase_ == Phase::BeforeRenderPass || phase_ == Phase::AfterRenderPass)
        {
            cleanup_.end_result = EndRecording();
            device.ObserveResult(cleanup_.end_result);
        }
    }
    geometry_.Discard();
    phase_ = Phase::Idle;
    GetRecordingSlot().needs_sync_rebuild = true;
    return true;
}

void FrameScheduler::MarkSlotForSyncRecovery() noexcept
{
    GetRecordingSlot().needs_sync_rebuild = true;
}

void FrameScheduler::RebuildSync(VkDevice device, FrameSlot& slot)
{
    // Create both synchronization objects first, then overwrite the original frame slot so a failure leaves the old state diagnosable.
    FenceOwner next_fence({device});
    SemaphoreOwner next_semaphore({device});
    VkFenceCreateInfo fence_ci{};
    fence_ci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence_ci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    Check(vkCreateFence(device, &fence_ci, nullptr, next_fence.Put()), "Cannot rebuild the frame fence");
    VkSemaphoreCreateInfo sem_ci{};
    sem_ci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    Check(vkCreateSemaphore(device, &sem_ci, nullptr, next_semaphore.Put()), "Cannot rebuild the image available semaphore");
    slot.fence = std::move(next_fence);
    slot.image_available = std::move(next_semaphore);
}

void FrameScheduler::WaitAndRecycle(VkDevice device)
{
    auto& slot = GetRecordingSlot();
    const VkFence frame_fence = slot.fence.Get();
    Check(vkWaitForFences(device, 1, &frame_fence, VK_TRUE, UINT64_MAX), "Cannot wait for the frame fence");

    Recycle(slot);
}

void FrameScheduler::Recycle(FrameSlot& slot)
{
    slot.retired_vertex_buffers.clear();
    slot.retained_resources.clear();
}

void FrameScheduler::ReplaceVertexBuffer(const DeviceResources& device, FrameSlot& slot, VkDeviceSize size)
{
    BufferAllocation allocation =
        CreateBuffer(device.GetPhysicalDevice(), device.GetDevice(), size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    if (slot.vertex_buffer.buffer != VK_NULL_HANDLE) slot.retired_vertex_buffers.push_back(std::move(slot.vertex_buffer));

    slot.vertex_buffer = std::move(allocation);
}

bool FrameScheduler::IsActive() const noexcept
{
    return phase_ == Phase::InRenderPass || phase_ == Phase::AfterRenderPass || phase_ == Phase::RecordingEnded;
}

bool FrameScheduler::IsInvalid() const noexcept
{
    return cleanup_.HasFailed();
}

FrameScheduler::FrameSlot& FrameScheduler::GetRecordingSlot() noexcept
{
    return slots_[recording_slot_];
}

uint32_t FrameScheduler::GetCurrentSlot() const noexcept
{
    return recording_slot_;
}

VkCommandBuffer FrameScheduler::GetCommandBuffer(uint32_t slot) const noexcept
{
    return slots_[slot].command_buffer.Get();
}

VkSemaphore FrameScheduler::GetImageAvailable(uint32_t slot) const noexcept
{
    return slots_[slot].image_available.Get();
}

Vec2 FrameScheduler::GetResolution() const noexcept
{
    return resolution_;
}

Canvas::Stats FrameScheduler::GetStats() const noexcept
{
    return stats_;
}

const CommandCleanup& FrameScheduler::GetCleanup() const noexcept
{
    return cleanup_;
}

SwapchainResources::SwapchainResources(bool transparent) : transparent_(transparent) {}

VkSurfaceKHR SwapchainResources::GetSurface() const noexcept
{
    return surface_.handle.Get();
}

VkExtent2D SwapchainResources::GetExtent() const noexcept
{
    return swapchain_extent_;
}

const ImageAttachment& SwapchainResources::GetCanvas() const
{
    return canvas_;
}

bool SwapchainResources::CanRedrawRegion() const noexcept
{
    return canvas_valid_;
}

void SwapchainResources::InvalidateCanvas() noexcept
{
    canvas_valid_ = false;
}

VkImage SwapchainResources::GetCurrentImage() const
{
    return swapchain_.images[image_index_].image;
}

VkSemaphore SwapchainResources::GetRenderFinished() const
{
    return swapchain_.images[image_index_].render_finished.Get();
}

void SwapchainResources::RequestRebuild() noexcept
{
    swapchain_dirty_ = true;
}

void SwapchainResources::MarkFrameRecordingStarted(VkResult acquire_result) noexcept
{
    swapchain_dirty_ = false;
    surface_extent_check_pending_ = acquire_result == VK_SUBOPTIMAL_KHR;
}

void SwapchainResources::SetPresentMode(VkPresentModeKHR mode) noexcept
{
    present_mode_ = mode;
}

void SwapchainResources::AttachWindow(VkInstance instance, GLFWwindow* window)
{
    if (!window || instance == VK_NULL_HANDLE) throw StateError("Cannot attach to a window without an instance");

    surface_.Attach(instance, window, transparent_);
    RequestRebuild();
}

void SwapchainResources::SetDrawableSize(PixelSize size)
{
    if (size.width == drawable_size_.width && size.height == drawable_size_.height) return;

    drawable_size_ = size;
    InvalidateCanvas();
    RequestRebuild();
    surface_.SetDrawableSize(size);
}

VkResult SwapchainResources::Acquire(VkDevice device, VkSemaphore available)
{
    const auto result = vkAcquireNextImageKHR(device, swapchain_.handle, UINT64_MAX, available, VK_NULL_HANDLE, &image_index_);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) RequestRebuild();

    return result;
}

FrameResult SwapchainResources::Present(VkQueue queue, bool full_frame)
{
    const VkSemaphore finished = GetRenderFinished();
    const VkSwapchainKHR chain = swapchain_.handle.Get();
    VkPresentInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    info.waitSemaphoreCount = 1;
    info.pWaitSemaphores = &finished;
    info.swapchainCount = 1;
    info.pSwapchains = &chain;
    info.pImageIndices = &image_index_;
    const VkResult result = vkQueuePresentKHR(queue, &info);
    if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
    {
        canvas_valid_ = full_frame || canvas_valid_;

        if (result == VK_SUBOPTIMAL_KHR) surface_extent_check_pending_ = true;

        return FrameResult::Submitted;
    }

    InvalidateCanvas();
    RequestRebuild();

    if (result != VK_ERROR_OUT_OF_DATE_KHR) Check(result, "Cannot present the frame");

    return FrameResult::NeedsFullRedraw;
}

static VkExtent2D ChooseSwapchainExtent(const VkSurfaceCapabilitiesKHR& caps, PixelSize drawable_size)
{
#ifdef _WIN32
    if (caps.currentExtent.width != UINT32_MAX) return caps.currentExtent;
#endif
    // Live-resize notifications can arrive before Core Animation updates the layer bounds, so use the latest content area physical size.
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

static std::optional<VkCompositeAlphaFlagBitsKHR> ChooseCompositeAlpha(const VkSurfaceCapabilitiesKHR& caps, bool transparent)
{
    constexpr std::array transparent_preference{VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
                                                VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR};
    constexpr std::array opaque_preference{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                                           VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};
#ifdef _WIN32
    // A premultiplied canvas needs alpha composition when presented through the desktop compositor.
    if (transparent)
    {
        if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) return VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;

        if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;

        throw SurfaceError("The Win32 surface has no compatible transparent composition mode");
    }
#endif
    const auto* preferred = &opaque_preference;

    if (transparent) preferred = &transparent_preference;

    for (const auto mode : *preferred)
    {
        if (caps.supportedCompositeAlpha & mode) return mode;
    }
    return std::nullopt;
}

bool SwapchainResources::PrepareForAcquire(DeviceResources& resources, VkQueue queue, VkRenderPass render_pass)
{
    if (drawable_size_.width <= 0 || drawable_size_.height <= 0) return false;

    const bool rebuild_required = swapchain_dirty_ || !swapchain_.handle;

    if (!rebuild_required && !surface_extent_check_pending_) return true;

    if (!surface_.handle) throw SurfaceError("Cannot create a swapchain without a surface");

    VkSurfaceCapabilitiesKHR caps{};
    Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(resources.GetPhysicalDevice(), surface_.handle, &caps), "Cannot query the surface capabilities");

    if (caps.maxImageExtent.width == 0 || caps.maxImageExtent.height == 0) return false;

    const VkExtent2D extent = ChooseSwapchainExtent(caps, drawable_size_);

    if (!extent.width || !extent.height) return false;

    // MoltenVK can report suboptimal when the layer's natural size differs from the drawable; rebuilding at the same size does not help.
    if (rebuild_required || extent.width != swapchain_extent_.width || extent.height != swapchain_extent_.height)
    {
        RebuildSwapchain(resources, queue, render_pass, caps, extent);
    }

    swapchain_dirty_ = false;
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

void SwapchainResources::RebuildSwapchain(DeviceResources& resources, VkQueue queue, VkRenderPass render_pass, const VkSurfaceCapabilitiesKHR& caps,
                                          VkExtent2D extent)
{
    const VkDevice device = resources.GetDevice();
    const VkResult wait_result = vkQueueWaitIdle(queue);
    resources.ObserveResult(wait_result);
    Check(wait_result, "Cannot wait for the window queue");

    const auto composite = ChooseCompositeAlpha(caps, transparent_);

    if (!composite) throw SurfaceError("The surface supports no composite alpha mode");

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
    create_info.compositeAlpha = *composite;
    create_info.presentMode = present_mode_;
    create_info.clipped = VK_TRUE;
    create_info.oldSwapchain = swapchain_.handle;

    Swapchain next_swapchain;
    next_swapchain.handle.SetDeleter({device});
    try
    {
        Check(vkCreateSwapchainKHR(device, &create_info, nullptr, next_swapchain.handle.Put()), "Cannot create the swapchain");
        surface_.OnSwapchainCreated();
        const auto images = GetSwapchainImages(device, next_swapchain.handle);

        VkSemaphoreCreateInfo semaphore_info{};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        next_swapchain.images.resize(images.size());
        for (std::size_t i = 0; i < images.size(); ++i)
        {
            auto& entry = next_swapchain.images[i];
            entry.image = images[i];
            entry.render_finished.SetDeleter({device});
            Check(vkCreateSemaphore(device, &semaphore_info, nullptr, entry.render_finished.Put()), "Cannot create a render finished semaphore");
        }

        if (canvas_extent_.width != extent.width || canvas_extent_.height != extent.height)
        {
            auto next_canvas = CreateColorAttachment(resources, extent, render_pass);
            std::swap(canvas_, next_canvas);
            canvas_extent_ = extent;
            InvalidateCanvas();
        }

        // Everything is ready; after the swap the local object releases the replaced resources.
        std::swap(swapchain_, next_swapchain);
        swapchain_extent_ = extent;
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
