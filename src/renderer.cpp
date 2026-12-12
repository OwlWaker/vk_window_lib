#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <vk_window_lib/errors.hpp>

#include "geometry.hpp"
#include "runtime.hpp"
#include "text.hpp"
#include "texture.hpp"
#include "vulkan/image.hpp"
#include "window.hpp"

namespace vk_window_lib
{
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

Renderer::Renderer(GLFWwindow* window, WindowPresentationPath path, bool vsync, const Canvas::Font& options, const GraphicsDevice& device,
                   Runtime& runtime)
    : runtime_(runtime), backend_(window, path, vsync, device, runtime_), font_options_(options)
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

    if (!frame_.active) throw StateError("Drawing requires an active Render callback");
}

void Renderer::RequireIdle(std::string_view operation) const
{
    runtime_.RequireMainThread();

    if (frame_.active || in_render_callback_)
    {
        throw StateError(std::string(operation) + " requires an idle canvas");
    }
}

void Renderer::Cancel() noexcept
{
    if (!frame_.active) return;

    backend_.AbortFrame();
    FinishFrame();
}

void Renderer::TrackRead(const std::shared_ptr<VulkanTexture>& texture)
{
    sampling_reads_.push_back(texture);
    ++texture->pending_reads;
}

void Renderer::ReleaseReads(std::size_t remaining) noexcept
{
    while (sampling_reads_.size() > remaining)
    {
        --sampling_reads_.back()->pending_reads;
        sampling_reads_.pop_back();
    }
}

void Renderer::FinishFrame() noexcept
{
    frame_.active = false;
    ReleaseReads(0);
    commands_.clear();
}

BeginFrameResult Renderer::Redraw(Color background, bool visible_and_not_minimized, std::optional<Rect> region)
{
    runtime_.RequireMainThread();
    RequireColor(background);
    std::optional<FramebufferRect> requested;

    if (region)
    {
        requested = ToFramebufferRegion(*region);

        if (region->w == 0 || region->h == 0) return BeginFrameResult::Empty;
    }

    if (!visible_and_not_minimized) return BeginFrameResult::Retry;

    frame_.active = true;

    try
    {
        // Uses the swapchain size only after acquiring the frame, avoiding stale-size clipping initialization during recreation.
        PixelRegion frame_region;
        const BeginFrameResult result = backend_.BeginWindowFrame(requested, frame_region);
        if (result != BeginFrameResult::Started)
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

void Renderer::RedrawTexture(const RenderTexture& target, Color background)
{
    RequireColor(background);
    frame_.active = true;
    try
    {
        const PixelRegion region = backend_.BeginTextureFrame(detail::TextureAccess::GetResource(target));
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

FrameResult Renderer::Present()
{
    RequireActiveFrame();
    try
    {
        const FrameResult result = backend_.SubmitFrame(commands_, frame_.full);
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
    RequireRegion(rect);
    const float scale = frame_.display_scale;
    return {rect.x * scale, rect.y * scale, rect.w * scale, rect.h * scale};
}

FramebufferRect Renderer::ToFramebufferRegion(Rect rect) const
{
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
    Transform2D result = transform;
    result.tx = ToTransformFloat(double(transform.tx) * scale);
    result.ty = ToTransformFloat(double(transform.ty) * scale);
    return result;
}

void Renderer::PushTransform(const Transform2D& transform)
{
    RequireActiveFrame();
    const Transform2D next = frame_.transform * ToPixelTransform(transform, frame_.display_scale);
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
    frame_.transform = {};
}

Transform2D Renderer::GetTransform() const
{
    RequireActiveFrame();
    Transform2D result = frame_.transform;
    result.tx = ToTransformFloat(double(result.tx) / frame_.display_scale);
    result.ty = ToTransformFloat(double(result.ty) / frame_.display_scale);
    return result;
}

void Renderer::SetScissor(Rect rect)
{
    RequireActiveFrame();
    const FramebufferRect pixels = ToFramebufferRegion(rect);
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
    const PixelRegion pixels = ToClippedPixelRegion(ToFramebufferRegion(input), frame_.size);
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

GraphicsDevice Renderer::GetDevice() const
{
    return backend_.GetDevice();
}

FontRenderer& Renderer::GetFont()
{
    if (!font_) font_ = std::make_unique<FontRenderer>(backend_.GetSharedResources(), font_options_);
    return *font_;
}
}
