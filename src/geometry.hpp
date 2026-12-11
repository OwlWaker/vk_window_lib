#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <variant>
#include <vector>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/types.hpp>

#include "shader_inputs.hpp"

namespace vk_window_lib
{
enum class BeginFrameResult
{
    Started,
    Empty,
    NeedsFullRedraw,
    Retry
};

// A framebuffer rectangle whose coordinates and edges are finite.
class FramebufferRect
{
  public:
    explicit FramebufferRect(Rect rect);
    Rect Get() const noexcept
    {
        return rect_;
    }

  private:
    Rect rect_;
};

// Generates rectangle corners in top-left, top-right, bottom-right, bottom-left order.
std::array<Point, 4> GetRectCorners(Rect rect);

// Validates that a value is representable as a finite float.
// Throws UsageError if the value is NaN or infinite.
void RequireFinite(float value);
// Validates that both point coordinates are finite.
void RequirePoint(Point point);
// Validates that all four corner radii are finite and nonnegative.
void RequireRadii(Canvas::CornerRadii radii);
// Validates that the rectangle's coordinates, size and computed bounds are finite.
void RequireRect(Rect rect);
// Validates that the region rectangle is finite with non-negative width and height.
void RequireRegion(Rect rect);
// Validates that all four color components are finite.
void RequireColor(Color color);
// Validates that every transform matrix component is finite.
void RequireTransform(const Transform2D& transform);
// Converts a coordinate to integer pixels, validating the representable range first.
int ToPixelCoordinate(double coordinate);
// Validates the transformed value, then safely converts from double to float.
float ToTransformFloat(double value);

// Clips a physical rectangle to the target, then rounds each edge to integer pixels.
PixelRegion ToClippedPixelRegion(FramebufferRect rect, PixelSize target);

// Checks whether a non-empty pixel region lies entirely inside the target.
bool PixelRegionFits(PixelRegion region, PixelSize target) noexcept;

struct VulkanTexture;

// A text vertex. The position is relative to the line origin before recording and converted to target pixels during recording. Texture coordinates
// are always normalized.
struct TextureVertex
{
    // Horizontal coordinate in the framebuffer.
    float x = 0.0f;
    // Vertical coordinate in the framebuffer.
    float y = 0.0f;
    // Normalized horizontal texture coordinate.
    float u = 0.0f;
    // Normalized vertical texture coordinate.
    float v = 0.0f;
};

// Coverage mesh vertex already in target pixel space.
struct CoverageVertex
{
    // Horizontal coordinate in the framebuffer.
    float x = 0.0f;
    // Vertical coordinate in the framebuffer.
    float y = 0.0f;
    // Fraction of this pixel segment covered by the primitive, in [0, 1].
    float coverage = 0.0f;
};

static_assert(std::is_standard_layout_v<TextureVertex> && sizeof(TextureVertex) == 4 * sizeof(float));
static_assert(std::is_standard_layout_v<CoverageVertex> && sizeof(CoverageVertex) == 3 * sizeof(float));
static_assert(std::is_trivially_copyable_v<TextureVertex> && std::is_trivially_copyable_v<CoverageVertex>);
static_assert(offsetof(TextureVertex, v) == 3 * sizeof(float));
static_assert(offsetof(TextureVertex, u) == 2 * sizeof(float));
static_assert(offsetof(CoverageVertex, coverage) == 2 * sizeof(float));

// Carries local coordinates for distance evaluation and target coordinates for rasterization.
struct ShapeVertex
{
    float local_x = 0.0f;
    float local_y = 0.0f;
    float screen_x = 0.0f;
    float screen_y = 0.0f;
};

static_assert(std::is_standard_layout_v<ShapeVertex> && sizeof(ShapeVertex) == 4 * sizeof(float));

// RGB is decoded to linear space. Premultiplication with opacity and coverage happens at rasterization time.
struct LinearColor
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

struct ClearCommand
{
    PixelRegion region;
};

struct RectCommand
{
    std::array<ShapeVertex, 4> corners;
    Rect rect;
    Canvas::CornerRadii radii;
    LinearColor color;
    LinearColor border{0, 0, 0, 0};
    float border_width = 0.0f;
};

struct LineCommand
{
    std::array<ShapeVertex, 4> corners;
    Point from;
    Point to;
    LinearColor color;
    float thickness = 1.0f;
    Point control1{};
    Point control2{};
    int segments = 1;
};

struct TextCommand
{
    std::shared_ptr<VulkanTexture> texture;
    std::vector<TextureVertex> vertices;
    LinearColor color;
};

struct MeshCommand
{
    std::vector<CoverageVertex> vertices;
    LinearColor color;
};

struct TextureCommand
{
    std::shared_ptr<VulkanTexture> texture;
    std::array<TextureVertex, 6> vertices;
    LinearColor tint;
    bool nearest = false;
    std::optional<PixelRect> source_pixels{};
};

struct ColoredMeshVertex
{
    TextureVertex position_uv;
    LinearColor color;
};

struct ColoredMeshCommand
{
    std::shared_ptr<VulkanTexture> texture;
    std::vector<ColoredMeshVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::optional<PixelRect> source_pixels{};
};

struct ShaderCommand
{
    std::shared_ptr<VulkanShader> shader;
    std::array<std::shared_ptr<VulkanTexture>, Shader::max_sources> textures;
    std::array<TextureVertex, 6> vertices;
    detail::ShaderPayload parameters;
};

// Holds one operation with the target-pixel clipping captured during recording.
struct DrawCommand
{
    PixelRegion scissor;
    std::variant<ClearCommand, RectCommand, LineCommand, TextCommand, MeshCommand, TextureCommand, ShaderCommand, ColoredMeshCommand> payload;
    Canvas::BlendMode blend = Canvas::BlendMode::Alpha;
};

// Computes clipped triangle coverage per target pixel row and returns a mesh with the transform applied.
std::vector<CoverageVertex> BuildTriangleCoverage(std::array<Point, 3> points, const Transform2D& transform, PixelSize target, PixelRegion scissor);

}
