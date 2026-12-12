#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <vk_window_lib/errors.hpp>

#include "color.hpp"
#include "geometry.hpp"
#include "text.hpp"
#include "texture.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"
#include "window.hpp"

namespace vk_window_lib
{
static float GetMaxCornerRadius(Rect rect)
{
    return std::max(0.0f, std::min(rect.w, rect.h) * 0.5f);
}

static void ClampRadii(Rect rect, Canvas::CornerRadii& radii)
{
    const float max_r = GetMaxCornerRadius(rect);
    radii.top_left = fminf(fmaxf(radii.top_left, 0.0f), max_r);
    radii.top_right = fminf(fmaxf(radii.top_right, 0.0f), max_r);
    radii.bottom_right = fminf(fmaxf(radii.bottom_right, 0.0f), max_r);
    radii.bottom_left = fminf(fmaxf(radii.bottom_left, 0.0f), max_r);
}

static LinearColor ToLinearColor(Color color)
{
    return {ToLinearChannel(color.r), ToLinearChannel(color.g), ToLinearChannel(color.b), color.a};
}

static double GetCoveragePadding(const Transform2D& transform)
{
    if (transform.IsIdentity()) return 1.0;

    Transform2D inverse;

    if (!transform.TryInvert(inverse)) return 1.0;

    // Converts one target pixel of antialiasing padding into the primitive's local space using the inverse transform.
    return std::max(std::abs(double(inverse.m00)) + std::abs(double(inverse.m01)), std::abs(double(inverse.m10)) + std::abs(double(inverse.m11)));
}

static std::array<ShapeVertex, 4> GetCoverageVertices(const Transform2D& transform, double left, double top, double right, double bottom,
                                                      double padding)
{
    const Rect bounds{ToTransformFloat(left - padding), ToTransformFloat(top - padding), ToTransformFloat(right - left + 2 * padding),
                      ToTransformFloat(bottom - top + 2 * padding)};
    const std::array<Point, 4> corners = GetRectCorners(bounds);
    std::array<ShapeVertex, 4> vertices;
    // Convert and validate the expanded geometry before recording the command.
    for (std::size_t index = 0; index < corners.size(); ++index)
    {
        const Point local = corners[index];
        const Point screen = transform.ToTransformed(local);
        vertices[index] = {local.x, local.y, screen.x, screen.y};
    }
    return vertices;
}

void Renderer::RecordClear(Rect rect)
{
    const PixelRegion region = ClipToFrame(ToFramebufferRegion(rect));
    if (region.width > 0 && region.height > 0) commands_.push_back({{}, ClearCommand{region}});
}

void Renderer::RecordCircle(Point center, float radius, Color color, std::optional<float> thickness)
{
    RequireFinite(radius);
    const float width = thickness.value_or(0.0f);
    RequireFinite(width);

    if (radius < 0 || width < 0) throw ArgumentError("Circle radius and thickness must be non-negative");

    const Point point = ToFramebuffer(center);
    const float pixel_radius = radius * frame_.display_scale;
    const Rect rect{point.x - pixel_radius, point.y - pixel_radius, pixel_radius * 2, pixel_radius * 2};
    const Canvas::CornerRadii radii{pixel_radius, pixel_radius, pixel_radius, pixel_radius};
    const float pixel_width = width * frame_.display_scale;
    RequireFinite(pixel_width);

    if (thickness && width == 0.0f)
    {
        RequireRect(rect);
        RequireColor(color);
        return;
    }
    if (!thickness || width >= radius) AppendPixelRect(rect, radii, color, color_transparent, 0.0f, false);

    else AppendPixelRect(rect, radii, color_transparent, color, pixel_width, false);
}

void Renderer::RecordRect(Rect rect_points, Canvas::CornerRadii radii_points, Color fill, Color border, float border_width_points)
{
    RequireRadii(radii_points);

    if (border_width_points < 0) throw ArgumentError("Negative border width");

    AppendPixelRect(ToFramebuffer(rect_points), ToPixelRadii(radii_points), fill, border, border_width_points * frame_.display_scale, true);
}

void Renderer::AppendPixelRect(Rect input, Canvas::CornerRadii radii, Color fill, Color border, float border_width, bool snap_to_pixels)
{
    RequireRegion(input);
    RequireColor(fill);
    RequireColor(border);
    RequireFinite(border_width);
    RequireRadii(radii);

    if (border_width < 0) throw ArgumentError("Negative border width");

    if (input.w == 0 || input.h == 0 || (fill.a <= 0 && (border.a <= 0 || border_width == 0))) return;

    Rect rect = input;

    if (snap_to_pixels) rect = SnapUntransformedRect(input);

    if (rect.w <= 0.0f || rect.h <= 0.0f) return;

    ClampRadii(rect, radii);
    border_width = std::clamp(border_width, 0.0f, GetMaxCornerRadius(rect));
    const std::array<ShapeVertex, 4> corners =
        GetCoverageVertices(frame_.transform, rect.x, rect.y, rect.GetRight(), rect.GetBottom(), GetCoveragePadding(frame_.transform));
    commands_.push_back({frame_.scissor, RectCommand{corners, rect, radii, ToLinearColor(fill), ToLinearColor(border), border_width}, frame_.blend});
}

void Renderer::RecordTriangle(Point first_points, Point second_points, Point third_points, Color color)
{
    const Point first = ToFramebuffer(first_points);
    const Point second = ToFramebuffer(second_points);
    const Point third = ToFramebuffer(third_points);
    for (const Point point : {first, second, third})
    {
        RequirePoint(point);
    }
    RequireColor(color);

    const double cross = (double(second.x) - first.x) * (double(third.y) - first.y) - (double(second.y) - first.y) * (double(third.x) - first.x);

    if (cross == 0 || color.a <= 0) return;

    std::vector<CoverageVertex> coverage = BuildTriangleCoverage({first, second, third}, frame_.transform, frame_.size, frame_.scissor);

    if (coverage.empty()) return;

    commands_.push_back({frame_.scissor, MeshCommand{std::move(coverage), ToLinearColor(color)}, frame_.blend});
}

void Renderer::RecordLine(Point from_points, Point to_points, Color color, float thickness_points)
{
    const Point from = ToFramebuffer(from_points);
    const Point to = ToFramebuffer(to_points);
    const float thickness = thickness_points * frame_.display_scale;
    RequirePoint(from);
    RequirePoint(to);
    RequireFinite(thickness);
    RequireColor(color);

    if (thickness_points < 0) throw ArgumentError("Negative line width");

    if (thickness == 0.0f || color.a <= 0.0f) return;

    const double padding = thickness * 0.5 + GetCoveragePadding(frame_.transform);
    const std::array<ShapeVertex, 4> corners = GetCoverageVertices(frame_.transform, std::min(from.x, to.x), std::min(from.y, to.y),
                                                                   std::max(from.x, to.x), std::max(from.y, to.y), padding);
    commands_.push_back({frame_.scissor, LineCommand{corners, from, to, ToLinearColor(color), thickness}, frame_.blend});
}

static double SecondDifference(const Transform2D& transform, Point p, Point q, Point r)
{
    const double x = double(p.x) - 2.0 * q.x + r.x;
    const double y = double(p.y) - 2.0 * q.y + r.y;
    return std::hypot(transform.m00 * x + transform.m01 * y, transform.m10 * x + transform.m11 * y);
}

static int CurveSegmentCount(const Transform2D& transform, Point a, Point b, Point c, Point d, int requested)
{
    // The chord error is at most max|P''(t)| / (8 * n^2). For a cubic the maximum is at an endpoint.
    // Stop subdividing below 1/64 of a target pixel and bound fragment work even for extreme offscreen control points.
    const double curvature = std::max(SecondDifference(transform, a, b, c), SecondDifference(transform, b, c, d));
    const double sufficient = std::ceil(std::sqrt(48.0 * curvature));
    return std::min(requested, static_cast<int>(std::clamp(sufficient, 1.0, 2048.0)));
}

void Renderer::RecordCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness, int segments)
{
    if (segments < 1) throw ArgumentError("A Bezier curve requires at least one segment");

    const Point a = ToFramebuffer(start);
    const Point b = ToFramebuffer(control1);
    const Point c = ToFramebuffer(control2);
    const Point d = ToFramebuffer(end);
    for (const Point point : {a, b, c, d})
        RequirePoint(point);

    segments = CurveSegmentCount(frame_.transform, a, b, c, d, segments);
    if (segments == 1) return RecordLine(start, end, color, thickness);

    const float width = thickness * frame_.display_scale;
    RequireFinite(width);
    RequireColor(color);
    if (thickness < 0) throw ArgumentError("Negative line width");
    if (width == 0 || color.a <= 0) return;

    // The entire curve lies inside its control hull. Blend the union of the round segments once per pixel.
    const std::array<ShapeVertex, 4> corners =
        GetCoverageVertices(frame_.transform, std::min({a.x, b.x, c.x, d.x}), std::min({a.y, b.y, c.y, d.y}), std::max({a.x, b.x, c.x, d.x}),
                            std::max({a.y, b.y, c.y, d.y}), width * 0.5 + GetCoveragePadding(frame_.transform));
    commands_.push_back({frame_.scissor, LineCommand{corners, a, d, ToLinearColor(color), width, b, c, segments}, frame_.blend});
}

static void TransformVertices(std::span<TextureVertex> vertices, const Transform2D& transform, Point offset = {})
{
    if (transform.IsIdentity() && offset.x == 0 && offset.y == 0) return;
    for (TextureVertex& vertex : vertices)
    {
        const Point point = transform.ToTransformed({vertex.x + offset.x, vertex.y + offset.y});
        vertex.x = point.x;
        vertex.y = point.y;
    }
}

void Renderer::RecordText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Canvas::Align align,
                          float line_spacing, const Canvas::FontFace* face)
{
    const Point origin = ToFramebuffer(top_left);
    const float width = alignment_width * frame_.display_scale;
    const int pixel_size = ToPixelFontSize(font_size);
    RequirePoint(origin);
    RequireFinite(width);
    RequireFinite(origin.x + width);
    RequireColor(color);
    RequireFinite(line_spacing);

    if (align != Canvas::Align::Left && align != Canvas::Align::Center && align != Canvas::Align::Right)
    {
        throw FontConfigurationError("Invalid text alignment");
    }

    if (alignment_width < 0) throw ArgumentError("Negative text alignment width");

    if (line_spacing <= 0.0f) throw FontConfigurationError("Line spacing must be positive");

    FontRenderer* selected = nullptr;

    if (face) selected = &GetFont(*face);

    if (text.empty()) return;

    if (!selected) selected = &GetFont();

    // All lines must pass cache validation before recording can start.
    FontRenderer& font = *selected;
    const std::vector<std::shared_ptr<const TextLayout>> lines = font.GetCachedLineLayouts(text, pixel_size);
    const LineMetrics metrics = font.GetLineMetrics(pixel_size);
    // Accumulate baselines in double and round each line to avoid accumulating line-spacing error.
    const double baseline_step = double(metrics.ascent + metrics.descent + metrics.line_gap) * line_spacing;
    double baseline_y = double(origin.y) + metrics.ascent;
    for (const std::shared_ptr<const TextLayout>& layout : lines)
    {
        if (layout)
        {
            float line_x = origin.x;

            if (align == Canvas::Align::Center) line_x = (origin.x + width * 0.5f) - layout->width * 0.5f;

            else if (align == Canvas::Align::Right) line_x = (origin.x + width) - layout->width;

            // The integer part positions the line; the remaining fraction combines with glyph positions to determine the horizontal phase.
            const float origin_x = std::floor(line_x);
            (void)ToPixelCoordinate(origin_x);
            const Point line_origin{origin_x, ToTransformFloat(std::round(baseline_y))};
            for (TextRun& run : font.BuildLineRuns(pixel_size, line_x - origin_x, *layout))
            {
                if (run.vertices.empty()) continue;
                TransformVertices(run.vertices, frame_.transform, line_origin);
                commands_.push_back(
                    {frame_.scissor, TextCommand{std::move(run.texture), std::move(run.vertices), ToLinearColor(color)}, frame_.blend});
            }
        }
        baseline_y += baseline_step;
    }
}

std::shared_ptr<VulkanTexture> Renderer::GetSampledTexture(const TextureView& texture) const
{
    if (!texture.IsValid()) throw StateError("Drawing requires a valid source texture");

    const GraphicsDevice device = GetDevice();

    if (!device.IsUsable()) throw DeviceUnavailableError("Sampling a texture requires a usable graphics device");

    if (!device.IsSameDevice(texture.GetDevice())) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    const std::shared_ptr<VulkanTexture> resource = detail::TextureAccess::GetResource(texture);

    if (!resource->CanSample()) throw StateError("Sampling requires committed pixels and no active writer");

    return resource;
}

void Renderer::RecordTexture(Rect destination_points, const TextureView& texture, const Canvas::TextureOptions& options)
{
    const Rect destination = ToFramebuffer(destination_points);
    RequireRegion(destination);
    RequireFinite(options.rotation_degrees);

    if (options.filter != Canvas::Filter::Linear && options.filter != Canvas::Filter::Nearest) throw ArgumentError("Invalid texture filter");

    RequireColor(options.tint);
    const std::shared_ptr<VulkanTexture> resource = GetSampledTexture(texture);
    const PixelSize texture_size = resource->size;
    const float texture_width = static_cast<float>(texture_size.width);
    const float texture_height = static_cast<float>(texture_size.height);
    const PixelRect source = options.source_pixels.value_or(PixelRect{0, 0, texture_width, texture_height});
    const Rect source_rect{source.x, source.y, source.width, source.height};
    RequireRegion(source_rect);

    if (source_rect.x < 0.0f || source_rect.y < 0.0f || source_rect.GetRight() > texture_width || source_rect.GetBottom() > texture_height)
    {
        throw ArgumentError("Texture source rectangle exceeds the texture");
    }

    if (destination.w == 0 || destination.h == 0 || source_rect.w == 0 || source_rect.h == 0) return;

    const Point uv_min{source_rect.x / texture_width, source_rect.y / texture_height};
    const Point uv_max{source_rect.GetRight() / texture_width, source_rect.GetBottom() / texture_height};
    const std::array<TextureVertex, 6> vertices = MakeTextureQuad(destination, uv_min, uv_max, options.rotation_degrees);
    TrackRead(resource);
    commands_.push_back(
        {frame_.scissor,
         TextureCommand{resource, vertices, ToLinearColor(options.tint), options.filter == Canvas::Filter::Nearest, options.source_pixels},
         frame_.blend});
}

void Renderer::RecordMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices,
                            const std::optional<TextureView>& texture, std::optional<PixelRect> source_pixels)
{
    std::size_t count = indices.size();

    if (indices.empty()) count = vertices.size();

    if (count % 3 != 0 || count > std::numeric_limits<int>::max() || vertices.size() > std::numeric_limits<int>::max())
    {
        throw ArgumentError("DrawMesh2D requires complete triangles within the supported draw size");
    }

    ColoredMeshCommand mesh;
    mesh.source_pixels = source_pixels;

    if (texture) mesh.texture = GetSampledTexture(*texture);

    for (const unsigned int index : indices)
    {
        if (index >= vertices.size()) throw ArgumentError("DrawMesh2D index exceeds the vertex array");
    }

    if (count == 0) return;

    mesh.indices.assign(indices.begin(), indices.end());
    mesh.vertices.reserve(vertices.size());
    for (const Canvas::Vertex2D& vertex : vertices)
    {
        const Point point = frame_.transform.ToTransformed(ToFramebuffer(vertex.position));
        RequirePoint(vertex.uv);
        RequireColor(vertex.color);
        mesh.vertices.push_back({{point.x, point.y, vertex.uv.x, vertex.uv.y}, ToLinearColor(vertex.color)});
    }

    if (!texture) mesh.texture = backend_.GetSharedResources().GetWhiteTexture();

    if (texture) TrackRead(mesh.texture);

    commands_.push_back({frame_.scissor, std::move(mesh), frame_.blend});
}

void Renderer::RecordShader(Rect destination_points, const Shader& shader, const Shader::Inputs& inputs, const Shader::Parameters& parameters)
{
    const Rect destination = ToFramebuffer(destination_points);
    RequireRegion(destination);

    if (!shader.IsValid()) throw StateError("DrawShader requires a valid shader");

    const GraphicsDevice device = GetDevice();

    if (!device.IsUsable()) throw DeviceUnavailableError("DrawShader requires a usable graphics device");

    if (!device.IsSameDevice(shader.GetDevice())) throw DeviceMismatchError("Shader belongs to a different graphics device");

    const detail::ShaderPayload payload = detail::MakeShaderPayload(shader.GetFormat(), inputs, parameters, destination, frame_.display_scale);
    const std::span<const TextureView> sources = inputs.sources;
    if (sources.size() > Shader::max_sources) throw ArgumentError("DrawShader accepts at most four textures");

    std::array<std::shared_ptr<VulkanTexture>, Shader::max_sources> textures;
    for (std::size_t i = 0; i < sources.size(); ++i)
    {
        textures[i] = GetSampledTexture(sources[i]);
    }

    if (destination.w == 0 || destination.h == 0) return;

    if (sources.size() < textures.size())
    {
        std::fill(textures.begin() + sources.size(), textures.end(), backend_.GetSharedResources().GetWhiteTexture());
    }
    const std::array<TextureVertex, 6> vertices = MakeTextureQuad(destination, {0, 0}, {1, 1}, 0);
    for (std::size_t i = 0; i < sources.size(); ++i)
    {
        TrackRead(textures[i]);
    }
    commands_.push_back({frame_.scissor, ShaderCommand{shader.resource_, std::move(textures), vertices, payload}, frame_.blend});
}

std::array<TextureVertex, 6> Renderer::MakeTextureQuad(Rect destination, Point uv_min, Point uv_max, float rotation) const
{
    const float u0 = uv_min.x, v0 = uv_min.y;
    const float u1 = uv_max.x, v1 = uv_max.y;
    const std::array<Point, 4> corners = GetRectCorners(destination);
    const float center_x = destination.GetCenterX();
    const float center_y = destination.GetCenterY();
    const Transform2D rotation_matrix = Transform2D::Rotation(rotation);
    std::array<Point, 4> rotated{};
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        const Point delta = rotation_matrix.ToTransformed({corners[i].x - center_x, corners[i].y - center_y});
        rotated[i] = {center_x + delta.x, center_y + delta.y};
    }

    std::array<TextureVertex, 6> vertices{TextureVertex{rotated[0].x, rotated[0].y, u0, v0}, TextureVertex{rotated[1].x, rotated[1].y, u1, v0},
                                          TextureVertex{rotated[2].x, rotated[2].y, u1, v1}, TextureVertex{rotated[0].x, rotated[0].y, u0, v0},
                                          TextureVertex{rotated[2].x, rotated[2].y, u1, v1}, TextureVertex{rotated[3].x, rotated[3].y, u0, v1}};
    TransformVertices(vertices, frame_.transform);
    return vertices;
}
}
