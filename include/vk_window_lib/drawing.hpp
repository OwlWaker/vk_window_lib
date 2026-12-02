#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Texture;
class Window;

/** @brief Records frames and prepares text for one window. */
class Canvas
{
  public:
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    /** @brief Cumulative drawing and presentation statistics for the window, and upload statistics for its shared device.
     * Use the difference between two readings to measure work over an interval. */
    struct Stats
    {
        /** @brief Number of draws actually recorded into the Vulkan command buffer after batching. */
        uint64_t recorded_draws = 0;
        /** @brief Bytes written to the shared device's upload staging area, including alignment padding. */
        uint64_t texture_upload_bytes = 0;
        /** @brief Number of upload batches submitted by the shared device. */
        uint64_t upload_submissions = 0;
        /** @brief Cumulative milliseconds spent waiting on the shared device's upload fences. */
        double upload_wait_ms = 0;
        /** @brief Total pixels covered by recorded canvas-to-swapchain conversions. */
        uint64_t presentation_copy_pixels = 0;
    };

    /** @brief Controls how each line's layout width is placed within the horizontal region. */
    enum class Align
    {
        /** @brief Aligns the left side of each line with the region's left boundary. */
        Left,
        /** @brief Centers each line horizontally within the region. */
        Center,
        /** @brief Aligns the right side of each line with the region's right boundary. */
        Right,
    };

    /** @brief Four corner radii ordered clockwise starting from the top-left corner. */
    struct CornerRadii
    {
        /** @brief Radius of the rectangle's top-left corner. */
        float top_left = 0.0f;
        /** @brief Radius of the rectangle's top-right corner. */
        float top_right = 0.0f;
        /** @brief Radius of the rectangle's bottom-right corner. */
        float bottom_right = 0.0f;
        /** @brief Radius of the rectangle's bottom-left corner. */
        float bottom_left = 0.0f;
    };

    /** @brief Selects the window's font and glyph cache budget. */
    struct Font
    {
        /** @brief Optional font file path. An empty path uses the system fallback. */
        std::string path;
        /** @brief Edge length of the single-channel square atlas in pixels, at least 16. */
        int atlas_size = 1024;
        /** @brief Maximum number of atlas pages a single pixel font size may publish, at least one. */
        int max_pages = 4;
        /** @brief Maximum number of pixel font sizes kept by this window. When the budget is exceeded,
         * the least recently prepared other size is evicted. */
        int max_size_caches = 8;
        /** @brief Loads the font when creating the window if true. */
        bool eager = false;
    };

    /** @brief Single-line measurements in logical points. */
    struct TextMetrics
    {
        float width = 0.0f;
        float ascent = 0.0f;
        float descent = 0.0f;
        float line_gap = 0.0f;
        float ink_top = 0.0f;
        float ink_bottom = 0.0f;
    };

    /** @brief Submits the active frame. Recording ends whether this returns or throws. @pre Redraw or RedrawRegion returned true. */
    void Present();

    /** @brief Aborts unsubmitted drawing. Can be called directly when no frame is active.
     * The canvas may already contain part of the aborted recording, so the next partial redraw may require a full Redraw first. */
    void CancelDrawing() noexcept;

    /// @brief Prepares, outside a frame, the code points, layout glyphs, and horizontal subpixel phase for a whole UTF-8 text run.
    /// @param text The complete text that will be drawn.
    /// @param font_size Logical font size, converted to an integer pixel font size using the current display scale.
    /// @exception FontUsageError The pixel font size is outside the allowed range, or the font lacks required glyphs.
    void CacheText(std::string_view text, float font_size);

    /** @brief Removes cached codepoints and shaped glyph keys for the given logical font size, outside a frame.
     * Other text sharing those keys is affected too. */
    void RemoveTextCache(std::string_view text, float font_size);

    /** @brief Draws a rectangle with an optional border in the active frame's logical coordinates.
     * @param thickness Inward border width in logical points. Zero means no border. */
    void DrawRect(Rect rect, Color fill, Color border = {}, float thickness = 0);

    /** @brief Draws the rectangle's four corners with the same radius. Radius and border width are measured in logical points. */
    void DrawRoundedRect(Rect rect, float radius, Color fill, Color border = {}, float thickness = 0);

    /** @brief Draws a rectangle with individually specified corner radii, including an optional inward border. */
    void DrawRoundedRect(Rect rect, CornerRadii radii, Color fill, Color border = {}, float thickness = 0);

    /** @brief Draws the rectangle's inner outline with the same corner radius. */
    void DrawRoundedOutline(Rect rect, float radius, Color color, float thickness = 1);

    /** @brief Draws the rectangle's inner outline with four independent corner radii. */
    void DrawRoundedOutline(Rect rect, CornerRadii radii, Color color, float thickness = 1);

    /** @brief Draws a fading shadow outside a rectangle with uniform corner radii.
     * @param spread Logical distance the shadow spreads beyond the body bounds. */
    void DrawShadow(Rect rect, float radius, Color color, float spread);

    /** @brief Draws a fading shadow outside a rectangle with individually specified corner radii.
     * @param spread Logical distance the shadow spreads beyond the body bounds. */
    void DrawShadow(Rect rect, CornerRadii radii, Color color, float spread);

    /** @brief Draws a filled circle in the active frame. Center and radius retain logical subpixel precision.
     * @exception UsageError The radius is negative or cannot participate in effective drawing. */
    void DrawCircle(Point center, float radius, Color color);

    /** @brief Strokes inward along the circumference. Zero thickness skips drawing, and a thickness reaching the radius fills the whole circle. */
    void DrawCircleOutline(Point center, float radius, Color color, float thickness = 1);

    /** @brief Draws an antialiased triangle based on destination pixel area coverage. Collinear vertices produce no shape. */
    void DrawTriangle(Point a, Point b, Point c, Color color);

    /** @brief Draws a round-capped line segment in logical points. Identical endpoints produce a round dot.
     * @param thickness Full width between both sides of the segment. */
    void DrawLine(Point from, Point to, Color color, float thickness = 1);

    /// @brief Draws UTF-8 text using pre-cached glyphs, splitting lines on newline characters.
    /// @param rect x and w define the horizontal alignment span of each line, y is the layout top of the first line,
    /// and h does not participate in layout.
    /// @param font_size Must correspond to the logical font size used when the glyphs were prepared.
    /// @param align Horizontal alignment of each line.
    /// @param line_spacing Positive ratio of adjacent baseline spacing to the line height.
    /// @exception FontUsageError Thrown before any text command is recorded when the whole text run has missing glyphs.
    void DrawText(Rect rect, std::string_view text, Color color, float font_size, Align align = Align::Left, float line_spacing = 1);

    /// @brief Draws the entire texture into a logical rectangle, rotated clockwise about its center.
    /// @param nearest Uses nearest-neighbor sampling when true, linear sampling otherwise.
    /// @param tint sRGB tint multiplied with the texture's passthrough color; alpha also scales opacity.
    /// @exception UsageError The texture is invalid, does not belong to this window's device, or the transformed coordinates are not representable.
    void DrawTexture(Rect destination, const Texture& texture, float rotation = 0, bool nearest = false, Color tint = {1, 1, 1, 1});

    /// @brief Draws a source pixel rectangle of the texture into a logical rectangle, rotated clockwise about its center.
    /// @param source Source rectangle in texture pixel coordinates, which must lie entirely inside the texture.
    /// @exception UsageError The texture or source rectangle is invalid, does not belong to this window's device,
    /// or the transformed coordinates are not representable.
    void DrawTexture(Rect destination, const Texture& texture, Rect source, float rotation = 0, bool nearest = false, Color tint = {1, 1, 1, 1});

    /** @brief Right-multiplies a local transform onto the current matrix in the active frame. Translation components are in logical points. */
    void PushTransform(const Transform2D& transform);

    /** @brief Restores the transform from before the push. @exception UsageError The transform stack is empty. */
    void PopTransform();

    /** @brief Clears the transform stack and restores the identity matrix. */
    void ResetTransform();

    /** @brief Replaces the current clipping region using drawing target logical coordinates. An empty region clips out all drawing. */
    void SetScissor(Rect rect);

    /** @brief Saves the current clipping region and intersects it with the given drawing target logical rectangle. */
    void PushScissor(Rect rect);

    /** @brief Restores the clipping region from before the push. @exception UsageError The clipping stack is empty. */
    void PopScissor();

    /** @brief Restores the current clipping region to this frame's redraw region; pushed regions can still be restored. */
    void ClearScissor();

    /** @brief Clears the intersection of the given logical region and this frame's redraw region to transparent black,
     * ignoring the current transform and user clipping. */
    void ClearRect(Rect rect);

    /** @brief Attempts to begin a full-frame draw, resetting transform and clipping and compositing the background.
     * @return true on success, after which Present or CancelDrawing must be called; false when drawing is temporarily unavailable. */
    bool Redraw(Color background = {});

    /// @brief Redraws one rectangle in window logical coordinates, filling the background and preserving
    /// previously presented pixels outside the region.
    /// @return true on success, after which Present or CancelDrawing must be called; false when there is no valid full frame,
    /// the region is empty after clipping, or drawing is temporarily unavailable.
    bool RedrawRegion(Rect region, Color background = {});

    /** @brief Queries whether presentation should be retried, letting the caller schedule the next Redraw. */
    bool NeedsPresentationRetry() const;

    /** @brief Queries the health of the Vulkan drawing backend and its resources. */
    bool IsDrawingUsable() const noexcept;

    /** @brief Checks, outside a frame, the code points and layout glyphs required by the whole text.
     * @return true when the cache is complete. Empty text is also true when the font size is valid. */
    bool IsFontCached(std::string_view text, float font_size);

    /** @brief Reads cumulative drawing and presentation statistics for this window and upload statistics for its shared device. */
    Stats GetStats() const;

    /** @brief Reads the physical pixel extent of the canvas used by drawing and ReadPixels. */
    PixelSize GetPixelSize() const;

    /// @brief Reads back a canvas region outside a frame as top-left-origin passthrough sRGB RGBA8.
    /// @param region Canvas physical pixel region, which must lie entirely inside GetPixelSize().
    /// @exception UsageError The window is drawing, no frame has been presented yet, or the region is out of bounds.
    std::vector<std::uint8_t> ReadPixels(PixelRegion region) const;

    /** @brief Reads the active frame's current affine transform, with translation expressed in logical points. */
    Transform2D GetTransform() const;

    /** @brief Measures a single line outside a frame. Requesting ink bounds requires CacheText first. */
    TextMetrics MeasureText(std::string_view text, float font_size, bool include_ink = false);

  private:
    friend class Window;
    explicit Canvas(Window& window) noexcept : window_(window) {}

    Window& window_;
};
}
