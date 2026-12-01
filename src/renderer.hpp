#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/texture.hpp>

#include "draw_list.hpp"
#include "geometry.hpp"
#include "vulkan/context.hpp"

namespace vk_window_lib
{
/** @brief Owns one window's drawing state and records validated primitives into its frame.
 * Window's public drawing methods convert logical points and are implemented against the private recording helpers of this class,
 * so a drawing operation has a single public declaration instead of a mirrored internal one. */
class Renderer
{
  public:
    /** @brief Initializes the window's Vulkan backend and optionally loads the font immediately per configuration. */
    Renderer(void* native_window, bool transparent, bool vsync, const FontOptions& options, const GraphicsDevice& device);
    Renderer(const Renderer&) = delete;
    /** @brief Cancels unfinished frames before destroying the glyph atlases and backend. */
    ~Renderer();
    Renderer& operator=(const Renderer&) = delete;

    /** @brief Returns the shared graphics device used by this window. */
    GraphicsDevice GetGraphicsDevice() const;
    /** @brief Creates a texture on this window's shared device outside a frame. */
    Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, TextureOptions options = {});
    /** @brief Replaces the current clip within the frame's redraw region and preserves the clipping stack. */
    void SetScissor(LogicalRect rect);
    /** @brief Saves the current clipping region and intersects it with the given target logical rectangle. */
    void PushScissor(LogicalRect rect);
    /** @brief Restores the clipping region from before the push. @exception UsageError The clipping stack is empty. */
    void PopScissor();
    /** @brief Restores the clipping region to this frame's redraw region; pushed regions can still be restored. */
    void ClearScissor();
    /** @brief Right-multiplies a local transform into the current matrix in the active frame. Translation components are in logical points. */
    void PushTransform(const Transform2D& transform);
    /** @brief Restores the transform from before the push. @exception UsageError The transform stack is empty. */
    void PopTransform();
    /** @brief Clears the transform stack and restores the identity matrix. */
    void ResetTransform();
    /** @brief Submits the active frame. Recording ends whether it returns or throws. @pre Drawing started successfully. */
    void Present();
    /** @brief Cancels the current unsubmitted recording and resets the frame state. Repeated cancellation is safe. */
    void Cancel() noexcept;
    /** @brief Passes the physical size reported by GLFW to the swapchain. */
    void SetDrawableSize(PixelSize size);
    /** @brief Rejects operations that are only allowed outside a frame. @param operation Call name used in the exception message. */
    void RequireIdle(std::string_view operation) const;

    /** @brief Returns whether presentation should be retried so the caller can schedule another Redraw. */
    bool NeedsPresentationRetry() const;
    /** @brief Acquires a drawing target for the full frame or the given region when the window can present, and records the background. */
    bool Redraw(Color background, bool can_present, std::optional<LogicalRect> region);
    /** @brief Returns whether the Vulkan backend still has a usable device and synchronization state. */
    bool IsUsable() const noexcept;

    /** @brief Returns draw, upload and conversion statistics accumulated by this window's backend since creation. */
    RenderStats GetRenderStats() const;
    /** @brief Reads back a canvas region as straight sRGB RGBA8 outside a frame. */
    std::vector<std::uint8_t> ReadPixels(PixelRegion region) const;
    /** @brief Returns the active frame's current affine transform, with translation in logical points. */
    Transform2D GetTransform() const;

  private:
    friend class Window;

    /** @brief Stores the current logical-point to pixel scale. @pre The window has no active frame. */
    void SetDisplayScale(float display_scale);

    // Window checks that no frame is active and synchronizes the display scale before these text operations.
    /** @brief Prepares codepoints, shaped glyphs and horizontal subpixel phases for the complete UTF-8 text at a logical font size. */
    void CacheText(std::string_view text, float font_size);
    /** @brief Removes cached codepoints for the given logical font size, including those shared with other text. */
    void RemoveTextCache(std::string_view text, float font_size);
    /** @brief Checks whether all required codepoints and shaped glyphs are cached. */
    bool IsFontCached(std::string_view text, float font_size);
    /** @brief Returns the widest line's layout width, including whitespace advances, in logical points. */
    float GetTextWidth(std::string_view text, float font_size);
    /** @brief Returns the sum of ascent, descent and line gap in logical points. */
    float GetLineHeight(float font_size);
    /** @brief Returns the primary font's ascent, descent and line gap in logical points. */
    LineMetrics GetLineMetrics(float font_size);
    /** @brief Measures cached single-line ink relative to the baseline, with positive logical coordinates downward. */
    TextInkBounds GetTextInkBounds(std::string_view text, float font_size);

    /** @brief Initializes the canvas, clipping and transform from the backend's actual pixel size. */
    void PrepareFrame(PixelSize size, PixelRegion region);
    /** @brief Runs one drawing operation. Invalid arguments roll back only newly added commands; other exceptions cancel the whole frame. */
    template <class Operation, class... Args> void RecordDrawing(Operation operation, Args&&... args);
    /** @brief Validates and appends the fill and stroke of a local-pixel rectangle, snapping to pixels when needed. */
    void RecordRect(Rect rect, CornerRadii radii, Color fill, Color border, float border_width, bool snap_to_pixels);
    /** @brief Maps a circle or inner ring to a pixel rectangle with four equal corner radii. */
    void RecordCircle(LogicalPoint center, float radius, Color color, std::optional<float> thickness);
    /** @brief Validates shadow parameters and records the body and spread in local pixel space. */
    void RecordShadow(Rect rect, CornerRadii radii, Color color, float spread);
    /** @brief Converts the visible triangle area into a target-pixel coverage mesh and appends the command. */
    void RecordTriangle(Point first, Point second, Point third, Color color);
    /** @brief Records a round-capped line segment from local pixel endpoints and a full width. */
    void RecordLine(Point from, Point to, Color color, float thickness);
    /** @brief Validates the cache of every non-empty line first, then records using horizontal alignment and baseline positions. */
    void RecordText(Rect rect, std::string_view text, Color color, float font_size, TextAlign align, float line_spacing);
    /** @brief Validates the texture, source rectangle and rotation, then records the quad in target pixel space. */
    void RecordTexture(Rect destination, const Texture& texture, std::optional<Rect> source, float rotation, bool nearest, Color tint);
    /** @brief Rounds a framebuffer rectangle and intersects it with the redraw region. */
    PixelRegion ClipToFrame(FramebufferRect rect) const;
    /** @brief Clips a pixel region to the canvas and records a transparent clear. */
    void RecordClear(FramebufferRect rect);
    /** @brief Verifies that a drawing frame is active when called. */
    void RequireActiveFrame() const;
    /** @brief Resets the active-frame flag and releases the commands it holds. */
    void FinishFrame() noexcept;
    /** @brief Restores the identity transform and removes all stack entries. */
    void ClearTransforms() noexcept;
    /** @brief Rounds a logical font size to a valid integer pixel size at the current scale. */
    int ToPixelFontSize(float size) const;

    /** @brief Converts four logical-point radii into local pixels. */
    CornerRadii ToPixelRadii(CornerRadii radii) const;
    /** @brief Snaps edges to pixels in the default drawing space. Explicit transforms keep subpixel precision. */
    Rect SnapUntransformedRect(Rect rect) const;
    /** @brief Multiplies by the current display scale to obtain physical pixel coordinates. */
    Point ToFramebuffer(LogicalPoint point) const;
    /** @brief Multiplies by the current display scale to obtain physical pixel coordinates. */
    Rect ToFramebuffer(LogicalRect rect) const;
    /** @brief Validates a logical rectangle and checks that the converted pixel coordinates remain representable. */
    FramebufferRect ToFramebufferRegion(LogicalRect rect) const;

    /** @brief Loads the window's configured font on demand and creates the glyph atlas manager. */
    FontRenderer& GetFont();
    /** @brief Finds the window's configured font without loading it. */
    FontRenderer* FindFont() const;

    /** @brief Borrowed by the font and drawing commands; must be destroyed after those members. */
    VulkanContext backend_;
    DrawList list_;
    std::string font_path_;
    FontConfig font_config_{};
    Transform2D transform_{};
    std::vector<Transform2D> transform_stack_;
    PixelSize frame_size_{};
    PixelRegion frame_region_{};
    PixelRegion frame_scissor_{};
    std::vector<PixelRegion> scissor_stack_;
    bool frame_active_ = false;
    float display_scale_ = 1.0f;
    FontRenderer* font_ = nullptr;
};

}
