#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/graphics_device.hpp>

#include "vulkan_context.hpp"
#include "vulkan_shared_resources.hpp"
#include "vulkan_state.hpp"

namespace vk_window_lib
{
namespace
{
/** @brief Vulkan resources shared on the main thread; recreated by the next window after the last one releases them. */
std::weak_ptr<VulkanSharedResources> shared_vulkan_resources;
uint64_t next_device_generation = 1;
}

std::shared_ptr<VulkanSharedResources> VulkanContext::ResolveSharedResources(const GraphicsDevice& requested)
{
    if (requested.IsValid())
    {
        if (!requested.IsUsable()) throw Error("The requested graphics device is not usable");

        return requested.shared_;
    }

    auto resources = shared_vulkan_resources.lock();

    if (resources && resources->GetStatus() == GraphicsDeviceStatus::Ready) return resources;

    auto created = std::make_shared<VulkanSharedResources>();
    created->generation = next_device_generation++;
    return created;
}

// The first window creates the instance, device, pipelines, and descriptors; later windows reuse the same backend resources.
VulkanContext::VulkanContext(void* native_window, bool transparent, bool vsync, const GraphicsDevice& requested)
    : state_(std::make_unique<VulkanContextState>(ResolveSharedResources(requested), transparent))
{
    auto& state = *state_;
    auto& shared = *state.shared;
    auto& device = *shared.device_resources;
    const bool create_device = device.GetDevice() == VK_NULL_HANDLE;

    if (create_device) device.CreateInstance();

    // Each window still needs its own Metal surface.
    auto& swapchain = state.swapchain_resources;
    const VkInstance instance = device.GetHandles().instance;
    swapchain.AttachWindow(instance, native_window);
    const VkSurfaceKHR surface = swapchain.GetSurface();

    if (create_device)
    {
        const auto [physical, queue_family, mode] = SelectPresentationDevice(instance, surface, vsync);
        swapchain.SetPresentMode(mode);
        device.CreateDevice(physical, queue_family);
        device.CreateFontDescriptors();
        shared.InitializeUploads();
        shared.pipelines.Initialize(device.GetDevice(), kCanvasFormat, device.GetHandles().font_set_layout);
    }
    else
    {
        // A reused device must also support presentation to the new window's surface.
        swapchain.SetPresentMode(ChoosePresentMode(device.GetPhysicalDevice(), device.GetHandles().queue_family, surface, vsync));
    }
    state.SetQueue(device.AcquireQueue(surface));
    state.frames.Initialize(device, state.GetQueueFamily());
    shared_vulkan_resources = state.shared;
}

VulkanContextState::VulkanContextState(std::shared_ptr<VulkanSharedResources> resources, bool transparent)
    : shared(std::move(resources)), swapchain_resources(transparent)
{
}

VulkanContextState::~VulkanContextState()
{
    if (queue_)
    {
        auto& device = *shared->device_resources;
        device.ObserveResult(vkQueueWaitIdle(queue_.queue));
        device.ReleaseQueue(queue_);
    }
}

void VulkanContextState::SetQueue(QueueLease lease) noexcept
{
    if (queue_)
    {
        auto& device = *shared->device_resources;
        device.ObserveResult(vkQueueWaitIdle(queue_.queue));
        device.ReleaseQueue(queue_);
    }
    queue_ = lease;
}

bool VulkanContextState::IsUsable() const noexcept
{
    return queue_ && shared->GetStatus() == GraphicsDeviceStatus::Ready && !frames.IsInvalid();
}

void VulkanContextState::RequireUsable() const
{
    frames.GetCleanup().RequireUsable("Frame");
    shared->uploads.RequireUsable();

    if (!queue_) throw Error("The window has no usable Vulkan queue");

    if (shared->GetStatus() != GraphicsDeviceStatus::Ready) throw Error("Vulkan device is unusable; recreate the context");
}

VulkanContext::~VulkanContext() = default;

GraphicsDevice VulkanContext::GetGraphicsDevice() const
{
    return GraphicsDevice(state_->shared);
}

FontRenderer& VulkanContext::AcquireFont(std::string_view path, const FontConfig& config)
{
    state_->RequireUsable();
    return state_->shared->AcquireFont(path, config);
}

FontRenderer* VulkanContext::FindFont(std::string_view path, const FontConfig& config) const
{
    return state_->shared->FindFont(path, config);
}

void VulkanContext::SetDrawableSize(PixelSize size)
{
    state_->swapchain_resources.SetDrawableSize(size);
}

void VulkanContext::InvalidateCanvas() noexcept
{
    state_->swapchain_resources.InvalidateCanvas();
}

bool VulkanContext::IsUsable() const noexcept
{
    return state_->IsUsable();
}

PixelSize VulkanContext::GetPixelSize() const
{
    const auto extent = state_->swapchain_resources.GetExtent();
    return {static_cast<int>(extent.width), static_cast<int>(extent.height)};
}

bool VulkanContext::NeedsPresentationRetry() const
{
    return state_->swapchain_resources.NeedsRetry();
}

RenderStats VulkanContext::GetRenderStats() const
{
    const auto frame_stats = state_->frames.GetStats();
    const auto upload_stats = state_->shared->uploads.GetStats();
    RenderStats stats;
    stats.recorded_draws = frame_stats.recorded_draws;
    stats.texture_upload_bytes = upload_stats.uploaded_bytes;
    stats.upload_submissions = upload_stats.submissions;
    stats.upload_wait_ms = upload_stats.wait_ms;
    stats.presentation_copy_pixels = frame_stats.presentation_copy_pixels;
    return stats;
}

/** @brief Handles retryable acquisition results and propagates other errors. */
static bool HasAcquiredSwapchainImage(VkResult result)
{
    if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) return true;

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_TIMEOUT || result == VK_NOT_READY) return false;

    Check(result, "Cannot acquire the swapchain image");
    return false;
}

std::optional<PixelRegion> VulkanContext::BeginFrame(std::optional<FramebufferRect> requested)
try
{
    VulkanContextState& s = *state_;
    s.RequireUsable();

    if (s.frames.IsActive()) throw UsageError("BeginFrame called while a frame is active");

    const PipelineSet pipelines = s.shared->pipelines.GetPipelines();
    auto& swapchain = s.swapchain_resources;
    auto& device = *s.shared->device_resources;

    if (requested && !swapchain.CanRedrawRegion()) return std::nullopt;

    if (!swapchain.PrepareForAcquire(device, s.GetQueue(), pipelines.render_pass)) return std::nullopt;

    const auto extent = swapchain.GetExtent();
    const auto size = GetPixelSize();
    PixelRegion region{0, 0, size.width, size.height};
    VkImageLayout previous_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (requested)
    {
        if (!swapchain.CanRedrawRegion()) return std::nullopt;

        region = ToClippedPixelRegion(*requested, size);

        if (region.width == 0 || region.height == 0) return std::nullopt;

        previous_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
    const uint32_t frame_slot = s.frames.GetCurrentSlot();
    s.frames.PrepareSlot(device.GetDevice());

    const VkResult acquire_result = swapchain.Acquire(device.GetDevice(), s.frames.GetImageAvailable(frame_slot));

    if (!HasAcquiredSwapchainImage(acquire_result)) return std::nullopt;

    // Register the recovery requirement immediately after acquisition; the swapchain and semaphore still need handling if recording cannot begin.
    s.frames.MarkSlotForSyncRecovery();
    swapchain.RequestRebuild();
    s.frames.BeginRecording();
    s.frames.SetResolution({static_cast<float>(extent.width), static_cast<float>(extent.height)});

    const auto& canvas = swapchain.GetCanvas();
    // Wait for the previous frame to finish its color writes and presentation-copy reads before this frame writes the shared canvas.
    TransitionImage(s.frames.GetCommandBuffer(frame_slot), canvas.image, previous_layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);

    const VkClearValue clear{};
    VkRenderPassBeginInfo pass{};
    pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    pass.renderPass = pipelines.render_pass;
    pass.framebuffer = canvas.framebuffer;
    pass.renderArea = ToVulkanRect(region);
    pass.clearValueCount = 1;
    pass.pClearValues = &clear;
    s.frames.BeginPass(pass, extent);

    swapchain.MarkFrameRecordingStarted(acquire_result);
    return region;
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

void VulkanContext::SubmitFrame(const DrawList& list)
{
    if (!state_->frames.IsActive()) throw UsageError("Drawing requires an active frame");

    try
    {
        SubmitActiveFrame(list);
    }
    catch (...)
    {
        state_->shared->device_resources->ObserveException(std::current_exception());
        AbortFrame();
        state_->frames.GetCleanup().Rethrow("Frame");
    }
}

static void RecordPresentationBlit(VkCommandBuffer cmd, const SwapchainResources& swapchain, FrameScheduler& frames)
{
    // Wait for the color writes and transition the linear canvas to transfer source for the full-frame presentation copy.
    const VkImage source = swapchain.GetCanvas().image;
    TransitionImage(cmd, source, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

    const VkImage target = swapchain.GetCurrentImage();
    TransitionImage(cmd, target, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

    const auto extent = swapchain.GetExtent();
    VkImageBlit blit{};
    blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    blit.dstSubresource = blit.srcSubresource;
    blit.srcOffsets[1] = {static_cast<int32_t>(extent.width), static_cast<int32_t>(extent.height), 1};
    blit.dstOffsets[1] = blit.srcOffsets[1];
    frames.RecordPresentationCopy(uint64_t(extent.width) * extent.height);
    // The same-size copy is encoded directly into the swapchain's sRGB format without interpolated scaling.
    vkCmdBlitImage(cmd, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);

    TransitionImage(cmd, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
}

void VulkanContext::SubmitActiveFrame(const DrawList& list)
{
    VulkanContextState& state = *state_;
    state.RequireUsable();

    auto& frames = state.frames;
    auto& swapchain = state.swapchain_resources;
    const uint32_t frame_slot = frames.GetCurrentSlot();
    const VkCommandBuffer cmd = frames.GetCommandBuffer(frame_slot);
    ExecuteDrawList(list);
    frames.FlushGeometry();
    frames.EndPass();
    RecordPresentationBlit(cmd, swapchain, frames);

    const VkResult end_result = frames.EndRecording();
    if (end_result != VK_SUCCESS)
    {
        swapchain.RequestRebuild();
        Check(end_result, "Cannot end the command buffer");
    }

    const VkSemaphore image_available = frames.GetImageAvailable(frame_slot);
    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    const VkSemaphore render_finished = swapchain.GetRenderFinished();

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &image_available;
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &render_finished;

    const auto& device = *state.shared->device_resources;
    const VkQueue queue = state.GetQueue();
    try
    {
        frames.Submit(device.GetDevice(), queue, submit);
    }
    catch (...)
    {
        swapchain.RequestRebuild();
        throw;
    }

    swapchain.Present(queue);
}

void VulkanContext::AbortFrame() noexcept
{
    VulkanContextState& s = *state_;
    const bool aborted = s.frames.AbortRecording(*s.shared->device_resources);

    if (aborted && s.IsUsable()) s.swapchain_resources.RequestRebuild();
}
}
