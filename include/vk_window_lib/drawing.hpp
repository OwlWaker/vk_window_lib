#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/color_palette.hpp>
#include <vk_window_lib/shader.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Texture;
class Window;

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

    enum class RegionRedrawResult
    {
        Started,         // Draw the region, then present or cancel the frame.
        Empty,           // The requested region covers no pixels.
        NeedsFullRedraw, // Redraw the complete window to establish its contents.
        Retry            // Keep the request until the window can draw again.
    };

    enum class PresentResult
    {
        // The queue accepted the window or render texture frame.
        Presented,
        // The swapchain was out of date. Start a new full redraw when the window can draw again.
        Retry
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

    enum class Filter
    {
        Linear,
        Nearest
    };

    struct TextureOptions
    {
        // An empty source selects the entire texture.
        std::optional<Rect> source_pixels{};
        float rotation_degrees = 0.0f;
        Filter filter = Filter::Linear;
        Color tint = color_white;
    };

    // Selects the window's font and glyph atlas page size.
    struct Font
    {
        // Optional font file path. An empty path selects the macOS system UI font.
        std::string path;
        // Edge length of the single-channel square atlas in pixels, at least 16.
        int atlas_size = 1024;
        // Loads the font when creating the window if true.
        bool eager = false;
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

    // Begins a full redraw with the native window background resolved for its current appearance.
    bool Redraw();

    // Attempts to begin a full-frame draw, resetting transform and clipping and compositing the background.
    // Returns true on success, after which Present or CancelDrawing must be called; false when drawing is temporarily unavailable.
    bool Redraw(Color background);

    // Begins a full offscreen frame on a render texture from this device, using the window's logical point scale and glyph cache.
    // Present submits it for sampling without presenting the window. CancelDrawing preserves the last submitted texture contents.
    void RedrawTexture(const Texture& target, Color background = color_transparent);

    // Begins a partial redraw with the same native background used by Redraw().
    [[nodiscard]] RegionRedrawResult RedrawRegion(Rect region);

    // Redraws one rectangle in window logical coordinates, filling the background and preserving previously presented pixels outside the region.
    [[nodiscard]] RegionRedrawResult RedrawRegion(Rect region, Color background);

    // Submits the active frame. Recording ends whether this returns or throws.
    // Call after a successful Redraw, RedrawRegion or RedrawTexture. Offscreen submission returns Presented.
    [[nodiscard]] PresentResult Present();

    // Aborts unsubmitted drawing. Safe while idle. Cancelling a window frame may require a full Redraw before the next RedrawRegion.
    // Cancelling a texture frame preserves its last submitted pixels.
    void CancelDrawing() noexcept;

    // Queries the health of the Vulkan drawing backend and its resources.
    bool IsDrawingUsable() const noexcept;

    // Clears the intersection of the given logical region and this frame's redraw region to transparent black.
    // Ignores the current transform and user clipping.
    void ClearRect(Rect rect);

    // Fills the entire rectangle and composites an optional inward border over the fill.
    // An explicit border color defaults to one logical point wide.
    void DrawRect(Rect rect, Color fill, Border border = {color_transparent, 0});

    // Draws the rectangle's four corners with the same radius. Radius and border width are measured in logical points.
    void DrawRoundedRect(Rect rect, float radius, Color fill, Border border = {color_transparent, 0});

    // Draws a rectangle with individually specified corner radii, including an optional inward border.
    void DrawRoundedRect(Rect rect, CornerRadii radii, Color fill, Border border = {color_transparent, 0});

    // Draws the rectangle's inner outline with the same corner radius.
    void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1);

    // Draws the rectangle's inner outline with four independent corner radii.
    void DrawRoundedOutline(Rect rect, CornerRadii radii, Color color, float thickness = 1);

    // Draws a fading shadow outside a rectangle with uniform corner radii.
    // `spread` — Logical distance the shadow spreads beyond the body bounds.
    void DrawShadow(Rect rect, float radius, Color color, float spread);

    // Draws a fading shadow outside a rectangle with individually specified corner radii.
    // `spread` — Logical distance the shadow spreads beyond the body bounds.
    void DrawShadow(Rect rect, CornerRadii radii, Color color, float spread);

    // Draws a filled circle in the active frame. Center and radius retain logical subpixel precision.
    // Throws UsageError if the radius is negative or cannot participate in effective drawing.
    void DrawCircle(Point center, float radius, Color color);

    // Strokes inward along the circumference. Zero thickness skips drawing, and a thickness reaching the radius fills the whole circle.
    void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1);

    // Draws an antialiased triangle based on destination pixel area coverage. Collinear vertices produce no shape.
    void DrawTriangle(Point a, Point b, Point c, Color color);

    // Draws a round-capped line segment in logical points. Identical endpoints produce a round dot.
    // `thickness` — Full width between both sides of the segment.
    void DrawLine(Point from, Point to, Color color, float thickness = 1);

    // Prepares, outside a frame, the code points, layout glyphs, and horizontal subpixel phase for a whole UTF-8 text run.
    // Glyphs prepared at the same pixel size can be reused by other runs that require the same glyph keys.
    // `font_size` — Logical font size, converted to an integer pixel font size using the current display scale.
    // Throws FontUsageError if the pixel font size is outside the allowed range, or the font lacks required glyphs.
    // Atlas pages are added as needed. Throws FontCapacityError if a glyph exceeds the page size or the font face limit is reached.
    // Existing glyphs stay cached.
    void CacheText(std::string_view text, float font_size);

    // Removes cached codepoints and shaped glyph keys for the given logical font size, outside a frame. Other text sharing those keys is affected
    // too.
    void RemoveTextCache(std::string_view text, float font_size);

    // Checks, outside a frame, the code points and layout glyphs required by the whole text.
    // Returns true when the cache is complete. Empty text is also true when the font size is valid.
    bool IsFontCached(std::string_view text, float font_size);

    // Measures a single line outside a frame. Requesting ink bounds requires CacheText first.
    TextMetrics MeasureText(std::string_view text, float font_size, bool include_ink = false);

    // Draws UTF-8 text using pre-cached glyphs, splitting lines on LF or CRLF.
    // Each line is aligned within alignment_width logical points starting at top_left.x. The first line starts at top_left.y.
    // `font_size` — Must correspond to the logical font size used when the glyphs were prepared.
    // `align` — Horizontal alignment of each line.
    // `line_spacing` — Positive ratio of adjacent baseline spacing to the line height.
    // Throws FontUsageError before any text command is recorded when the whole text run has missing glyphs.
    void DrawText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Align align = Align::Left,
                  float line_spacing = 1);

    // Shades a logical rectangle in the active frame. An omitted source samples as opaque white.
    void DrawShader(Rect destination, const Shader& shader, const Texture* source = nullptr, const Shader::Parameters& parameters = {});

    // Draws the entire texture with linear filtering and a white tint.
    void DrawTexture(Rect destination, const Texture& texture);

    // Draws a texture into a logical rectangle. Source coordinates are in pixels, and rotation is clockwise around the destination center.
    void DrawTexture(Rect destination, const Texture& texture, const TextureOptions& options);

    // Right-multiplies a local transform onto the current matrix in the active frame. Translation components are in logical points.
    void PushTransform(const Transform2D& transform);

    // Restores the transform from before the push.
    // Throws UsageError if the transform stack is empty.
    void PopTransform();

    // Clears the transform stack and restores the identity matrix.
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

    // Reads the active render texture's physical extent, or the window canvas extent outside a texture frame.
    PixelSize GetCanvasSize() const;

    // Reads back the window canvas outside a frame as top-left-origin straight sRGB RGBA8.
    // `region` — Canvas physical pixel region, which must lie entirely inside GetCanvasSize().
    // Throws UsageError if the window is drawing, no frame has been presented yet, or the region is out of bounds.
    std::vector<std::uint8_t> ReadPixels(PixelRegion region) const;

    // Reads cumulative drawing and presentation statistics for this window.
    Stats GetStats() const;

  private:
    friend class Window;
    explicit Canvas(Window& window) noexcept : window_(window) {}

    Window& window_;
};
}
