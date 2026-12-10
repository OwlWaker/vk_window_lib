#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/color_palette.hpp>
#include <vk_window_lib/texture.hpp>
#include <vk_window_lib/types.hpp>

// Windows headers may define DrawText as an alias for the Win32 GDI function.
#ifdef DrawText
#pragma push_macro("DrawText")
#undef DrawText
#define VK_WINDOW_LIB_RESTORE_DRAW_TEXT
#endif

namespace vk_window_lib
{
class Window;
class Frame;
struct TextFont;

enum class FrameResult
{
    Submitted,
    Empty,
    Retry,
    NeedsFullRedraw,
    Cancelled
};

struct WindowFrameOptions
{
    std::optional<Rect> region{};
    std::optional<Color> background{};
};

struct PatchInsets
{
    float left = 0, top = 0, right = 0, bottom = 0;
};

struct NinePatchOptions
{
    std::optional<PixelRect> source_pixels{};
    PatchInsets insets{};
    Color tint = color_white;
};

// Records frames and prepares text for one window.
class Canvas
{
  public:
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    // Cumulative drawing and presentation counters for this window.
    struct Stats
    {
        // Number of draws actually recorded into the Vulkan command buffer after batching.
        uint64_t recorded_draws = 0;
        // Total pixels covered by recorded canvas-to-swapchain conversions.
        uint64_t presentation_copy_pixels = 0;
    };

    // Controls how each line's layout width is placed within the horizontal region.
    enum class Align
    {
        // Aligns the left side of each line with the region's left boundary.
        Left,
        // Centers each line horizontally within the region.
        Center,
        // Aligns the right side of each line with the region's right boundary.
        Right,
    };

    // Four corner radii ordered clockwise starting from the top-left corner.
    struct CornerRadii
    {
        // Radius of the rectangle's top-left corner.
        float top_left = 0.0f;
        // Radius of the rectangle's top-right corner.
        float top_right = 0.0f;
        // Radius of the rectangle's bottom-right corner.
        float bottom_right = 0.0f;
        // Radius of the rectangle's bottom-left corner.
        float bottom_left = 0.0f;
    };

    struct Border
    {
        Color color = color_transparent;
        float width = 1.0f;
    };

    // Captured for each draw. All three modes operate in linear color space.
    enum class BlendMode
    {
        Alpha,
        Additive,
        Multiply
    };

    struct Vertex2D
    {
        Point position{};
        Point uv{};
        Color color = color_white;
    };

    enum class Filter
    {
        Linear,
        Nearest
    };

    struct TextureOptions
    {
        // An empty source selects the entire texture.
        std::optional<PixelRect> source_pixels{};
        float rotation_degrees = 0.0f;
        Filter filter = Filter::Linear;
        Color tint = color_white;
    };

    // Selects the window's font and glyph atlas page size.
    struct Font
    {
        // Optional font file path. An empty path selects the system UI font.
        std::string path;
        // Edge length of the single-channel square atlas in pixels, at least 16.
        int atlas_size = 1024;
        // Loads the font when creating the window if true.
        bool eager = false;
    };

    // Copies share a font and its explicit glyph cache on the creating graphics device.
    class FontFace
    {
      public:
        FontFace(const FontFace&) noexcept = default;
        FontFace& operator=(const FontFace&) noexcept = default;
        GraphicsDevice GetDevice() const noexcept;

      private:
        friend class Canvas;
        friend class Renderer;
        struct Impl;
        explicit FontFace(std::shared_ptr<Impl> impl);
        std::shared_ptr<Impl> impl_;
    };

    // Single-line measurements in logical points.
    struct TextMetrics
    {
        float width = 0.0f;
        float ascent = 0.0f;
        float descent = 0.0f;
        float line_gap = 0.0f;
        float ink_top = 0.0f;
        float ink_bottom = 0.0f;
    };

    // Calls draw synchronously at most once. Normal return submits; an escaping exception cancels and propagates.
    [[nodiscard]] FrameResult Render(const std::function<void(Frame&)>& draw);
    [[nodiscard]] FrameResult Render(const WindowFrameOptions& options, const std::function<void(Frame&)>& draw);
    [[nodiscard]] FrameResult Render(const RenderTexture& target, const std::function<void(Frame&)>& draw);
    [[nodiscard]] FrameResult Render(const RenderTexture& target, Color background, const std::function<void(Frame&)>& draw);
    bool IsDrawingUsable() const noexcept;

    FontFace LoadFont(std::string_view path, int atlas_size = 1024);
    void CacheText(std::string_view text, const TextFont& font);
    void RemoveTextCache(std::string_view text, const TextFont& font);
    bool IsFontCached(std::string_view text, const TextFont& font);
    TextMetrics MeasureText(std::string_view text, const TextFont& font, bool include_ink = false);

    // The window canvas extent in physical pixels. Readback requires an idle, previously presented window canvas.
    PixelSize GetCanvasSize() const;
    Image ReadPixels(PixelRegion region) const;
    Image ReadPixels() const;
    Stats GetStats() const;

  private:
    friend class Window;
    explicit Canvas(Window& window) noexcept : window_(window) {}
    FrameResult DrawFrame(const std::function<void(Frame&)>& draw);
    Window& window_;
};

// Font selection shared by cache management, measurement and drawing. An absent face selects the window font.
struct TextFont
{
    float size = 16;
    std::optional<Canvas::FontFace> face{};
};

// Borrowed recording context, valid only inside the synchronous Render callback.
class Frame
{
  public:
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
    void Cancel();
    PixelSize GetPixelSize() const;

    // Clears the intersection of the given logical region and this frame's redraw region to transparent black.
    // Ignores the current transform and user clipping.
    void ClearTargetRegion(Rect rect);

    // Fills the entire rectangle and composites an optional inward border over the fill.
    // An explicit border color defaults to one logical point wide.
    void DrawRect(Rect rect, Color fill, Canvas::Border border = {color_transparent, 0});

    // Draws the rectangle's four corners with the same radius. Radius and border width are measured in logical points.
    void DrawRoundedRect(Rect rect, float radius, Color fill, Canvas::Border border = {color_transparent, 0});

    // Draws a rectangle with individually specified corner radii, including an optional inward border.
    void DrawRoundedRect(Rect rect, Canvas::CornerRadii radii, Color fill, Canvas::Border border = {color_transparent, 0});

    // Draws the rectangle's inner outline with the same corner radius.
    void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1);

    // Draws the rectangle's inner outline with four independent corner radii.
    void DrawRoundedOutline(Rect rect, Canvas::CornerRadii radii, Color color, float thickness = 1);

    // Draws a filled circle in the active frame. Center and radius retain logical subpixel precision.
    // Throws UsageError if the radius is negative or cannot participate in effective drawing.
    void DrawCircle(Point center, float radius, Color color);

    // Strokes inward along the circumference. Zero thickness skips drawing, and a thickness reaching the radius fills the whole circle.
    void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1);

    // Draws an antialiased triangle based on destination pixel area coverage. Collinear vertices produce no shape.
    void DrawTriangle(Point a, Point b, Point c, Color color);

    // Draws triangles from logical positions, normalized UVs, and interpolated vertex colors. Empty indices select consecutive vertex triples.
    // Optional textures use linear filtering. The draw copies all vertices and indices and retains its texture.
    void DrawMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices = {},
                    const std::optional<TextureView>& texture = std::nullopt);

    // Selects the blend mode for subsequent draws in the active frame. Each new frame starts in Alpha mode.
    void SetBlendMode(Canvas::BlendMode mode);
    Canvas::BlendMode GetBlendMode() const;

    // Draws a round-capped line segment in logical points. Identical endpoints produce a round dot.
    // `thickness` — Full width between both sides of the segment.
    void DrawLine(Point from, Point to, Color color, float thickness = 1);

    void DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options);
    void DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness = 1, int segments = 32);
    // Validates the glyphs for all lines before recording this run.
    void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, const TextFont& font,
                  Canvas::Align align = Canvas::Align::Left, float line_spacing = 1);
    void DrawShader(Rect destination, const Shader& shader, const Shader::Parameters& parameters = {});
    void DrawShader(Rect destination, const Shader& shader, const TextureView& source, const Shader::Parameters& parameters = {});
    void DrawShader(Rect destination, const Shader& shader, std::span<const TextureView> sources, const Shader::Parameters& parameters = {});
    void DrawTexture(Rect destination, const TextureView& texture, const Canvas::TextureOptions& options = {});
    // Right-multiplies a local transform onto the current matrix in the active frame. Translation components are in logical points.
    void PushTransform(const Transform2D& transform);

    // Restores the transform from before the push.
    // Throws UsageError if the transform stack is empty.
    void PopTransform();

    // Restores the current transform to identity. Saved transforms remain available.
    void ResetTransform();

    // Reads the active frame's current affine transform, with translation expressed in logical points.
    Transform2D GetTransform() const;

    // Replaces the current clipping region using drawing target logical coordinates. An empty region clips out all drawing.
    void SetScissor(Rect rect);

    // Saves the current clipping region and intersects it with the given drawing target logical rectangle.
    void PushScissor(Rect rect);

    // Restores the clipping region from before the push.
    // Throws UsageError if the clipping stack is empty.
    void PopScissor();

    // Restores the current clipping region to this frame's redraw region; pushed regions can still be restored.
    void ClearScissor();

  private:
    friend class Canvas;
    explicit Frame(Renderer& renderer) noexcept : renderer_(renderer) {}
    Renderer& renderer_;
};
}

#ifdef VK_WINDOW_LIB_RESTORE_DRAW_TEXT
#pragma pop_macro("DrawText")
#undef VK_WINDOW_LIB_RESTORE_DRAW_TEXT
#endif
