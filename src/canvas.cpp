#include <functional>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <vk_window_lib/errors.hpp>

#include "geometry.hpp"
#include "runtime.hpp"
#include "text.hpp"
#include "window.hpp"

namespace vk_window_lib
{
FrameResult Canvas::Render(const std::function<void(Frame&)>& draw)
{
    return Render(WindowFrameOptions{}, draw);
}

FrameResult Canvas::Render(const WindowFrameOptions& options, const std::function<void(Frame&)>& draw)
{
    window_.impl_->runtime.RequireMainThread();

    if (!draw) throw ArgumentError("Render requires a drawing callback");

    Color background;

    if (options.background) background = *options.background;

    else background = window_.GetDefaultBackground();

    switch (window_.impl_->Redraw(background, options.region))
    {
    case BeginFrameResult::Empty: return FrameResult::Empty;
    case BeginFrameResult::Retry: return FrameResult::Retry;
    case BeginFrameResult::NeedsFullRedraw: return FrameResult::NeedsFullRedraw;
    case BeginFrameResult::Started: return DrawFrame(draw);
    }
    throw StateError("Invalid window frame result");
}

FrameResult Canvas::Render(const RenderTexture& target, const std::function<void(Frame&)>& draw)
{
    return Render(target, color_transparent, draw);
}

FrameResult Canvas::Render(const RenderTexture& target, Color background, const std::function<void(Frame&)>& draw)
{
    window_.impl_->runtime.RequireMainThread();

    if (!draw) throw ArgumentError("Render requires a drawing callback");

    window_.impl_->SynchronizeScale("Render").RedrawTexture(target, background);
    return DrawFrame(draw);
}

FrameResult Canvas::DrawFrame(const std::function<void(Frame&)>& draw)
{
    Renderer& renderer = window_.impl_->renderer;
    Frame frame(renderer);
    try
    {
        {
            const RenderCallbackScope scope(renderer.in_render_callback_);
            draw(frame);
        }

        if (!renderer.frame_.active) return FrameResult::Cancelled;

        return renderer.Present();
    }
    catch (...)
    {
        renderer.Cancel();
        throw;
    }
}

void Frame::Cancel()
{
    renderer_.runtime_.RequireMainThread();
    renderer_.Cancel();
}

PixelSize Frame::GetPixelSize() const
{
    renderer_.RequireActiveFrame();
    return renderer_.frame_.size;
}

bool Canvas::IsDrawingUsable() const noexcept
{
    return window_.impl_->renderer.backend_.IsUsable();
}

void Frame::ClearTargetRegion(Rect rect)
{
    renderer_.RecordDrawing(&Renderer::RecordClear, rect);
}

void Frame::DrawRect(Rect rect, Color fill, Canvas::Border border)
{
    DrawRoundedRect(rect, Canvas::CornerRadii{}, fill, border);
}

void Frame::DrawRoundedRect(Rect rect, float radius, Color fill, Canvas::Border border)
{
    DrawRoundedRect(rect, {radius, radius, radius, radius}, fill, border);
}

void Frame::DrawRoundedRect(Rect rect, Canvas::CornerRadii radii, Color fill, Canvas::Border border)
{
    renderer_.RecordDrawing(&Renderer::RecordRect, rect, radii, fill, border.color, border.width);
}

void Frame::DrawRoundedOutline(Rect rect, float radius, Color color, float thickness)
{
    DrawRoundedOutline(rect, {radius, radius, radius, radius}, color, thickness);
}

void Frame::DrawRoundedOutline(Rect rect, Canvas::CornerRadii radii, Color color, float thickness)
{
    DrawRoundedRect(rect, radii, color_transparent, {.color = color, .width = thickness});
}

void Frame::DrawCircle(Point center, float radius, Color color)
{
    renderer_.RecordDrawing(&Renderer::RecordCircle, center, radius, color, std::nullopt);
}

void Frame::DrawCircleOutline(Point center, float radius, Color color, float thickness)
{
    renderer_.RecordDrawing(&Renderer::RecordCircle, center, radius, color, thickness);
}

void Frame::DrawTriangle(Point a, Point b, Point c, Color color)
{
    renderer_.RecordDrawing(&Renderer::RecordTriangle, a, b, c, color);
}

void Frame::DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices, const std::optional<TextureView>& texture)
{
    renderer_.RecordDrawing(&Renderer::RecordMesh2D, vertices, indices, texture, std::nullopt);
}

void Frame::SetBlendMode(Canvas::BlendMode mode)
{
    renderer_.RequireActiveFrame();

    if (mode != Canvas::BlendMode::Alpha && mode != Canvas::BlendMode::Additive && mode != Canvas::BlendMode::Multiply)
        throw ArgumentError("Invalid blend mode");

    renderer_.frame_.blend = mode;
}

Canvas::BlendMode Frame::GetBlendMode() const
{
    renderer_.RequireActiveFrame();
    return renderer_.frame_.blend;
}

void Frame::DrawLine(Point from, Point to, Color color, float thickness)
{
    renderer_.RecordDrawing(&Renderer::RecordLine, from, to, color, thickness);
}

struct Canvas::FontFace::Impl
{
    GraphicsDevice device;
    FontRenderer font;

    Impl(GraphicsDevice owner, VulkanSharedResources& backend, const Canvas::Font& options) : device(std::move(owner)), font(backend, options) {}
};

Canvas::FontFace::FontFace(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}

Canvas::FontFace Canvas::LoadFont(std::string_view path, int atlas_size)
{
    Renderer& renderer = window_.impl_->SynchronizeScale("LoadFont");

    if (path.find('\0') != path.npos || atlas_size < 16) throw FontConfigurationError("Invalid font path or atlas size");

    return FontFace(std::make_shared<FontFace::Impl>(renderer.GetDevice(), renderer.backend_.GetSharedResources(),
                                                     Font{.path = std::string(path), .atlas_size = atlas_size}));
}

FontRenderer& Renderer::GetFont(const Canvas::FontFace& face) const
{
    if (!GetDevice().IsSameDevice(face.impl_->device)) throw DeviceMismatchError("Font belongs to another graphics device");

    return face.impl_->font;
}

GraphicsDevice Canvas::FontFace::GetDevice() const noexcept
{
    return impl_->device;
}

void Canvas::CacheText(std::string_view text, const TextFont& font)
{
    Renderer& renderer = window_.impl_->SynchronizeScale("CacheText");
    const int size = renderer.ToPixelFontSize(font.size);

    if (font.face) renderer.GetFont(*font.face).CacheText(text, size);

    else if (!text.empty()) renderer.GetFont().CacheText(text, size);
}

void Canvas::RemoveTextCache(std::string_view text, const TextFont& font)
{
    Renderer& renderer = window_.impl_->SynchronizeScale("RemoveTextCache");
    const int size = renderer.ToPixelFontSize(font.size);

    if (font.face) renderer.GetFont(*font.face).RemoveTextCache(text, size);

    else if (renderer.font_) renderer.font_->RemoveTextCache(text, size);
}

bool Canvas::IsFontCached(std::string_view text, const TextFont& font)
{
    Renderer& renderer = window_.impl_->SynchronizeScale("IsFontCached");
    const int size = renderer.ToPixelFontSize(font.size);

    if (font.face) return renderer.GetFont(*font.face).IsFontCached(text, size);

    return text.empty() || (renderer.font_ && renderer.font_->IsFontCached(text, size));
}

static Canvas::TextMetrics MeasureFont(FontRenderer& font, std::string_view text, int pixel_size, float scale, bool include_ink)
{
    const LineMetrics metrics = font.GetLineMetrics(pixel_size);
    Canvas::TextMetrics result{.width = font.GetTextWidth(text, pixel_size) / scale,
                               .ascent = metrics.ascent / scale,
                               .descent = metrics.descent / scale,
                               .line_gap = metrics.line_gap / scale};
    if (include_ink)
    {
        const TextInkBounds bounds = font.GetTextInkBounds(text, pixel_size);
        result.ink_top = bounds.top / scale;
        result.ink_bottom = bounds.bottom / scale;
    }
    return result;
}

Canvas::TextMetrics Canvas::MeasureText(std::string_view text, const TextFont& font, bool include_ink)
{
    Renderer& renderer = window_.impl_->SynchronizeScale("MeasureText");
    const int size = renderer.ToPixelFontSize(font.size);

    if (font.face) return MeasureFont(renderer.GetFont(*font.face), text, size, renderer.frame_.display_scale, include_ink);

    return MeasureFont(renderer.GetFont(), text, size, renderer.frame_.display_scale, include_ink);
}

void Frame::DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font, Canvas::Align align,
                     float line_spacing)
{
    const Canvas::FontFace* face = nullptr;

    if (font.face) face = &*font.face;

    renderer_.RecordDrawing(&Renderer::RecordText, top_left, alignment_width, text, color, font.size, align, line_spacing, face);
}

void Frame::DrawShader(Rect destination, const Shader& shader, const Shader::Parameters& parameters)
{
    DrawShader(destination, shader, std::span<const TextureView>{}, parameters);
}

void Frame::DrawShader(Rect destination, const Shader& shader, const Shader::Inputs& inputs)
{
    renderer_.RecordDrawing(&Renderer::RecordShader, destination, shader, inputs, Shader::Parameters{});
}

void Frame::DrawShader(Rect destination, const Shader& shader, const TextureView& source, const Shader::Parameters& parameters)
{
    DrawShader(destination, shader, std::span{&source, 1}, parameters);
}

void Frame::DrawShader(Rect destination, const Shader& shader, std::span<const TextureView> sources, const Shader::Parameters& parameters)
{
    renderer_.RecordDrawing(&Renderer::RecordShader, destination, shader, Shader::Inputs{.sources = sources}, parameters);
}

void Frame::DrawTexture(Rect destination, const TextureView& texture, const Canvas::TextureOptions& options)
{
    renderer_.RecordDrawing(&Renderer::RecordTexture, destination, texture, options);
}

void Frame::PushTransform(const Transform2D& transform)
{
    renderer_.PushTransform(transform);
}

void Frame::PopTransform()
{
    renderer_.PopTransform();
}

void Frame::ResetTransform()
{
    renderer_.ResetTransform();
}

Transform2D Frame::GetTransform() const
{
    return renderer_.GetTransform();
}

void Frame::SetScissor(Rect rect)
{
    renderer_.SetScissor(rect);
}

void Frame::PushScissor(Rect rect)
{
    renderer_.PushScissor(rect);
}

void Frame::PopScissor()
{
    renderer_.PopScissor();
}

void Frame::ClearScissor()
{
    renderer_.ClearScissor();
}

PixelSize Canvas::GetCanvasSize() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->renderer.backend_.GetWindowCanvasSize();
}

Image Canvas::ReadPixels(PixelRegion region) const
{
    window_.impl_->renderer.RequireIdle("ReadPixels");
    return {{region.width, region.height}, window_.impl_->renderer.backend_.ReadPixels(region)};
}

Image Canvas::ReadPixels() const
{
    const PixelSize size = GetCanvasSize();
    return ReadPixels({0, 0, size.width, size.height});
}

Canvas::Stats Canvas::GetStats() const
{
    window_.impl_->runtime.RequireMainThread();
    return window_.impl_->renderer.backend_.GetRenderStats();
}
}
