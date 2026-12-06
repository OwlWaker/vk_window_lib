#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/graphics_device.hpp>

#include "texture.hpp"
#include "geometry.hpp"
#include "runtime.hpp"
#include "vulkan/context.hpp"
#include "vulkan/device.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"
#include "vulkan/presentation.hpp"

namespace vk_window_lib
{
// Owns shared backend resources plus the window-specific swapchain and frame slots in dependency order.
struct VulkanContextState
{

    // Retains the shared resources and initializes the window's swapchain state.
    explicit VulkanContextState(std::shared_ptr<VulkanSharedResources> resources, bool transparent);
    // Waits for the device to stop, then destroys resources in reverse member order.
    ~VulkanContextState();

    // Refuses further recording on a failed device, frame, or upload state.
    void RequireUsable() const;

    // Checks whether the device and both command recording states can still be reused.
    bool IsUsable() const noexcept;
    // Owns the shared backend resources; destroyed last.
    const std::shared_ptr<VulkanSharedResources> shared;
    // Surface, presentable images, and linear canvas. Frame slots are destroyed before them.
    SwapchainResources swapchain_resources;
    // Window frame slots using the shared upload context.
    FrameScheduler frames;
    std::shared_ptr<VulkanTexture> target;
};

std::shared_ptr<VulkanSharedResources> VulkanContext::ResolveSharedResources(Runtime& runtime, const GraphicsDevice& requested)
{
    if (requested.IsValid())
    {
        if (requested.GetStatus() == GraphicsDevice::Status::Lost) Check(VK_ERROR_DEVICE_LOST, "The requested graphics device was lost");

        if (!requested.IsUsable()) throw DeviceUnavailableError("The requested graphics device is not usable");

        return detail::DeviceAccess::Get(requested);
    }

    auto resources = runtime.AcquireSharedVulkanResources();

    if (resources && resources->GetStatus() == GraphicsDevice::Status::Ready) return resources;

    return std::make_shared<VulkanSharedResources>(runtime.NextDeviceGeneration());
}

// The first window creates the instance, device, pipelines, and descriptors; later windows reuse the same backend resources.
VulkanContext::VulkanContext(void* native_window, bool transparent, bool vsync, const GraphicsDevice& requested, Runtime& runtime)
    : state_(std::make_unique<VulkanContextState>(ResolveSharedResources(runtime, requested), transparent))
{
    auto& state = *state_;
    auto& shared = *state.shared;
    auto& device = *shared.device_resources;
    const bool create_device = device.GetDevice() == VK_NULL_HANDLE;

    if (create_device) device.CreateInstance();

    // Each window still needs its own Metal surface.
    auto& swapchain = state.swapchain_resources;
    const VkInstance instance = device.GetInstance();
    swapchain.AttachWindow(instance, native_window);
    const VkSurfaceKHR surface = swapchain.GetSurface();

    if (create_device)
    {
        const auto [physical, queue_family, mode] = SelectPresentationDevice(instance, surface, vsync);
        swapchain.SetPresentMode(mode);
        device.CreateDevice(physical, queue_family);
        device.CreateFontDescriptors();
        shared.InitializeUploads();
        shared.pipelines.Initialize(device.GetDevice(), kCanvasFormat, device.GetFontSetLayout());
    }
    else
    {
        // A reused device must also support presentation to the new window's surface.
        swapchain.SetPresentMode(ChoosePresentMode(device.GetPhysicalDevice(), device.GetSharedQueueFamily(), surface, vsync));
    }
    state.frames.Initialize(device, device.GetSharedQueueFamily());
    runtime.PublishSharedVulkanResources(state.shared);
}

VulkanContextState::VulkanContextState(std::shared_ptr<VulkanSharedResources> resources, bool transparent)
    : shared(std::move(resources)), swapchain_resources(transparent)
{
}

VulkanContextState::~VulkanContextState()
{
    auto& device = *shared->device_resources;
    if (const auto queue = device.GetSharedQueue()) device.ObserveResult(vkQueueWaitIdle(queue));
}

bool VulkanContextState::IsUsable() const noexcept
{
    return shared->GetStatus() == GraphicsDevice::Status::Ready && !frames.IsInvalid();
}

void VulkanContextState::RequireUsable() const
{
    if (shared->device_resources->IsLost()) Check(VK_ERROR_DEVICE_LOST, "Vulkan device was lost; recreate the context");

    frames.GetCleanup().RequireUsable("Frame");
    shared->uploads.RequireUsable();

    if (shared->GetStatus() != GraphicsDevice::Status::Ready) throw DeviceUnavailableError("Vulkan device is unusable; recreate the context");
}

VulkanContext::~VulkanContext() = default;

GraphicsDevice VulkanContext::GetDevice() const
{
    return detail::DeviceAccess::Make(state_->shared);
}

VulkanSharedResources& VulkanContext::GetSharedResources()
{
    return *state_->shared;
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

PixelSize VulkanContext::GetCanvasSize() const
{
    if (state_->target) return state_->target->size;

    const auto extent = state_->swapchain_resources.GetExtent();
    return {static_cast<int>(extent.width), static_cast<int>(extent.height)};
}

Canvas::Stats VulkanContext::GetRenderStats() const
{
    return state_->frames.GetStats();
}

// Handles retryable acquisition results and propagates other errors.
static bool HasAcquiredSwapchainImage(VkResult result)
{
    if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) return true;

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_TIMEOUT || result == VK_NOT_READY) return false;

    Check(result, "Cannot acquire the swapchain image");
    return false;
}

static void BeginColorPass(VulkanContextState& state, const ImageAttachment& attachment, PixelRegion region, PixelSize size)
{
    const VkClearValue clear{};
    VkRenderPassBeginInfo pass{};
    pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    pass.renderPass = state.shared->pipelines.GetRenderPass();
    pass.framebuffer = attachment.framebuffer;
    pass.renderArea = ToVulkanRect(region);
    pass.clearValueCount = 1;
    pass.pClearValues = &clear;
    state.frames.BeginPass(pass, size);
}

PixelRegion VulkanContext::BeginTextureFrame(const std::shared_ptr<VulkanTexture>& target)
try
{
    auto& state = *state_;
    state.RequireUsable();

    if (!target) throw TextureUsageError("RedrawTexture requires a valid texture");

    if (target->device_owner != state.shared->device_resources) throw DeviceMismatchError("Render texture belongs to another device");

    if (!target->attachment.framebuffer) throw TextureUsageError("RedrawTexture requires a render texture");

    if (target->recording) throw TextureUsageError("The render texture already has an active writer");

    auto& frames = state.frames;
    frames.PrepareSlot(state.shared->device_resources->GetDevice());
    state.target = target;
    target->recording = true;
    frames.BeginRecording();
    frames.RetainResource(target);
    const auto cmd = frames.GetCommandBuffer(frames.GetCurrentSlot());
    TransitionImage(cmd, target->attachment.image, target->layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
    const PixelRegion region{0, 0, target->size.width, target->size.height};
    BeginColorPass(state, target->attachment, region, target->size);
    return region;
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

Canvas::RegionRedrawResult VulkanContext::BeginFrame(std::optional<FramebufferRect> requested, PixelRegion& region)
try
{
    VulkanContextState& s = *state_;
    s.RequireUsable();

    if (s.frames.IsActive()) throw StateError("BeginFrame called while a frame is active");

    const VkRenderPass render_pass = s.shared->pipelines.GetRenderPass();
    auto& swapchain = s.swapchain_resources;
    auto& device = *s.shared->device_resources;

    if (!swapchain.PrepareForAcquire(device, device.GetSharedQueue(), render_pass)) return Canvas::RegionRedrawResult::Retry;

    const PixelSize size = GetCanvasSize();
    region = {0, 0, size.width, size.height};
    VkImageLayout previous_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (requested)
    {
        region = ToClippedPixelRegion(*requested, size);

        if (region.width == 0 || region.height == 0) return Canvas::RegionRedrawResult::Empty;

        if (!swapchain.CanRedrawRegion()) return Canvas::RegionRedrawResult::NeedsFullRedraw;

        previous_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
    const uint32_t frame_slot = s.frames.GetCurrentSlot();
    s.frames.PrepareSlot(device.GetDevice());

    const VkResult acquire_result = swapchain.Acquire(device.GetDevice(), s.frames.GetImageAvailable(frame_slot));

    if (!HasAcquiredSwapchainImage(acquire_result)) return Canvas::RegionRedrawResult::Retry;

    // Register the recovery requirement immediately after acquisition; the swapchain and semaphore still need handling if recording cannot begin.
    s.frames.MarkSlotForSyncRecovery();
    swapchain.RequestRebuild();
    s.frames.BeginRecording();

    const auto& canvas = swapchain.GetCanvas();
    // Wait for the previous frame to finish its color writes and presentation-copy reads before this frame writes the shared canvas.
    TransitionImage(s.frames.GetCommandBuffer(frame_slot), canvas.image, previous_layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);

    BeginColorPass(s, canvas, region, size);

    swapchain.MarkFrameRecordingStarted(acquire_result);
    return Canvas::RegionRedrawResult::Started;
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

Canvas::PresentResult VulkanContext::SubmitFrame(std::span<const DrawCommand> commands, bool full_frame)
{
    if (!state_->frames.IsActive()) throw StateError("Drawing requires an active frame");

    try
    {
        return SubmitActiveFrame(commands, full_frame);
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

Canvas::PresentResult VulkanContext::SubmitActiveFrame(std::span<const DrawCommand> commands, bool full_frame)
{
    VulkanContextState& state = *state_;
    state.RequireUsable();

    auto& frames = state.frames;
    auto& swapchain = state.swapchain_resources;
    const uint32_t frame_slot = frames.GetCurrentSlot();
    const VkCommandBuffer cmd = frames.GetCommandBuffer(frame_slot);
    ExecuteDrawList(commands);
    frames.FlushGeometry();
    frames.EndPass();
    const auto& device = *state.shared->device_resources;
    const VkQueue queue = device.GetSharedQueue();
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    if (state.target)
    {
        TransitionImage(cmd, state.target->attachment.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_SHADER_READ_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        Check(frames.EndRecording(), "Cannot end the render texture command buffer");
        frames.Submit(device.GetDevice(), queue, submit);
        state.target->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        state.target->recording = false;
        state.target.reset();
        return Canvas::PresentResult::Presented;
    }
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

    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &image_available;
    submit.pWaitDstStageMask = &wait_stage;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &render_finished;

    try
    {
        frames.Submit(device.GetDevice(), queue, submit);
    }
    catch (...)
    {
        swapchain.RequestRebuild();
        throw;
    }

    return swapchain.Present(queue, full_frame);
}

void VulkanContext::AbortFrame() noexcept
{
    VulkanContextState& s = *state_;
    const bool aborted = s.frames.AbortRecording(*s.shared->device_resources);
    if (s.target)
    {
        s.target->recording = false;
        s.target.reset();
        return;
    }

    if (aborted)
    {
        // A cancelled recording may have changed only part of the canvas, so a later partial redraw cannot use it as a base.
        s.swapchain_resources.InvalidateCanvas();

        if (s.IsUsable()) s.swapchain_resources.RequestRebuild();
    }
}

static Vec4 ToVulkanColor(LinearColor color)
{
    return {color.r, color.g, color.b, color.a};
}

static Vec4 ToVulkanRadii(Canvas::CornerRadii radii)
{
    // Converts the public clockwise order into the quadrant order expected by the shader.
    return {radii.bottom_right, radii.top_right, radii.bottom_left, radii.top_left};
}

template <class Vertex, std::size_t Extent, class Uniform>
static void DrawGeometry(VulkanContextState& s, VkPipeline pipeline, VkPipelineLayout layout, VkDescriptorSet descriptor,
                         std::span<const Vertex, Extent> vertices, const Uniform& uniform)
{
    static_assert(std::is_trivially_copyable_v<Vertex> && std::is_trivially_copyable_v<Uniform>);

    if (vertices.empty()) return;

    if (vertices.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw ArgumentError("Too many vertices in a single draw");

    const auto allocation = s.frames.AllocateVertices(*s.shared->device_resources, vertices.data(), vertices.size_bytes());
    s.frames.QueueGeometry(pipeline, layout, descriptor, allocation.buffer, allocation.offset, vertices.size_bytes(),
                           static_cast<uint32_t>(vertices.size()), &uniform, sizeof(uniform));
}

static void DrawShapeGeometry(VulkanContextState& s, const std::array<ShapeVertex, 4>& corners, const ShapeUniform& uniform)
{
    const ShapeVertex vertices[]{corners[0], corners[1], corners[2], corners[0], corners[2], corners[3]};
    const auto& pipelines = s.shared->pipelines;
    DrawGeometry(s, pipelines.GetShapePipeline(), pipelines.GetShapeLayout(), VK_NULL_HANDLE, std::span{vertices}, uniform);
}

static void Draw(VulkanContextState& s, const RectCommand& command)
{
    const Rect rect = command.rect;

    if (rect.w <= 0.0f || rect.h <= 0.0f) return;

    const ShapeUniform uniform{.resolution = s.frames.GetResolution(),
                               .rect_pos = {rect.x, rect.y},
                               .rect_size = {rect.w, rect.h},
                               .radius = ToVulkanRadii(command.radii),
                               .color = ToVulkanColor(command.color),
                               .border_color = ToVulkanColor(command.border),
                               .border_width = command.border_width};

    DrawShapeGeometry(s, command.corners, uniform);
}

static void Draw(VulkanContextState& s, const ShadowCommand& command)
{
    const Rect rect = command.rect;

    if (command.spread <= 0.0f) return;

    const ShapeUniform uniform{.resolution = s.frames.GetResolution(),
                               .rect_pos = {rect.x, rect.y},
                               .rect_size = {rect.w, rect.h},
                               .radius = ToVulkanRadii(command.radii),
                               .color = ToVulkanColor(command.color),
                               .shadow_spread = command.spread,
                               .mode = ShapeMode::Shadow};

    DrawShapeGeometry(s, command.corners, uniform);
}

static void Draw(VulkanContextState& s, const LineCommand& command)
{
    if (command.thickness <= 0.0f) return;

    const ShapeUniform uniform{.resolution = s.frames.GetResolution(),
                               .color = ToVulkanColor(command.color),
                               .line_p0 = {command.from.x, command.from.y},
                               .line_p1 = {command.to.x, command.to.y},
                               .thickness = command.thickness,
                               .mode = ShapeMode::Line};

    DrawShapeGeometry(s, command.corners, uniform);
}

static void Draw(VulkanContextState& s, const TextCommand& command)
{
    if (!command.texture || command.vertices.empty()) return;

    if (command.texture->device_owner != s.shared->device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    const TextUniform uniform{.resolution = s.frames.GetResolution(), .text_color = ToVulkanColor(command.color)};
    const auto& pipelines = s.shared->pipelines;
    s.frames.RetainResource(command.texture);
    DrawGeometry(s, pipelines.GetFontPipeline(), pipelines.GetFontLayout(), command.texture->set.Get(), std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const TextureCommand& command)
{
    if (!command.texture) return;

    if (command.texture->device_owner != s.shared->device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    if (command.texture->set.Get() == VK_NULL_HANDLE) throw TextureUsageError("Texture has no sampler descriptor");

    const TextUniform uniform{.resolution = s.frames.GetResolution(),
                              .use_nearest = static_cast<float>(command.nearest),
                              .premultiplied = static_cast<float>(command.texture->attachment.framebuffer.Get() != VK_NULL_HANDLE),
                              .text_color = ToVulkanColor(command.tint)};

    const auto& pipelines = s.shared->pipelines;
    s.frames.RetainResource(command.texture);
    DrawGeometry(s, pipelines.GetTexturePipeline(), pipelines.GetFontLayout(), command.texture->set.Get(), std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const ShaderCommand& command)
{
    const ShaderUniform uniform{.target_size = s.frames.GetResolution(),
                                .premultiplied = static_cast<float>(command.texture->attachment.framebuffer.Get() != VK_NULL_HANDLE),
                                .padding = 0,
                                .parameters = command.parameters};
    s.frames.RetainResource(command.shader);
    s.frames.RetainResource(command.texture);
    DrawGeometry(s, command.shader->pipeline.Get(), s.shared->pipelines.GetFontLayout(), command.texture->set.Get(), std::span{command.vertices},
                 uniform);
}

static void Draw(VulkanContextState& s, const MeshCommand& command)
{
    if (command.vertices.size() % 3 != 0) throw ArgumentError("Invalid triangle mesh size");

    CoverageUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.color = ToVulkanColor(command.color);
    const auto& pipelines = s.shared->pipelines;
    DrawGeometry(s, pipelines.GetCoveragePipeline(), pipelines.GetShapeLayout(), VK_NULL_HANDLE, std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const ClearCommand& command)
{
    VkClearRect clear_rect{};
    clear_rect.rect = ToVulkanRect(command.region);
    clear_rect.baseArrayLayer = 0;
    clear_rect.layerCount = 1;
    VkClearAttachment attachment{};
    attachment.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    attachment.colorAttachment = 0;
    attachment.clearValue.color = {{0.0f, 0.0f, 0.0f, 0.0f}};
    // Emit the pending batched draws first, then clear the pixels to preserve call order.
    s.frames.FlushGeometry();
    vkCmdClearAttachments(s.frames.GetCommandBuffer(s.frames.GetCurrentSlot()), 1, &attachment, 1, &clear_rect);
}

void VulkanContext::ExecuteDrawList(std::span<const DrawCommand> commands)
{
    VulkanContextState& s = *state_;
    for (const auto& command : commands)
    {
        std::visit(
            [&](const auto& payload) {
                if constexpr (!std::is_same_v<std::decay_t<decltype(payload)>, ClearCommand>)
                {
                    if (command.scissor.width <= 0 || command.scissor.height <= 0) return;

                    s.frames.SetScissor(ToVulkanRect(command.scissor));
                }
                Draw(s, payload);
            },
            command.payload);
    }
}

static std::uint8_t LinearToSrgb(float value)
{
    value = std::clamp(value, 0.0f, 1.0f);
    if (value <= 0.0031308f) return static_cast<std::uint8_t>(value * 12.92f * 255.0f + 0.5f);

    return static_cast<std::uint8_t>((1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f);
}

std::vector<std::uint8_t> VulkanContext::ReadPixels(PixelRegion region) const
try
{
    VulkanContextState& s = *state_;
    s.RequireUsable();

    if (s.frames.IsActive()) throw StateError("ReadPixels requires an idle window");

    auto& swapchain = s.swapchain_resources;

    if (!swapchain.CanRedrawRegion()) throw StateError("ReadPixels requires a presented frame");

    if (!PixelRegionFits(region, GetCanvasSize())) throw ArgumentError("ReadPixels region exceeds the canvas");

    auto& device_resources = *s.shared->device_resources;
    const VkDevice device = device_resources.GetDevice();
    const VkQueue queue = device_resources.GetSharedQueue();
    Check(vkQueueWaitIdle(queue), "Cannot wait for the window queue before reading pixels");

    const VkDeviceSize bytes = VkDeviceSize(region.width) * VkDeviceSize(region.height) * 8;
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

    // A presented canvas stays in transfer-source layout after the presentation blit.
    const auto& canvas = swapchain.GetCanvas();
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
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}
}
