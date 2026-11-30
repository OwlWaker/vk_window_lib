#include <cstddef>
#include <cstdint>
#include <limits>

#include "draw_list.hpp"
#include "vulkan_context.hpp"
#include "vulkan_shared_resources.hpp"
#include "vulkan_state.hpp"

namespace vk_window_lib
{
static Vec4 ToVulkanColor(LinearColor color)
{
    return {color.r, color.g, color.b, color.a};
}

static Vec4 ToVulkanRadii(CornerRadii radii)
{
    // Converts the public clockwise order into the quadrant order expected by the shader.
    return {radii.bottom_right, radii.top_right, radii.bottom_left, radii.top_left};
}

static void DrawGeometry(VulkanContextState& s, VkPipeline pipeline, VkPipelineLayout layout, VkDescriptorSet descriptor, const void* vertices,
                         std::size_t vertex_bytes, int vertex_count, const void* push, uint32_t push_size)
{
    s.RequireUsable();

    if (!s.frames.IsActive()) throw UsageError("Drawing requires an active frame");

    if (vertex_count <= 0 || !vertices) return;

    const auto allocation = s.frames.AllocateVertices(*s.shared->device_resources, vertices, vertex_bytes);

    s.frames.QueueGeometry(pipeline, layout, descriptor, allocation.buffer, allocation.offset, vertex_bytes, static_cast<uint32_t>(vertex_count),
                           push, push_size);
}

static void DrawShapeGeometry(VulkanContextState& s, const ShapeVertex* vertices, std::size_t vertex_bytes, int vertex_count,
                              const ShapeUniform& uniform)
{
    const PipelineSet pipelines = s.shared->pipelines.GetPipelines();
    DrawGeometry(s, pipelines.shape_pipeline, pipelines.shape_layout, VK_NULL_HANDLE, vertices, vertex_bytes, vertex_count, &uniform,
                 sizeof(uniform));
}

static ShapeVertex MakeShapeVertex(const Transform2D& transform, Point local)
{
    const auto screen = transform.ToTransformed(local);
    return {local.x, local.y, screen.x, screen.y};
}

static void FillShapeVertices(ShapeVertex (&vertices)[6], const Transform2D& transform, Rect coverage)
{
    const auto corners = GetRectCorners(coverage);
    vertices[0] = MakeShapeVertex(transform, corners[0]);
    vertices[1] = MakeShapeVertex(transform, corners[1]);
    vertices[2] = MakeShapeVertex(transform, corners[2]);
    vertices[3] = vertices[0];
    vertices[4] = vertices[2];
    vertices[5] = MakeShapeVertex(transform, corners[3]);
}

static void DrawRectCommand(VulkanContextState& s, const DrawCommand& command)
{
    const Rect rect = command.rect;

    if (rect.w <= 0.0f || rect.h <= 0.0f) return;

    ShapeUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.rect_pos = {rect.x, rect.y};
    uniform.rect_size = {rect.w, rect.h};
    uniform.radius = ToVulkanRadii(command.radii);
    uniform.color = ToVulkanColor(command.color);
    uniform.border_color = ToVulkanColor(command.border);
    uniform.border_width = command.border_width;
    uniform.mode = ShapeMode::Rect;

    ShapeVertex vertices[6];
    FillShapeVertices(vertices, command.transform, command.coverage_bounds);
    DrawShapeGeometry(s, vertices, sizeof(vertices), 6, uniform);
}

static void DrawShadowCommand(VulkanContextState& s, const DrawCommand& command)
{
    const Rect rect = command.rect;

    if (command.spread <= 0.0f) return;

    ShapeUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.rect_pos = {rect.x, rect.y};
    uniform.rect_size = {rect.w, rect.h};
    uniform.radius = ToVulkanRadii(command.radii);
    uniform.color = ToVulkanColor(command.color);
    uniform.shadow_spread = command.spread;
    uniform.mode = ShapeMode::Shadow;

    ShapeVertex vertices[6];
    FillShapeVertices(vertices, command.transform, command.coverage_bounds);
    DrawShapeGeometry(s, vertices, sizeof(vertices), 6, uniform);
}

static void DrawLineCommand(VulkanContextState& s, const DrawCommand& command)
{
    if (command.thickness <= 0.0f) return;

    ShapeUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.color = ToVulkanColor(command.color);
    uniform.line_p0 = {command.from.x, command.from.y};
    uniform.line_p1 = {command.to.x, command.to.y};
    uniform.thickness = command.thickness;
    uniform.mode = ShapeMode::Line;

    ShapeVertex vertices[6];
    FillShapeVertices(vertices, command.transform, command.coverage_bounds);
    DrawShapeGeometry(s, vertices, sizeof(vertices), 6, uniform);
}

static void DrawTextCommand(VulkanContextState& s, const DrawCommand& command)
{
    if (!command.texture || command.text_vertices.empty()) return;

    if (command.texture->device_owner != s.shared->device_resources) throw UsageError("Texture belongs to a different Vulkan device");

    if (command.text_vertices.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw UsageError("Too many vertices in a single draw");
    }

    TextUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.text_color = ToVulkanColor(command.color);
    const PipelineSet pipelines = s.shared->pipelines.GetPipelines();
    s.frames.RetainTexture(command.texture);
    DrawGeometry(s, pipelines.font_pipeline, pipelines.font_layout, command.texture->set.Get(), command.text_vertices.data(),
                 command.text_vertices.size() * sizeof(TextureVertex), static_cast<int>(command.text_vertices.size()), &uniform, sizeof(uniform));
}

static void DrawTextureCommand(VulkanContextState& s, const DrawCommand& command)
{
    if (!command.texture) return;

    if (command.texture->device_owner != s.shared->device_resources) throw UsageError("Texture belongs to a different Vulkan device");

    if (command.texture->set.Get() == VK_NULL_HANDLE) throw UsageError("Texture has no sampler descriptor");

    TextUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.text_color = ToVulkanColor(command.tint);

    if (command.nearest) uniform.use_nearest = 1.0f;

    const PipelineSet pipelines = s.shared->pipelines.GetPipelines();
    s.frames.RetainTexture(command.texture);
    DrawGeometry(s, pipelines.texture_pipeline, pipelines.font_layout, command.texture->set.Get(), command.texture_quad.data(),
                 sizeof(command.texture_quad), 6, &uniform, sizeof(uniform));
}

static void DrawMeshCommand(VulkanContextState& s, const DrawCommand& command)
{
    if (command.mesh.empty()) return;

    if (command.mesh.size() % 3 != 0 || command.mesh.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw UsageError("Invalid triangle mesh size");
    }
    CoverageUniform uniform{};
    uniform.resolution = s.frames.GetResolution();
    uniform.color = ToVulkanColor(command.color);
    const PipelineSet pipelines = s.shared->pipelines.GetPipelines();
    DrawGeometry(s, pipelines.coverage_pipeline, pipelines.shape_layout, VK_NULL_HANDLE, command.mesh.data(),
                 command.mesh.size() * sizeof(CoverageVertex), static_cast<int>(command.mesh.size()), &uniform, sizeof(uniform));
}

static void ClearCommand(VulkanContextState& s, PixelRegion region)
{
    VkClearRect clear_rect{};
    clear_rect.rect = ToVulkanRect(region);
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

void VulkanContext::ExecuteDrawList(const DrawList& list)
{
    VulkanContextState& s = *state_;
    s.RequireUsable();
    for (const auto& command : list.GetCommands())
    {
        if (command.op == DrawOp::Clear)
        {
            ClearCommand(s, command.clear_region);
            continue;
        }
        if (command.scissor.width <= 0 || command.scissor.height <= 0) continue;

        s.frames.SetScissor(ToVulkanRect(command.scissor));
        switch (command.op)
        {
        case DrawOp::Clear: break;
        case DrawOp::Rect: DrawRectCommand(s, command); break;
        case DrawOp::Shadow: DrawShadowCommand(s, command); break;
        case DrawOp::Line: DrawLineCommand(s, command); break;
        case DrawOp::Text: DrawTextCommand(s, command); break;
        case DrawOp::Mesh: DrawMeshCommand(s, command); break;
        case DrawOp::Texture: DrawTextureCommand(s, command); break;
        }
    }
}
}
