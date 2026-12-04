#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "geometry.hpp"
#include "text.hpp"
#include "vulkan/context.hpp"
#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/texture.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// Owns the mutable canvas, clipping, transform, and recording state for one frame.
struct FrameState
{
    // Starts a frame with the given physical size and redraw region.
    void Begin(PixelSize new_size, PixelRegion new_region)
    {
        size = new_size;
        region = new_region;
        scissor = new_region;
        scissor_stack.clear();
        ResetTransforms();
    }

    // Restores the identity transform and clears the transform stack.
    void ResetTransforms() noexcept
    {
        transform = {};
        transform_stack.clear();
    }

    PixelSize size{};
    PixelRegion region{};
    PixelRegion scissor{};
    std::vector<PixelRegion> scissor_stack;
    Transform2D transform{};
    std::vector<Transform2D> transform_stack;
    bool active = false;
    bool full = false;
    float display_scale = 1.0f;
};

class Runtime;

// Owns one window's drawing state and records validated primitives into its frame. Window's public drawing methods convert logical points and are
// implemented against the private recording helpers of this class, so a drawing operation has a single public declaration instead of a mirrored
// internal one.
class Renderer
{
  public:
    // Initializes the window's Vulkan backend and optionally loads the font immediately per configuration.
    Renderer(void* native_window, bool transparent, bool vsync, const Canvas::Font& options, const GraphicsDevice& device, Runtime& runtime);
    Renderer(const Renderer&) = delete;
    // Cancels unfinished frames before destroying the glyph atlases and backend.
    ~Renderer();
    Renderer& operator=(const Renderer&) = delete;

    // Returns the shared graphics device used by this window.
    GraphicsDevice GetGraphicsDevice() const;
    // Replaces the current clip within the frame's redraw region and preserves the clipping stack.
    void SetScissor(Rect rect);
    // Saves the current clipping region and intersects it with the given target logical rectangle.
    void PushScissor(Rect rect);
    // Restores the clipping region from before the push.
    // Throws UsageError if the clipping stack is empty.
    void PopScissor();
    // Restores the clipping region to this frame's redraw region; pushed regions can still be restored.
    void ClearScissor();
    // Right-multiplies a local transform into the current matrix in the active frame. Translation components are in logical points.
    void PushTransform(const Transform2D& transform);
    // Restores the transform from before the push.
    // Throws UsageError if the transform stack is empty.
    void PopTransform();
    // Clears the transform stack and restores the identity matrix.
    void ResetTransform();
    // Submits the active frame. Recording ends whether it returns or throws.
    // Call only after drawing starts successfully.
    void Present();
    // Cancels the current unsubmitted recording and resets the frame state. Repeated cancellation is safe.
    void Cancel() noexcept;
    // Passes the physical size reported by GLFW to the swapchain.
    void SetDrawableSize(PixelSize size);
    // Rejects operations that are only allowed outside a frame.
    // `operation` — Call name used in the exception message.
    void RequireIdle(std::string_view operation) const;

    // Acquires a drawing target for the full frame or the given region when the window can present, and records the background.
    bool Redraw(Color background, bool can_present, std::optional<Rect> region);

    // Returns the active frame's current affine transform, with translation in logical points.
    Transform2D GetTransform() const;

  private:
    friend class Window;
    friend class Canvas;

    // Stores the current logical-point to pixel scale.
    // Call only when the window has no active frame.
    void SetDisplayScale(float display_scale);

    // Runs one drawing operation. Invalid arguments roll back only newly added commands; other exceptions cancel the whole frame.
    template <class Operation, class... Args> void RecordDrawing(Operation operation, Args&&... args);
    // Validates and appends the fill and stroke of a local-pixel rectangle, snapping to pixels when needed.
    void RecordRect(Rect rect, Canvas::CornerRadii radii, Color fill, Color border, float border_width, bool snap_to_pixels);
    // Maps a circle or inner ring to a pixel rectangle with four equal corner radii.
    void RecordCircle(Point center, float radius, Color color, std::optional<float> thickness);
    // Validates shadow parameters and records the body and spread in local pixel space.
    void RecordShadow(Rect rect, Canvas::CornerRadii radii, Color color, float spread);
    // Converts the visible triangle area into a target-pixel coverage mesh and appends the command.
    void RecordTriangle(Point first, Point second, Point third, Color color);
    // Records a round-capped line segment from local pixel endpoints and a full width.
    void RecordLine(Point from, Point to, Color color, float thickness);
    // Validates the cache of every non-empty line first, then records using horizontal alignment and baseline positions.
    void RecordText(Rect rect, std::string_view text, Color color, float font_size, Canvas::Align align, float line_spacing);
    // Validates the texture, source rectangle and rotation, then records the quad in target pixel space.
    void RecordTexture(Rect destination, const Texture& texture, std::optional<Rect> source, float rotation, bool nearest, Color tint);
    // Rounds a framebuffer rectangle and intersects it with the redraw region.
    PixelRegion ClipToFrame(FramebufferRect rect) const;
    // Clips a logical region to the canvas and records a transparent clear.
    void RecordClear(Rect rect);
    // Verifies that a drawing frame is active when called.
    void RequireActiveFrame() const;
    // Resets the active-frame flag and releases the commands it holds.
    void FinishFrame() noexcept;
    // Rounds a logical font size to a valid integer pixel size at the current scale.
    int ToPixelFontSize(float size) const;

    // Converts four logical-point radii into local pixels.
    Canvas::CornerRadii ToPixelRadii(Canvas::CornerRadii radii) const;
    // Snaps edges to pixels in the default drawing space. Explicit transforms keep subpixel precision.
    Rect SnapUntransformedRect(Rect rect) const;
    // Multiplies by the current display scale to obtain physical pixel coordinates.
    Point ToFramebuffer(Point point) const;
    // Multiplies by the current display scale to obtain physical pixel coordinates.
    Rect ToFramebuffer(Rect rect) const;
    // Validates a logical rectangle and checks that the converted pixel coordinates remain representable.
    FramebufferRect ToFramebufferRegion(Rect rect) const;

    // Loads the window's configured font on demand and creates the glyph atlas manager.
    FontRenderer& GetFont();
    // Borrowed by the font and drawing commands; must be destroyed after those members.
    Runtime& runtime_;
    VulkanContext backend_;
    Canvas::Font font_options_;
    std::unique_ptr<FontRenderer> font_;
    std::vector<DrawCommand> commands_;
    FrameState frame_;
};

template <class Operation, class... Args> void Renderer::RecordDrawing(Operation operation, Args&&... args)
{
    RequireActiveFrame();
    const auto first_command = commands_.size();
    try
    {
        (this->*operation)(std::forward<Args>(args)...);
    }
    catch (const UsageError&)
    {
        commands_.resize(first_command);
        throw;
    }
    catch (...)
    {
        Cancel();
        throw;
    }
}

}
