#include <algorithm>
#include <array>
#include <cmath>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/scene2d.hpp>

#include "geometry.hpp"
#include "window.hpp"

namespace vk_window_lib
{
Transform2D Camera2D::GetTransform() const
{
    if (!std::isfinite(zoom) || zoom <= 0) throw ArgumentError("Camera zoom must be finite and positive");

    return Transform2D::Translation(offset.x, offset.y) * Transform2D::Rotation(rotation_degrees) * Transform2D::Scale(zoom, zoom) *
           Transform2D::Translation(-target.x, -target.y);
}

Point Camera2D::WorldToScreen(Point world) const
{
    return GetTransform().ToTransformed(world);
}

Point Camera2D::ScreenToWorld(Point screen) const
{
    Transform2D inverse;

    if (!GetTransform().TryInvert(inverse)) throw ArgumentError("The camera inverse exceeds the coordinate range");

    return inverse.ToTransformed(screen);
}

static std::array<float, 4> PatchAxis(float origin, float length, float first, float last)
{
    double scale = 1;
    const double borders = double(first) + last;

    if (borders > length) scale = length / borders;

    return {origin, ToTransformFloat(origin + first * scale), ToTransformFloat(double(origin) + length - last * scale), origin + length};
}

void Frame::DrawNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)
{
    renderer_.RecordDrawing(&Renderer::RecordNinePatch, destination, texture, options);
}

void Renderer::RecordNinePatch(Rect destination, const TextureView& texture, const NinePatchOptions& options)
{
    const PixelSize size = texture.GetSize();
    const auto pixels = options.source_pixels.value_or(PixelRect{0, 0, float(size.width), float(size.height)});
    const Rect source{pixels.x, pixels.y, pixels.width, pixels.height};
    const auto insets = options.insets;
    RequireRegion(source);
    RequireRegion(destination);
    RequireColor(options.tint);

    if (!texture.IsValid()) throw StateError("Nine-patch drawing requires a valid texture");

    for (float inset : {insets.left, insets.top, insets.right, insets.bottom})
    {
        if (!std::isfinite(inset) || inset < 0) throw ArgumentError("Nine-patch insets must be finite and nonnegative");
    }

    if (source.x < 0 || source.y < 0 || source.GetRight() > size.width || source.GetBottom() > size.height ||
        double(insets.left) + insets.right > source.w || double(insets.top) + insets.bottom > source.h)
    {
        throw ArgumentError("Invalid nine-patch source or insets");
    }

    if (destination.w == 0 || destination.h == 0 || source.w == 0 || source.h == 0)
    {
        (void)GetSampledTexture(texture);
        return;
    }

    const auto x = PatchAxis(destination.x, destination.w, insets.left, insets.right);
    const auto y = PatchAxis(destination.y, destination.h, insets.top, insets.bottom);
    const auto u = PatchAxis(source.x, source.w, insets.left, insets.right);
    const auto v = PatchAxis(source.y, source.h, insets.top, insets.bottom);
    std::array<Canvas::Vertex2D, 16> vertices{};
    std::array<std::uint32_t, 54> indices{};
    std::size_t index = 0;

    for (std::uint32_t row = 0; row < 4; ++row)
    {
        for (std::uint32_t col = 0; col < 4; ++col)
        {
            const std::uint32_t corner = row * 4 + col;
            vertices[corner] = {{x[col], y[row]}, {u[col] / size.width, v[row] / size.height}, options.tint};

            if (row == 3 || col == 3) continue;

            for (const auto vertex : {corner, corner + 1, corner + 5, corner, corner + 5, corner + 4})
            {
                indices[index++] = vertex;
            }
        }
    }
    RecordMesh2D(vertices, indices, texture);
}

static Point BezierAt(Point start, Point control1, Point control2, Point end, double t)
{
    const double s = 1 - t;
    const double a = s * s * s, b = 3 * s * s * t, c = 3 * s * t * t, d = t * t * t;
    return {ToTransformFloat(a * start.x + b * control1.x + c * control2.x + d * end.x),
            ToTransformFloat(a * start.y + b * control1.y + c * control2.y + d * end.y)};
}

Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t)
{
    if (!(t >= 0 && t <= 1)) throw ArgumentError("Bezier parameter must be in [0, 1]");

    return BezierAt(start, control1, control2, end, t);
}

void Frame::DrawCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness, int segments)
{
    renderer_.RecordDrawing(&Renderer::RecordCubicBezier, start, control1, control2, end, color, thickness, segments);
}

void Renderer::RecordCubicBezier(Point start, Point control1, Point control2, Point end, Color color, float thickness, int segments)
{
    if (segments < 1) throw ArgumentError("A Bezier curve requires at least one segment");

    if (thickness == 0)
    {
        for (const Point point : {start, control1, control2, end})
        {
            RequirePoint(ToFramebuffer(point));
        }
        RequireColor(color);
        return;
    }

    Point previous = start;
    for (int i = 0; i < segments; ++i)
    {
        const Point next = BezierAt(start, control1, control2, end, double(i + 1) / segments);
        RecordLine(previous, next, color, thickness);
        previous = next;
    }
}

static void RequireCircle(Circle2D circle)
{
    RequirePoint(circle.center);

    if (!std::isfinite(circle.radius) || circle.radius < 0) throw ArgumentError("Circle radius must be finite and nonnegative");
}

static bool WithinDistance(Point a, double x, double y, double distance)
{
    const double dx = double(a.x) - x, dy = double(a.y) - y;
    return dx * dx + dy * dy <= distance * distance;
}

bool Overlaps(Rect a, Rect b)
{
    RequireRegion(a);
    RequireRegion(b);
    return std::max(a.x, b.x) < std::min(a.GetRight(), b.GetRight()) && std::max(a.y, b.y) < std::min(a.GetBottom(), b.GetBottom());
}

bool Intersects(Rect a, Rect b)
{
    RequireRegion(a);
    RequireRegion(b);

    if (a.w == 0 || a.h == 0 || b.w == 0 || b.h == 0) return false;

    return std::max(a.x, b.x) <= std::min(a.GetRight(), b.GetRight()) && std::max(a.y, b.y) <= std::min(a.GetBottom(), b.GetBottom());
}

bool Circle2D::Contains(Point point) const
{
    RequireCircle(*this);
    RequirePoint(point);
    return WithinDistance(point, center.x, center.y, radius);
}

bool Intersects(Circle2D a, Circle2D b)
{
    RequireCircle(a);
    RequireCircle(b);
    return WithinDistance(a.center, b.center.x, b.center.y, double(a.radius) + b.radius);
}

bool Intersects(Circle2D circle, Rect rect)
{
    RequireCircle(circle);
    RequireRegion(rect);

    if (rect.w == 0 || rect.h == 0) return false;

    return WithinDistance(circle.center, std::clamp(circle.center.x, rect.x, rect.GetRight()), std::clamp(circle.center.y, rect.y, rect.GetBottom()),
                          circle.radius);
}

bool Intersects(Circle2D circle, Segment2D segment)
{
    RequireCircle(circle);
    RequirePoint(segment.start);
    RequirePoint(segment.end);
    const double dx = double(segment.end.x) - segment.start.x, dy = double(segment.end.y) - segment.start.y;
    const double length_squared = dx * dx + dy * dy;
    double t = 0;

    if (length_squared > 0)
    {
        t = std::clamp(((double(circle.center.x) - segment.start.x) * dx + (double(circle.center.y) - segment.start.y) * dy) / length_squared, 0.0,
                       1.0);
    }
    return WithinDistance(circle.center, segment.start.x + t * dx, segment.start.y + t * dy, circle.radius);
}

bool Intersects(Rect rect, Circle2D circle)
{
    return Intersects(circle, rect);
}

bool Intersects(Segment2D segment, Circle2D circle)
{
    return Intersects(circle, segment);
}
}
