#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <vk_window_lib/errors.hpp>

#include "geometry.hpp"
#include "platform.hpp"
#include "runtime.hpp"
#include "text.hpp"
#include "texture.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"
#include "window.hpp"

namespace vk_window_lib
{
bool Canvas::Redraw()
{
    return Redraw(GetNativeWindowBackground(window_.GetNativeHandle()));
}

bool Canvas::Redraw(Color background)
{
    return window_.impl_->Redraw(background) == RegionRedrawResult::Started;
}

void Canvas::RedrawTexture(const Texture& target, Color background)
{
    window_.impl_->SynchronizeScale("RedrawTexture").RedrawTexture(target, background);
}

Canvas::RegionRedrawResult Canvas::RedrawRegion(Rect region)
{
    return RedrawRegion(region, GetNativeWindowBackground(window_.GetNativeHandle()));
}

Canvas::RegionRedrawResult Canvas::RedrawRegion(Rect region, Color background)
{
    return window_.impl_->Redraw(background, region);
}

Canvas::PresentResult Canvas::Present()
{
    return window_.impl_->renderer.Present();
}

void Canvas::CancelDrawing() noexcept
{
    window_.impl_->renderer.Cancel();
}

bool Canvas::IsDrawingUsable() const noexcept
{
    return window_.impl_->renderer.backend_.IsUsable();
}

void Canvas::ClearRect(Rect rect)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordClear, rect);
}

void Canvas::DrawRect(Rect rect, Color fill, Border border)
{
    DrawRoundedRect(rect, CornerRadii{}, fill, border);
}

void Canvas::DrawRoundedRect(Rect rect, float radius, Color fill, Border border)
{
    DrawRoundedRect(rect, {radius, radius, radius, radius}, fill, border);
}

void Canvas::DrawRoundedRect(Rect rect, Canvas::CornerRadii radii, Color fill, Border border)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordRect, rect, radii, fill, border.color, border.width);
}

void Canvas::DrawRoundedOutline(Rect rect, float radius, Color color, float thickness)
{
    DrawRoundedOutline(rect, {radius, radius, radius, radius}, color, thickness);
}

void Canvas::DrawRoundedOutline(Rect rect, Canvas::CornerRadii radii, Color color, float thickness)
{
    DrawRoundedRect(rect, radii, color_transparent, {.color = color, .width = thickness});
}

void Canvas::DrawShadow(Rect rect, float radius, Color color, float spread)
{
    DrawShadow(rect, {radius, radius, radius, radius}, color, spread);
}

void Canvas::DrawShadow(Rect rect, Canvas::CornerRadii radii, Color color, float spread)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordShadow, rect, radii, color, spread);
}

void Canvas::DrawCircle(Point center, float radius, Color color)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordCircle, center, radius, color, std::nullopt);
}

void Canvas::DrawCircleOutline(Point center, float radius, Color color, float thickness)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordCircle, center, radius, color, thickness);
}

void Canvas::DrawTriangle(Point a, Point b, Point c, Color color)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordTriangle, a, b, c, color);
}

void Canvas::DrawLine(Point from, Point to, Color color, float thickness)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordLine, from, to, color, thickness);
}

void Canvas::CacheText(std::string_view text, float font_size)
{
    auto& renderer = window_.impl_->SynchronizeScale("CacheText");
    const int size = renderer.ToPixelFontSize(font_size);
    if (!text.empty()) renderer.GetFont().CacheText(text, size);
}

void Canvas::RemoveTextCache(std::string_view text, float font_size)
{
    auto& renderer = window_.impl_->SynchronizeScale("RemoveTextCache");
    const int size = renderer.ToPixelFontSize(font_size);
    if (renderer.font_) renderer.font_->RemoveTextCache(text, size);
}

bool Canvas::IsFontCached(std::string_view text, float font_size)
{
    auto& renderer = window_.impl_->SynchronizeScale("IsFontCached");
    const int size = renderer.ToPixelFontSize(font_size);
    return text.empty() || (renderer.font_ && renderer.font_->IsFontCached(text, size));
}

Canvas::TextMetrics Canvas::MeasureText(std::string_view text, float font_size, bool include_ink)
{
    auto& renderer = window_.impl_->SynchronizeScale("MeasureText");
    const int pixel_size = renderer.ToPixelFontSize(font_size);
    auto& font = renderer.GetFont();
    const auto metrics = font.GetLineMetrics(pixel_size);
    const float scale = renderer.frame_.display_scale;
    TextMetrics result{.width = font.GetTextWidth(text, pixel_size) / scale,
                       .ascent = metrics.ascent / scale,
                       .descent = metrics.descent / scale,
                       .line_gap = metrics.line_gap / scale};
    if (include_ink)
    {
        const auto bounds = font.GetTextInkBounds(text, pixel_size);
        result.ink_top = bounds.top / scale;
        result.ink_bottom = bounds.bottom / scale;
    }
    return result;
}

void Canvas::DrawText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Align align, float line_spacing)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordText, top_left, alignment_width, text, color, font_size, align, line_spacing);
}

void Canvas::DrawShader(Rect destination, const Shader& shader, const Texture* source, const Shader::Parameters& parameters)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordShader, destination, shader, source, parameters);
}

void Canvas::DrawTexture(Rect destination, const Texture& texture)
{
    DrawTexture(destination, texture, {});
}

void Canvas::DrawTexture(Rect destination, const Texture& texture, const TextureOptions& options)
{
    window_.impl_->renderer.RecordDrawing(&Renderer::RecordTexture, destination, texture, options);
}

void Canvas::PushTransform(const Transform2D& transform)
{
    window_.impl_->renderer.PushTransform(transform);
}

void Canvas::PopTransform()
{
    window_.impl_->renderer.PopTransform();
}

void Canvas::ResetTransform()
{
    window_.impl_->renderer.ResetTransform();
}

Transform2D Canvas::GetTransform() const
{
    return window_.impl_->renderer.GetTransform();
}

void Canvas::SetScissor(Rect rect)
{
    window_.impl_->renderer.SetScissor(rect);
}

void Canvas::PushScissor(Rect rect)
{
    window_.impl_->renderer.PushScissor(rect);
}

void Canvas::PopScissor()
{
    window_.impl_->renderer.PopScissor();
}

void Canvas::ClearScissor()
{
    window_.impl_->renderer.ClearScissor();
}

PixelSize Canvas::GetCanvasSize() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->renderer.backend_.GetCanvasSize();
}

std::vector<std::uint8_t> Canvas::ReadPixels(PixelRegion region) const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->renderer.backend_.ReadPixels(region);
}

Canvas::Stats Canvas::GetStats() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->renderer.backend_.GetRenderStats();
}

static Rect ToRect(PixelRegion region)
{
    return {static_cast<float>(region.x), static_cast<float>(region.y), static_cast<float>(region.width), static_cast<float>(region.height)};
}

static PixelRegion IntersectRegions(PixelRegion first, PixelRegion second)
{
    const int left = std::max(first.x, second.x);
    const int top = std::max(first.y, second.y);
    const int right = std::min(first.x + first.width, second.x + second.width);
    const int bottom = std::min(first.y + first.height, second.y + second.height);
    return {left, top, std::max(0, right - left), std::max(0, bottom - top)};
}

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

Renderer::Renderer(void* native_window, bool transparent, bool vsync, const Canvas::Font& options, const GraphicsDevice& device, Runtime& runtime)
    : runtime_(runtime), backend_(native_window, transparent, vsync, device, runtime_), font_options_(options)
{
    if (options.eager) GetFont();
}

Renderer::~Renderer()
{
    Cancel();
}

void Renderer::RequireActiveFrame() const
{
    runtime_.RequireMainThread();

    if (!frame_.active) throw StateError("Start a frame with Redraw, RedrawRegion or RedrawTexture before drawing or presenting");
}

void Renderer::RequireIdle(std::string_view operation) const
{
    runtime_.RequireMainThread();

    if (frame_.active)
    {
        throw StateError(std::string(operation) + " requires an idle window. Call it before starting a frame or after Present or CancelDrawing.");
    }
}

void Renderer::Cancel() noexcept
{
    if (!frame_.active) return;

    backend_.AbortFrame();
    FinishFrame();
}

void Renderer::FinishFrame() noexcept
{
    frame_.active = false;
    commands_.clear();
}

Canvas::RegionRedrawResult Renderer::Redraw(Color background, bool visible_and_not_minimized, std::optional<Rect> region)
{
    runtime_.RequireMainThread();
    RequireColor(background);
    std::optional<FramebufferRect> requested;

    if (region)
    {
        requested = ToFramebufferRegion(*region);

        if (region->w == 0 || region->h == 0) return Canvas::RegionRedrawResult::Empty;
    }

    if (!visible_and_not_minimized) return Canvas::RegionRedrawResult::Retry;

    frame_.active = true;

    try
    {
        // Uses the swapchain size only after acquiring the frame, avoiding stale-size clipping initialization during recreation.
        PixelRegion frame_region;
        const auto result = backend_.BeginFrame(requested, frame_region);
        if (result != Canvas::RegionRedrawResult::Started)
        {
            FinishFrame();
            return result;
        }
        BeginDrawing(frame_region, !requested.has_value(), background);
        return result;
    }
    catch (...)
    {
        Cancel();
        throw;
    }
}

void Renderer::RedrawTexture(const Texture& target, Color background)
{
    RequireColor(background);
    frame_.active = true;
    try
    {
        const auto region = backend_.BeginTextureFrame(detail::TextureAccess::GetResource(target));
        BeginDrawing(region, true, background);
    }
    catch (...)
    {
        Cancel();
        throw;
    }
}

void Renderer::BeginDrawing(PixelRegion region, bool full, Color background)
{
    frame_.Begin(backend_.GetCanvasSize(), region);
    frame_.full = full;
    AppendPixelRect(ToRect({0, 0, frame_.size.width, frame_.size.height}), {}, background, color_transparent, 0, true);
}

Canvas::PresentResult Renderer::Present()
{
    RequireActiveFrame();
    try
    {
        const auto result = backend_.SubmitFrame(commands_, frame_.full);
        FinishFrame();
        return result;
    }
    catch (...)
    {
        Cancel();
        throw;
    }
}

void Renderer::SetDrawableSize(PixelSize size)
{
    RequireIdle("Resize");
    backend_.SetDrawableSize(size);
}

Point Renderer::ToFramebuffer(Point point) const
{
    return {point.x * frame_.display_scale, point.y * frame_.display_scale};
}

Rect Renderer::ToFramebuffer(Rect rect) const
{
    const auto [x, y, width, height] = rect;
    return {x * frame_.display_scale, y * frame_.display_scale, width * frame_.display_scale, height * frame_.display_scale};
}

FramebufferRect Renderer::ToFramebufferRegion(Rect rect) const
{
    RequireRegion(rect);
    return FramebufferRect{ToFramebuffer(rect)};
}

Canvas::CornerRadii Renderer::ToPixelRadii(Canvas::CornerRadii radii) const
{
    return {radii.top_left * frame_.display_scale, radii.top_right * frame_.display_scale, radii.bottom_right * frame_.display_scale,
            radii.bottom_left * frame_.display_scale};
}

int Renderer::ToPixelFontSize(float size) const
{
    if (!std::isfinite(size) || size <= 0.0f) throw FontConfigurationError("Font size must be finite and positive");

    const double rounded = std::floor(double(size) * frame_.display_scale + 0.5);

    if (rounded < 1.0 || rounded > 16384.0) throw FontConfigurationError("Font size must round to 1..16384 pixels");

    return static_cast<int>(rounded);
}

Rect Renderer::SnapUntransformedRect(Rect rect) const
{
    if (!frame_.transform.IsIdentity()) return rect;

    float left = floorf(rect.x + 0.5f);
    float top = floorf(rect.y + 0.5f);
    float right = floorf(rect.x + rect.w + 0.5f);
    float bottom = floorf(rect.y + rect.h + 0.5f);

    if (right < left) right = left;

    if (bottom < top) bottom = top;

    return Rect{left, top, right - left, bottom - top};
}

void Renderer::SetDisplayScale(float display_scale)
{
    if (!std::isfinite(display_scale) || display_scale <= 0) throw ArgumentError("Display scale must be finite and positive");

    if (display_scale != frame_.display_scale) backend_.InvalidateCanvas();

    frame_.display_scale = display_scale;
}

static Transform2D ToPixelTransform(const Transform2D& transform, float scale)
{
    RequireTransform(transform);
    // Both coordinate spaces use the same uniform scale, so only the translation components with length units need conversion.
    auto result = transform;
    result.tx = ToTransformFloat(double(transform.tx) * scale);
    result.ty = ToTransformFloat(double(transform.ty) * scale);
    return result;
}

void Renderer::PushTransform(const Transform2D& transform)
{
    RequireActiveFrame();
    const auto next = frame_.transform * ToPixelTransform(transform, frame_.display_scale);
    frame_.transform_stack.push_back(frame_.transform);
    frame_.transform = next;
}

void Renderer::PopTransform()
{
    RequireActiveFrame();

    if (frame_.transform_stack.empty()) throw StateError("PopTransform called without PushTransform");

    frame_.transform = frame_.transform_stack.back();
    frame_.transform_stack.pop_back();
}

void Renderer::ResetTransform()
{
    RequireActiveFrame();
    frame_.ResetTransforms();
}

Transform2D Renderer::GetTransform() const
{
    RequireActiveFrame();
    auto result = frame_.transform;
    result.tx = ToTransformFloat(double(result.tx) / frame_.display_scale);
    result.ty = ToTransformFloat(double(result.ty) / frame_.display_scale);
    return result;
}

void Renderer::SetScissor(Rect rect)
{
    RequireActiveFrame();
    const auto pixels = ToFramebufferRegion(rect);
    frame_.scissor = ClipToFrame(pixels);
}

void Renderer::ClearScissor()
{
    RequireActiveFrame();
    frame_.scissor = frame_.region;
}

void Renderer::PushScissor(Rect input)
{
    RequireActiveFrame();
    const auto pixels = ToClippedPixelRegion(ToFramebufferRegion(input), frame_.size);
    frame_.scissor_stack.push_back(frame_.scissor);
    frame_.scissor = IntersectRegions(pixels, frame_.scissor);
}

void Renderer::PopScissor()
{
    RequireActiveFrame();

    if (frame_.scissor_stack.empty()) throw StateError("PopScissor called without a matching PushScissor");

    frame_.scissor = frame_.scissor_stack.back();
    frame_.scissor_stack.pop_back();
}

PixelRegion Renderer::ClipToFrame(FramebufferRect rect) const
{
    return IntersectRegions(ToClippedPixelRegion(rect, frame_.size), frame_.region);
}

// Decodes an sRGB channel to a linear value; the color's opacity is kept separately.
static float ToLinearChannel(float value)
{
    if (value <= 0.04045f) return value / 12.92f;

    return std::pow((value + 0.055f) / 1.055f, 2.4f);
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
    const auto corners = GetRectCorners(bounds);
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
    const auto region = ClipToFrame(ToFramebufferRegion(rect));
    if (region.width > 0 && region.height > 0) commands_.push_back({{}, ClearCommand{region}});
}

void Renderer::RecordCircle(Point center, float radius, Color color, std::optional<float> thickness)
{
    RequireFinite(radius);
    const float width = thickness.value_or(0.0f);
    RequireFinite(width);

    if (radius < 0 || width < 0) throw ArgumentError("Circle radius and thickness must be non-negative");

    const auto point = ToFramebuffer(center);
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
    AppendPixelRect(ToFramebuffer(rect_points), ToPixelRadii(radii_points), fill, border, border_width_points * frame_.display_scale, true);
}

void Renderer::AppendPixelRect(Rect input, Canvas::CornerRadii radii, Color fill, Color border, float border_width, bool snap_to_pixels)
{
    RequireRect(input);
    RequireColor(fill);
    RequireColor(border);
    RequireFinite(border_width);
    RequireRadii(radii);

    if (input.w <= 0.0f || input.h <= 0.0f || (fill.a <= 0.0f && border.a <= 0.0f)) return;

    Rect rect = input;

    if (snap_to_pixels) rect = SnapUntransformedRect(input);

    if (rect.w <= 0.0f || rect.h <= 0.0f) return;

    ClampRadii(rect, radii);
    border_width = std::clamp(border_width, 0.0f, GetMaxCornerRadius(rect));
    const auto corners =
        GetCoverageVertices(frame_.transform, rect.x, rect.y, rect.GetRight(), rect.GetBottom(), GetCoveragePadding(frame_.transform));
    commands_.push_back({frame_.scissor, RectCommand{corners, rect, radii, ToLinearColor(fill), ToLinearColor(border), border_width}});
}

void Renderer::RecordShadow(Rect rect_points, Canvas::CornerRadii radii_points, Color color, float spread_points)
{
    const Rect input = ToFramebuffer(rect_points);
    auto radii = ToPixelRadii(radii_points);
    const float spread = spread_points * frame_.display_scale;
    RequireRect(input);
    RequireColor(color);
    RequireFinite(spread);
    RequireRadii(radii);

    if (input.w <= 0.0f || input.h <= 0.0f || spread <= 0.0f || color.a <= 0.0f) return;

    const Rect rect = SnapUntransformedRect(input);

    if (rect.w <= 0.0f || rect.h <= 0.0f) return;

    ClampRadii(rect, radii);
    const auto corners = GetCoverageVertices(frame_.transform, rect.x, rect.y, rect.GetRight(), rect.GetBottom(), spread);
    commands_.push_back({frame_.scissor, ShadowCommand{corners, rect, radii, ToLinearColor(color), spread}});
}

void Renderer::RecordTriangle(Point first_points, Point second_points, Point third_points, Color color)
{
    const Point first = ToFramebuffer(first_points);
    const Point second = ToFramebuffer(second_points);
    const Point third = ToFramebuffer(third_points);
    for (const auto point : {first, second, third})
    {
        RequirePoint(point);
    }
    RequireColor(color);

    const double cross = (double(second.x) - first.x) * (double(third.y) - first.y) - (double(second.y) - first.y) * (double(third.x) - first.x);

    if (cross == 0 || color.a <= 0) return;

    auto coverage = BuildTriangleCoverage({first, second, third}, frame_.transform, frame_.size, frame_.scissor);

    if (coverage.empty()) return;

    commands_.push_back({frame_.scissor, MeshCommand{std::move(coverage), ToLinearColor(color)}});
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

    if (thickness <= 0.0f || color.a <= 0.0f) return;

    const double padding = thickness * 0.5 + GetCoveragePadding(frame_.transform);
    const auto corners = GetCoverageVertices(frame_.transform, std::min(from.x, to.x), std::min(from.y, to.y), std::max(from.x, to.x),
                                             std::max(from.y, to.y), padding);
    commands_.push_back({frame_.scissor, LineCommand{corners, from, to, ToLinearColor(color), thickness}});
}

static void TransformVertices(std::span<TextureVertex> vertices, const Transform2D& transform, Point offset = {})
{
    if (transform.IsIdentity() && offset.x == 0 && offset.y == 0) return;
    for (auto& vertex : vertices)
    {
        const Point point = transform.ToTransformed({vertex.x + offset.x, vertex.y + offset.y});
        vertex.x = point.x;
        vertex.y = point.y;
    }
}

void Renderer::RecordText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Canvas::Align align,
                          float line_spacing)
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

    if (line_spacing <= 0.0f) throw FontConfigurationError("Line spacing must be positive");

    if (text.empty()) return;

    // All lines must pass cache validation before recording can start.
    FontRenderer& font = GetFont();
    const auto lines = font.GetCachedLineLayouts(text, pixel_size);
    const auto metrics = font.GetLineMetrics(pixel_size);
    // Accumulate baselines in double and round each line to avoid accumulating line-spacing error.
    const double baseline_step = double(metrics.ascent + metrics.descent + metrics.line_gap) * line_spacing;
    double baseline_y = double(origin.y) + metrics.ascent;
    for (const auto& layout : lines)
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
            for (auto& run : font.BuildLineRuns(pixel_size, line_x - origin_x, *layout))
            {
                if (run.vertices.empty()) continue;
                TransformVertices(run.vertices, frame_.transform, line_origin);
                commands_.push_back({frame_.scissor, TextCommand{std::move(run.texture), std::move(run.vertices), ToLinearColor(color)}});
            }
        }
        baseline_y += baseline_step;
    }
}

GraphicsDevice Renderer::GetDevice() const
{
    return backend_.GetDevice();
}

std::shared_ptr<VulkanTexture> Renderer::GetSampledTexture(const Texture& texture) const
{
    if (!texture.IsValid()) throw TextureUsageError("Drawing requires a valid source texture");

    const GraphicsDevice device = GetDevice();

    if (!device.IsUsable()) throw DeviceUnavailableError("Sampling a texture requires a usable graphics device");

    if (!device.CanUse(texture)) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    const auto resource = detail::TextureAccess::GetResource(texture);

    if (resource->recording) throw TextureUsageError("Cannot sample a render texture while it is being drawn to");

    if (resource->layout == VK_IMAGE_LAYOUT_UNDEFINED) throw TextureUsageError("Submit the first render texture frame before sampling it");

    return resource;
}

void Renderer::RecordTexture(Rect destination_points, const Texture& texture, const Canvas::TextureOptions& options)
{
    const Rect destination = ToFramebuffer(destination_points);
    RequireRect(destination);
    RequireFinite(options.rotation_degrees);

    if (options.filter != Canvas::Filter::Linear && options.filter != Canvas::Filter::Nearest) throw ArgumentError("Invalid texture filter");

    RequireColor(options.tint);
    const auto resource = GetSampledTexture(texture);
    const PixelSize texture_size = resource->size;
    const float texture_width = static_cast<float>(texture_size.width);
    const float texture_height = static_cast<float>(texture_size.height);
    const Rect source_rect = options.source_pixels.value_or(Rect{0.0f, 0.0f, texture_width, texture_height});
    RequireRect(source_rect);

    if (destination.w <= 0.0f || destination.h <= 0.0f || source_rect.w <= 0.0f || source_rect.h <= 0.0f) return;

    if (source_rect.x < 0.0f || source_rect.y < 0.0f || source_rect.GetRight() > texture_width || source_rect.GetBottom() > texture_height)
    {
        throw TextureUsageError("Texture source rectangle exceeds the texture");
    }

    const Point uv_min{source_rect.x / texture_width, source_rect.y / texture_height};
    const Point uv_max{source_rect.GetRight() / texture_width, source_rect.GetBottom() / texture_height};
    const auto vertices = MakeTextureQuad(destination, uv_min, uv_max, options.rotation_degrees);
    commands_.push_back({frame_.scissor, TextureCommand{resource, vertices, ToLinearColor(options.tint), options.filter == Canvas::Filter::Nearest}});
}

void Renderer::RecordShader(Rect destination_points, const Shader& shader, const Texture* source, const Shader::Parameters& parameters)
{
    const Rect destination = ToFramebuffer(destination_points);
    RequireRect(destination);

    if (!shader.IsValid()) throw ArgumentError("DrawShader requires a valid shader");

    const auto device = GetDevice();

    if (!device.IsUsable()) throw DeviceUnavailableError("DrawShader requires a usable graphics device");

    if (!device.CanUse(shader)) throw DeviceMismatchError("Shader belongs to a different graphics device");

    auto texture = backend_.GetSharedResources().white_texture;

    if (source) texture = GetSampledTexture(*source);

    if (destination.w <= 0 || destination.h <= 0) return;

    const auto vertices = MakeTextureQuad(destination, {0, 0}, {1, 1}, 0);
    commands_.push_back({frame_.scissor, ShaderCommand{shader.resource_, std::move(texture), vertices, parameters}});
}

std::array<TextureVertex, 6> Renderer::MakeTextureQuad(Rect destination, Point uv_min, Point uv_max, float rotation) const
{
    const auto [u0, v0] = uv_min;
    const auto [u1, v1] = uv_max;
    const auto corners = GetRectCorners(destination);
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

FontRenderer& Renderer::GetFont()
{
    if (!font_) font_ = std::make_unique<FontRenderer>(backend_.GetSharedResources(), font_options_);
    return *font_;
}
}
