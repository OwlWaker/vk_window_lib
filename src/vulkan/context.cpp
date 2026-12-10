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
VulkanContext::VulkanContext(GLFWwindow* window, bool transparent, bool vsync, const GraphicsDevice& requested, Runtime& runtime)
    : state_(std::make_unique<VulkanContextState>(ResolveSharedResources(runtime, requested), transparent))
{
    auto& state = *state_;
    auto& shared = *state.shared;
    auto& device = *shared.device_resources;
    const bool create_device = device.GetDevice() == VK_NULL_HANDLE;

    if (create_device) device.CreateInstance();

    // Each window still needs its own presentation surface.
    auto& swapchain = state.swapchain_resources;
    const VkInstance instance = device.GetInstance();
    swapchain.AttachWindow(instance, window);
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

    return GetWindowCanvasSize();
}

PixelSize VulkanContext::GetWindowCanvasSize() const
{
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

    if (!target) throw StateError("Render requires a valid render texture");

    if (target->device_owner != state.shared->device_resources) throw DeviceMismatchError("Render texture belongs to another device");

    if (!target->attachment.framebuffer) throw StateError("Render requires a texture with a framebuffer");

    if (target->pending_reads != 0) throw StateError("An unsubmitted frame is sampling the render texture");

    if (target->recording) throw StateError("The render texture already has an active writer");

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

BeginFrameResult VulkanContext::BeginFrame(std::optional<FramebufferRect> requested, PixelRegion& region)
try
{
    VulkanContextState& s = *state_;
    s.RequireUsable();

    if (s.frames.IsActive()) throw StateError("BeginFrame called while a frame is active");

    const VkRenderPass render_pass = s.shared->pipelines.GetRenderPass();
    auto& swapchain = s.swapchain_resources;
    auto& device = *s.shared->device_resources;

    if (!swapchain.PrepareForAcquire(device, device.GetSharedQueue(), render_pass)) return BeginFrameResult::Retry;

    const PixelSize size = GetCanvasSize();
    region = {0, 0, size.width, size.height};
    VkImageLayout previous_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (requested)
    {
        region = ToClippedPixelRegion(*requested, size);

        if (region.width == 0 || region.height == 0) return BeginFrameResult::Empty;

        if (!swapchain.CanRedrawRegion()) return BeginFrameResult::NeedsFullRedraw;

        previous_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
    const uint32_t frame_slot = s.frames.GetCurrentSlot();
    s.frames.PrepareSlot(device.GetDevice());

    const VkResult acquire_result = swapchain.Acquire(device.GetDevice(), s.frames.GetImageAvailable(frame_slot));

    if (!HasAcquiredSwapchainImage(acquire_result)) return BeginFrameResult::Retry;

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
    return BeginFrameResult::Started;
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

FrameResult VulkanContext::SubmitFrame(std::span<const DrawCommand> commands, bool full_frame)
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

FrameResult VulkanContext::SubmitActiveFrame(std::span<const DrawCommand> commands, bool full_frame)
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
        return FrameResult::Submitted;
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
static void DrawGeometry(VulkanContextState& s, VkPipeline pipeline, VkPipelineLayout layout, const DrawDescriptorSets& descriptors,
                         std::span<const Vertex, Extent> vertices, const Uniform& uniform, std::span<const std::uint32_t> indices = {})
{
    static_assert(std::is_trivially_copyable_v<Vertex> && std::is_trivially_copyable_v<Uniform>);

    if (vertices.empty()) return;

    if (vertices.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw ArgumentError("Too many vertices in a single draw");

    const auto allocation = s.frames.AllocateVertices(*s.shared->device_resources, vertices.data(), vertices.size_bytes());
    GeometrySlice index_slice;
    auto count = static_cast<std::uint32_t>(vertices.size());
    if (!indices.empty())
    {
        index_slice = s.frames.AllocateVertices(*s.shared->device_resources, indices.data(), indices.size_bytes());
        count = static_cast<std::uint32_t>(indices.size());
    }
    s.frames.QueueGeometry(pipeline, layout, descriptors, allocation.buffer, allocation.offset, vertices.size_bytes(), count, &uniform,
                           sizeof(uniform), index_slice);
}

static void DrawShapeGeometry(VulkanContextState& s, const std::array<ShapeVertex, 4>& corners, const ShapeUniform& uniform, Canvas::BlendMode blend)
{
    const ShapeVertex vertices[]{corners[0], corners[1], corners[2], corners[0], corners[2], corners[3]};
    const auto& pipelines = s.shared->pipelines;
    DrawGeometry(s, pipelines.GetShapePipeline(blend), pipelines.GetShapeLayout(), {}, std::span{vertices}, uniform);
}

static void Draw(VulkanContextState& s, const RectCommand& command, Canvas::BlendMode blend)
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

    DrawShapeGeometry(s, command.corners, uniform, blend);
}

static void Draw(VulkanContextState& s, const LineCommand& command, Canvas::BlendMode blend)
{
    if (command.thickness <= 0.0f) return;

    const ShapeUniform uniform{.resolution = s.frames.GetResolution(),
                               .color = ToVulkanColor(command.color),
                               .line_p0 = {command.from.x, command.from.y},
                               .line_p1 = {command.to.x, command.to.y},
                               .thickness = command.thickness,
                               .mode = ShapeMode::Line};

    DrawShapeGeometry(s, command.corners, uniform, blend);
}

static void Draw(VulkanContextState& s, const TextCommand& command, Canvas::BlendMode blend)
{
    if (!command.texture || command.vertices.empty()) return;

    if (command.texture->device_owner != s.shared->device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    const TextUniform uniform{.resolution = s.frames.GetResolution(), .text_color = ToVulkanColor(command.color)};
    const auto& pipelines = s.shared->pipelines;
    s.frames.RetainResource(command.texture);
    DrawGeometry(s, pipelines.GetFontPipeline(blend), pipelines.GetFontLayout(), {command.texture->set.Get()}, std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const TextureCommand& command, Canvas::BlendMode blend)
{
    if (!command.texture) return;

    if (command.texture->device_owner != s.shared->device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    if (command.texture->set.Get() == VK_NULL_HANDLE) throw GraphicsError("Texture has no sampler descriptor");

    const TextUniform uniform{.resolution = s.frames.GetResolution(),
                              .use_nearest = static_cast<float>(command.nearest),
                              .premultiplied = static_cast<float>(command.texture->attachment.framebuffer.Get() != VK_NULL_HANDLE),
                              .text_color = ToVulkanColor(command.tint)};

    const auto& pipelines = s.shared->pipelines;
    s.frames.RetainResource(command.texture);
    DrawGeometry(s, pipelines.GetTexturePipeline(blend), pipelines.GetFontLayout(), {command.texture->set.Get()}, std::span{command.vertices},
                 uniform);
}

static void Draw(VulkanContextState& s, const ShaderCommand& command, Canvas::BlendMode blend)
{
    DrawDescriptorSets descriptors{};
    ShaderUniform uniform{.target_size = s.frames.GetResolution(), .parameters = command.parameters};
    for (std::size_t i = 0; i < descriptors.size(); ++i)
    {
        const auto& texture = command.textures[i];
        descriptors[i] = texture->set.Get();

        if (texture->attachment.framebuffer) uniform.premultiplied_sources |= 1u << i;

        s.frames.RetainResource(texture);
    }
    uniform.premultiplied = static_cast<float>(uniform.premultiplied_sources & 1u);
    s.frames.RetainResource(command.shader);
    DrawGeometry(s, command.shader->pipeline.Get(blend), s.shared->pipelines.GetFontLayout(), descriptors, std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const ColoredMeshCommand& command, Canvas::BlendMode blend)
{
    const auto& pipelines = s.shared->pipelines;
    const auto& texture = command.texture;
    const TextUniform uniform{.resolution = s.frames.GetResolution(),
                              .premultiplied = static_cast<float>(texture->attachment.framebuffer.Get() != VK_NULL_HANDLE)};
    s.frames.RetainResource(texture);
    DrawGeometry(s, pipelines.GetMeshPipeline(blend), pipelines.GetFontLayout(), {texture->set.Get()}, std::span{command.vertices}, uniform,
                 command.indices);
}

static void Draw(VulkanContextState& s, const MeshCommand& command, Canvas::BlendMode blend)
{
    if (command.vertices.size() % 3 != 0) throw ArgumentError("Invalid triangle mesh size");

    CoverageUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.color = ToVulkanColor(command.color);
    const auto& pipelines = s.shared->pipelines;
    DrawGeometry(s, pipelines.GetCoveragePipeline(blend), pipelines.GetShapeLayout(), {}, std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const ClearCommand& command, Canvas::BlendMode)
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
                Draw(s, payload, command.blend);
            },
            command.payload);
    }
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

    return ReadImagePixels(*s.shared->device_resources, swapchain.GetCanvas().image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 8, region);
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}
}
