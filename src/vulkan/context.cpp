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
#include "vulkan/frame_scheduler.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"
#include "vulkan/presentation.hpp"

namespace vk_window_lib
{
// Owns shared backend resources plus the window presenter and frame slots in dependency order.
struct VulkanContextState
{

    // Retains the shared resources and holds them until its window and frame resources have been released.
    explicit VulkanContextState(std::shared_ptr<VulkanSharedResources> resources);
    // Waits for the device to stop, then destroys resources in reverse member order.
    ~VulkanContextState();

    // Refuses further recording on a failed device, frame, or upload state.
    void RequireUsable() const;

    // Checks whether the device and both command recording states can still be reused.
    bool IsUsable() const noexcept;
    FrameResult SubmitTextureFrame();

    // Owns the shared backend resources; destroyed last.
    const std::shared_ptr<VulkanSharedResources> shared;
    // Surface, presentable images, and linear canvas. Frame slots are destroyed before them.
    std::unique_ptr<WindowPresenter> presenter;
    // Window frame slots using the shared upload context.
    FrameScheduler frames;
    std::shared_ptr<VulkanTexture> texture_target;
};

std::shared_ptr<VulkanSharedResources> VulkanContext::ResolveSharedResources(Runtime& runtime, const GraphicsDevice& requested)
{
    if (requested.IsValid())
    {
        if (requested.GetStatus() == GraphicsDevice::Status::Lost) Check(VK_ERROR_DEVICE_LOST, "The requested graphics device was lost");

        if (!requested.IsUsable()) throw DeviceUnavailableError("The requested graphics device is not usable");

        return detail::DeviceAccess::Get(requested);
    }

    std::shared_ptr<VulkanSharedResources> resources = runtime.AcquireSharedVulkanResources();

    if (resources && resources->GetStatus() == GraphicsDevice::Status::Ready) return resources;

    return std::make_shared<VulkanSharedResources>(runtime.NextDeviceGeneration());
}

// The first window creates the instance, device, pipelines, and descriptors; later windows reuse the same backend resources.
VulkanContext::VulkanContext(GLFWwindow* window, WindowPresentationPath path, bool vsync, const GraphicsDevice& requested, Runtime& runtime)
    : state_(std::make_unique<VulkanContextState>(ResolveSharedResources(runtime, requested)))
{
    VulkanContextState& state = *state_;
    VulkanSharedResources& shared = *state.shared;
    DeviceResources& device = *shared.device_resources;
    const bool create_device = device.GetDevice() == VK_NULL_HANDLE;

    if (create_device) device.CreateInstance();

    if (!window || !device.GetInstance()) throw StateError("Cannot attach to a window without an instance");

    state.presenter = CreateWindowPresenter(device, window, path, vsync);
    if (create_device)
    {
        device.CreateFontDescriptors();
        shared.InitializeUploads();
        shared.pipelines.Initialize(device.GetDevice(), kCanvasFormat, device.GetFontSetLayout());
    }
    state.frames.Initialize(device, device.GetSharedQueueFamily());
    runtime.PublishSharedVulkanResources(state.shared);
}

VulkanContextState::VulkanContextState(std::shared_ptr<VulkanSharedResources> resources) : shared(std::move(resources)) {}

VulkanContextState::~VulkanContextState()
{
    DeviceResources& device = *shared->device_resources;
    if (const VkQueue queue = device.GetSharedQueue()) device.ObserveResult(vkQueueWaitIdle(queue));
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
    state_->presenter->SetDrawableSize(size);
}

void VulkanContext::InvalidateCanvas() noexcept
{
    state_->presenter->InvalidateCanvas();
}

bool VulkanContext::IsUsable() const noexcept
{
    return state_->IsUsable();
}

PixelSize VulkanContext::GetCanvasSize() const
{
    if (state_->texture_target) return state_->texture_target->size;

    return GetWindowCanvasSize();
}

PixelSize VulkanContext::GetWindowCanvasSize() const
{
    const VkExtent2D extent = state_->presenter->GetExtent();
    return {static_cast<int>(extent.width), static_cast<int>(extent.height)};
}

Canvas::Stats VulkanContext::GetRenderStats() const
{
    return state_->frames.GetStats();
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
    VulkanContextState& state = *state_;
    state.RequireUsable();

    if (!target) throw StateError("Render requires a valid render texture");

    if (target->device_owner != state.shared->device_resources) throw DeviceMismatchError("Render texture belongs to another device");

    if (!target->attachment.framebuffer) throw StateError("Render requires a texture with a framebuffer");

    if (target->pending_reads != 0) throw StateError("An unsubmitted frame is sampling the render texture");

    if (target->recording) throw StateError("The render texture already has an active writer");

    FrameScheduler& frames = state.frames;
    frames.PrepareSlot(state.shared->device_resources->GetDevice());
    state.texture_target = target;
    target->recording = true;
    frames.BeginRecording();
    frames.RetainResource(target);
    const VkCommandBuffer cmd = frames.GetCommandBuffer(frames.GetCurrentSlot());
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

FrameResult VulkanContextState::SubmitTextureFrame()
{
    const VkCommandBuffer cmd = frames.GetCommandBuffer(frames.GetCurrentSlot());
    TransitionImage(cmd, texture_target->attachment.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_SHADER_READ_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    Check(frames.EndRecording(), "Cannot end the render texture command buffer");

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    const DeviceResources& device = *shared->device_resources;
    frames.Submit(device.GetDevice(), device.GetSharedQueue(), submit);
    texture_target->layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    texture_target->recording = false;
    texture_target.reset();
    return FrameResult::Submitted;
}

BeginFrameResult VulkanContext::BeginWindowFrame(std::optional<FramebufferRect> requested, PixelRegion& region)
try
{
    VulkanContextState& s = *state_;
    s.RequireUsable();

    if (s.frames.IsActive()) throw StateError("BeginFrame called while a frame is active");

    const VkRenderPass render_pass = s.shared->pipelines.GetRenderPass();
    WindowPresenter& presenter = *s.presenter;
    DeviceResources& device = *s.shared->device_resources;

    if (!presenter.Prepare(device, render_pass)) return BeginFrameResult::Retry;

    const PixelSize size = GetWindowCanvasSize();
    region = {0, 0, size.width, size.height};
    VkImageLayout previous_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (requested)
    {
        region = ToClippedPixelRegion(*requested, size);

        if (region.width == 0 || region.height == 0) return BeginFrameResult::Empty;

        if (!presenter.CanRedrawRegion()) return BeginFrameResult::NeedsFullRedraw;

        previous_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
    const uint32_t frame_slot = s.frames.GetCurrentSlot();
    s.frames.PrepareSlot(device.GetDevice());

    if (!presenter.BeginRecording(device, s.frames)) return BeginFrameResult::Retry;

    const ImageAttachment& canvas = presenter.GetCanvas();
    // Wait for the previous frame to finish its color writes and presentation-copy reads before this frame writes the shared canvas.
    TransitionImage(s.frames.GetCommandBuffer(frame_slot), canvas.image, previous_layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);

    BeginColorPass(s, canvas, region, size);
    return BeginFrameResult::Started;
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

FrameResult VulkanContext::SubmitFrame(std::span<const DrawCommand> commands, bool full_frame)
{
    VulkanContextState& state = *state_;
    FrameScheduler& frames = state.frames;

    if (!frames.IsActive()) throw StateError("Drawing requires an active frame");

    try
    {
        state.RequireUsable();
        ExecuteDrawList(commands);
        frames.FlushGeometry();
        frames.EndPass();

        if (state.texture_target) return state.SubmitTextureFrame();

        return state.presenter->Submit(*state.shared->device_resources, frames, full_frame);
    }
    catch (...)
    {
        state.shared->device_resources->ObserveException(std::current_exception());
        AbortFrame();
        frames.GetCleanup().Rethrow("Frame");
    }
}

void VulkanContext::AbortFrame() noexcept
{
    VulkanContextState& s = *state_;
    const bool aborted = s.frames.AbortRecording(*s.shared->device_resources);
    if (s.texture_target)
    {
        s.texture_target->recording = false;
        s.texture_target.reset();
        return;
    }

    if (aborted)
    {
        // A cancelled recording may have changed only part of the canvas, so a later partial redraw cannot use it as a base.
        s.presenter->InvalidateCanvas();

        if (s.IsUsable()) s.presenter->RequestRebuild();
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

    const GeometrySlice allocation = s.frames.AllocateVertices(*s.shared->device_resources, vertices.data(), vertices.size_bytes());
    GeometrySlice index_slice;
    std::uint32_t count = static_cast<std::uint32_t>(vertices.size());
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
    const PipelineResources& pipelines = s.shared->pipelines;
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
                               .segments = command.segments,
                               .line_p0 = {command.from.x, command.from.y},
                               .line_p1 = {command.to.x, command.to.y},
                               .thickness = command.thickness,
                               .mode = ShapeMode::Line,
                               .control1 = {command.control1.x, command.control1.y},
                               .control2 = {command.control2.x, command.control2.y}};

    DrawShapeGeometry(s, command.corners, uniform, blend);
}

static void Draw(VulkanContextState& s, const TextCommand& command, Canvas::BlendMode blend)
{
    if (!command.texture || command.vertices.empty()) return;

    if (command.texture->device_owner != s.shared->device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    const TextUniform uniform{.resolution = s.frames.GetResolution(), .text_color = ToVulkanColor(command.color)};
    const PipelineResources& pipelines = s.shared->pipelines;
    s.frames.RetainResource(command.texture);
    DrawGeometry(s, pipelines.GetFontPipeline(blend), pipelines.GetFontLayout(), {command.texture->set.Get()}, std::span{command.vertices}, uniform);
}

// Preserve the original interpolation. Linear filtering needs a half-texel inset, while nearest sampling
// may use every texel touched by a fractional crop, including partially covered edge texels.
static Vec2 TextureBounds(bool nearest, float origin, float length, int extent)
{
    if (nearest)
    {
        const float first = (std::floor(origin) + 0.5f) / extent;
        return Vec2{first, std::max(first, (std::ceil(origin + length) - 0.5f) / extent)};
    }
    const float inset = std::min(0.5f, length * 0.5f);
    const float first = (origin + inset) / extent;
    return Vec2{first, std::max(first, (origin + length - inset) / extent)};
}

static TextUniform TextureUniform(Vec2 resolution, PixelSize size, const std::optional<PixelRect>& source, bool nearest = false)
{
    TextUniform uniform{.resolution = resolution, .use_nearest = static_cast<float>(nearest)};
    if (!source || (source->width == size.width && source->height == size.height)) return uniform;

    const Vec2 u = TextureBounds(nearest, source->x, source->width, size.width);
    const Vec2 v = TextureBounds(nearest, source->y, source->height, size.height);
    uniform.restrict_source = 1;
    uniform.uv_bounds = {u.x, v.x, u.y, v.y};
    return uniform;
}

static void Draw(VulkanContextState& s, const TextureCommand& command, Canvas::BlendMode blend)
{
    if (!command.texture) return;

    if (command.texture->device_owner != s.shared->device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    if (command.texture->set.Get() == VK_NULL_HANDLE) throw GraphicsError("Texture has no sampler descriptor");

    TextUniform uniform = TextureUniform(s.frames.GetResolution(), command.texture->size, command.source_pixels, command.nearest);
    uniform.text_color = ToVulkanColor(command.tint);

    const PipelineResources& pipelines = s.shared->pipelines;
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
        const std::shared_ptr<VulkanTexture>& texture = command.textures[i];
        descriptors[i] = texture->set.Get();

        s.frames.RetainResource(texture);
    }
    s.frames.RetainResource(command.shader);
    DrawGeometry(s, command.shader->pipeline.Get(blend), s.shared->pipelines.GetFontLayout(), descriptors, std::span{command.vertices}, uniform);
}

static void Draw(VulkanContextState& s, const ColoredMeshCommand& command, Canvas::BlendMode blend)
{
    const PipelineResources& pipelines = s.shared->pipelines;
    const std::shared_ptr<VulkanTexture>& texture = command.texture;
    const TextUniform uniform = TextureUniform(s.frames.GetResolution(), texture->size, command.source_pixels);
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
    const PipelineResources& pipelines = s.shared->pipelines;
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
    for (const DrawCommand& command : commands)
    {
        std::visit(
            [&]<class Payload>(const Payload& payload) {
                if constexpr (!std::is_same_v<Payload, ClearCommand>)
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

    WindowPresenter& presenter = *s.presenter;

    if (!presenter.CanRedrawRegion()) throw StateError("ReadPixels requires a presented frame");

    if (!PixelRegionFits(region, GetWindowCanvasSize())) throw ArgumentError("ReadPixels region exceeds the canvas");

    return ReadImagePixels(*s.shared->device_resources, presenter.GetCanvas().image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, region);
}
catch (const VulkanError& error)
{
    state_->shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}
}
