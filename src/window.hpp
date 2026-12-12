#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/texture.hpp>
#include <vk_window_lib/types.hpp>
#include <vk_window_lib/window.hpp>

#include "geometry.hpp"
#include "input.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "runtime.hpp"
#include "text.hpp"
#include "vulkan/context.hpp"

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
        blend = Canvas::BlendMode::Alpha;
        ResetTransforms();
    }

    // Restores the identity transform and clears the transform stack.
    void ResetTransforms() noexcept
    {
        transform = {};
        transform_stack.clear();
    }

    Canvas::BlendMode blend = Canvas::BlendMode::Alpha;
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

// Owns one window's drawing state. Recording methods receive Canvas arguments in their public units and convert geometry to local pixels.
class Renderer
{
  public:
    // Initializes the window's Vulkan backend and optionally loads the font immediately per configuration.
    Renderer(GLFWwindow* window, WindowPresentationPath path, bool vsync, const Canvas::Font& options, const GraphicsDevice& device,
             Runtime& runtime);
    Renderer(const Renderer&) = delete;
    // Cancels unfinished frames before destroying the glyph atlases and backend.
    ~Renderer();
    Renderer& operator=(const Renderer&) = delete;

    // Returns the shared graphics device used by this window.
    GraphicsDevice GetDevice() const;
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
    // Restores the current matrix to identity while preserving pushed transforms.
    void ResetTransform();
    // Submits the active frame. Recording ends whether it returns or throws.
    // Call only after drawing starts successfully.
    FrameResult Present();
    // Cancels the current unsubmitted recording and resets the frame state. Repeated cancellation is safe.
    void Cancel() noexcept;
    // Passes the physical size reported by GLFW to the window presenter.
    void SetDrawableSize(PixelSize size);
    // Rejects operations that are only allowed outside a frame.
    // `operation` — Call name used in the exception message.
    void RequireIdle(std::string_view operation) const;

    // Acquires a drawing target for the full frame or the given region when the window can present, and records the background.
    BeginFrameResult Redraw(Color background, bool visible_and_not_minimized, std::optional<Rect> region);
    void RedrawTexture(const RenderTexture& target, Color background);

    // Returns the active frame's current affine transform, with translation in logical points.
    Transform2D GetTransform() const;

  private:
    friend class Window;
    friend class Canvas;
    friend class Frame;

    // Sets up the drawing state and background shared by window and offscreen frames.
    void BeginDrawing(PixelRegion region, bool full, Color background);

    // Stores the current logical-point to pixel scale.
    // Call only when the window has no active frame.
    void SetDisplayScale(float display_scale);

    // Runs one drawing operation. Invalid arguments roll back only newly added commands; other exceptions cancel the whole frame.
    template <class Operation, class... Args> void RecordDrawing(Operation operation, Args&&... args);
    void RecordRect(Rect rect_points, Canvas::CornerRadii radii_points, Color fill, Color border, float border_width_points);
    // The frame background and circles also use this rectangle primitive with dimensions already in pixels.
    void AppendPixelRect(Rect rect, Canvas::CornerRadii radii, Color fill, Color border, float border_width, bool snap_to_pixels);
    // Maps a circle or inner ring to a pixel rectangle with four equal corner radii.
    void RecordCircle(Point center, float radius, Color color, std::optional<float> thickness);
    // Converts the visible triangle area into a target-pixel coverage mesh and appends the command.
    void RecordTriangle(Point first_points, Point second_points, Point third_points, Color color);
    void RecordNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options);
    void RecordCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness, int segments);
    // Records a round-capped line segment with the given full width.
    void RecordLine(Point from_points, Point to_points, Color color, float thickness_points);
    // Validates the cache of every non-empty line first, then records using horizontal alignment and baseline positions.
    void RecordText(Point top_left, float alignment_width, std::string_view text, Color color, float font_size, Canvas::Align align,
                    float line_spacing, const Canvas::FontFace* face);
    // Validates the texture, source rectangle and rotation, then records the quad in target pixel space.
    void RecordTexture(Rect destination_points, const TextureView& texture, const Canvas::TextureOptions& options);
    void RecordMesh2D(std::span<const Canvas::Vertex2D> vertices, std::span<const std::uint32_t> indices, const std::optional<TextureView>& texture,
                      std::optional<PixelRect> source_pixels);
    void RecordShader(Rect destination, const Shader& shader, const Shader::Inputs& inputs, const Shader::Parameters& parameters);
    std::shared_ptr<VulkanTexture> GetSampledTexture(const TextureView& texture) const;
    std::array<TextureVertex, 6> MakeTextureQuad(Rect destination, Point uv_min, Point uv_max, float rotation) const;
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
    // Snaps edges to physical pixels when the composed transform is the identity.
    Rect SnapUntransformedRect(Rect rect) const;
    // Multiplies by the current display scale to obtain physical pixel coordinates.
    Point ToFramebuffer(Point point) const;
    // Multiplies by the current display scale to obtain physical pixel coordinates.
    Rect ToFramebuffer(Rect rect) const;
    // Validates a logical rectangle and checks that the converted pixel coordinates remain representable.
    FramebufferRect ToFramebufferRegion(Rect rect) const;

    // Loads the window's configured font on demand and creates the glyph atlas manager.
    FontRenderer& GetFont();
    FontRenderer& GetFont(const Canvas::FontFace& face) const;
    // Borrowed by the font and drawing commands; must be destroyed after those members.
    Runtime& runtime_;
    VulkanContext backend_;
    Canvas::Font font_options_;
    std::unique_ptr<FontRenderer> font_;
    std::vector<DrawCommand> commands_;
    void TrackRead(const std::shared_ptr<VulkanTexture>& texture);
    void ReleaseReads(std::size_t remaining) noexcept;
    std::vector<std::shared_ptr<VulkanTexture>> sampling_reads_;
    FrameState frame_;
    bool in_render_callback_ = false;
};

template <class Operation, class... Args> void Renderer::RecordDrawing(Operation operation, Args&&... args)
{
    RequireActiveFrame();
    const std::size_t first_command = commands_.size();
    const std::size_t first_read = sampling_reads_.size();
    try
    {
        (this->*operation)(std::forward<Args>(args)...);
    }
    catch (const UsageError&)
    {
        ReleaseReads(first_read);
        commands_.resize(first_command);
        throw;
    }
    catch (...)
    {
        Cancel();
        throw;
    }
}

// Deleter that releases a GLFW window on its owning main thread.
struct DestroyWindow
{
    void operator()(GLFWwindow* window) const noexcept;
};

// Stores the runtime, GLFW window, renderer, interaction policy and event context in dependency order, releasing them in reverse order on
// destruction.
struct Window::Impl
{
    Runtime runtime;
    const bool transparent_framebuffer_;
    const bool allow_fullscreen_;
    std::unique_ptr<GLFWwindow, DestroyWindow> window;
    Renderer renderer;
    WindowEvents events;
    std::unique_ptr<void, TouchObserverRelease> touch_observer_;
    Window::SizeLimits size_limits_;
    Window& owner_;
    std::unique_ptr<void, BackdropRelease> backdrop_;
    Window::Backdrop backdrop_options_{};

    static std::unique_ptr<Impl> Create(Window& owner, const Window::Options& options);
    Impl(Window& owner, const Window::Options& options, WindowPresentationPath path);

    // Binds native callbacks and applies initial window options after Window owns the implementation object.
    void ConfigureNativeWindow(const Window::Options& options);

    // Synchronizes the current GLFW framebuffer pixel size to the drawing target.
    void SynchronizeDrawableSize();

    // Checks that the window is outside a frame, then synchronizes the current display scale to the renderer.
    Renderer& SynchronizeScale(std::string_view operation);

    // Synchronizes the display scale and drawable size, then asks the renderer to begin a frame.
    BeginFrameResult Redraw(Color background, std::optional<Rect> region = std::nullopt);

    // Updates the native and library size limits and clamps the current size in windowed mode.
    void ApplySizeLimits(const Window::SizeLimits& limits);
    // Reads the client size in native coordinates.
    void GetContentSize(int& width, int& height) const;
    // Shows the window and applies the requested activation policy.
    void Show(bool activate);
    // Rejects operations only allowed in normal windowed mode.
    // Throws UsageError if the window is fullscreen.
    void RequireWindowed() const;

    // Reads the native fullscreen state.
    bool IsFullscreen() const;
    // Reads GLFW's window edge resize flag.
    bool IsResizable() const;
    // Replaces and rebuilds the window backdrop; removes the existing view when options.material is None.
    void ApplyBackdrop(const Window::Backdrop& options);
};
}
