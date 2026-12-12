#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <utility>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/types.hpp>

#include "geometry.hpp"

namespace vk_window_lib
{
Point::Point(float x, float y) : x(x), y(y) {}

Point Point::operator+(Point o) const
{
    return {x + o.x, y + o.y};
}

Rect::Rect(float x, float y, float w, float h) : x(x), y(y), w(w), h(h) {}

Rect Rect::FromSize(float w, float h)
{
    return Rect{0.0f, 0.0f, w, h};
}

Point Rect::GetTopLeft() const
{
    return {x, y};
}

float Rect::GetRight() const
{
    return x + w;
}

float Rect::GetBottom() const
{
    return y + h;
}

float Rect::GetCenterX() const
{
    return x + w * 0.5f;
}

float Rect::GetCenterY() const
{
    return y + h * 0.5f;
}

bool Rect::Contains(Point point) const
{
    return Contains(point.x, point.y);
}

bool Rect::Contains(float px, float py) const
{
    return px >= x && px < x + w && py >= y && py < y + h;
}

bool Transform2D::IsIdentity() const noexcept
{
    return m00 == 1 && m01 == 0 && m10 == 0 && m11 == 1 && tx == 0 && ty == 0;
}

bool Transform2D::TryInvert(Transform2D& inverse) const noexcept
{
    for (const float value : {m00, m01, m10, m11, tx, ty})
    {
        if (!std::isfinite(value)) return false;
    }
    const double determinant = double(m00) * m11 - double(m01) * m10;

    if (determinant == 0) return false;

    const std::array<double, 6> values{m11 / determinant,
                                       -m01 / determinant,
                                       -m10 / determinant,
                                       m00 / determinant,
                                       (double(m01) * ty - double(m11) * tx) / determinant,
                                       (double(m10) * tx - double(m00) * ty) / determinant};
    for (const double value : values)
    {
        if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max()) return false;
    }
    inverse = {float(values[0]), float(values[1]), float(values[2]), float(values[3]), float(values[4]), float(values[5])};
    return true;
}

Point Transform2D::ToTransformed(Point point) const
{
    RequireTransform(*this);
    RequirePoint(point);
    return {ToTransformFloat(double(m00) * point.x + double(m01) * point.y + tx),
            ToTransformFloat(double(m10) * point.x + double(m11) * point.y + ty)};
}

Transform2D Transform2D::Translation(float x, float y)
{
    RequirePoint({x, y});
    return {.tx = x, .ty = y};
}

Transform2D Transform2D::Rotation(float degrees)
{
    RequireFinite(degrees);
    const double angle = std::remainder(double(degrees), 360.0) * std::numbers::pi / 180;
    const float cosine = static_cast<float>(std::cos(angle));
    const float sine = static_cast<float>(std::sin(angle));
    return {cosine, -sine, sine, cosine, 0, 0};
}

Transform2D Transform2D::Scale(float x, float y)
{
    RequirePoint({x, y});
    return {.m00 = x, .m11 = y};
}

Transform2D Transform2D::operator*(const Transform2D& other) const
{
    RequireTransform(*this);
    RequireTransform(other);
    return {ToTransformFloat(double(m00) * other.m00 + double(m01) * other.m10),
            ToTransformFloat(double(m00) * other.m01 + double(m01) * other.m11),
            ToTransformFloat(double(m10) * other.m00 + double(m11) * other.m10),
            ToTransformFloat(double(m10) * other.m01 + double(m11) * other.m11),
            ToTransformFloat(double(m00) * other.tx + double(m01) * other.ty + tx),
            ToTransformFloat(double(m10) * other.tx + double(m11) * other.ty + ty)};
}

std::array<Point, 4> GetRectCorners(Rect rect)
{
    const float right = rect.GetRight();
    const float bottom = rect.GetBottom();
    return {{{rect.x, rect.y}, {right, rect.y}, {right, bottom}, {rect.x, bottom}}};
}

void RequireFinite(float value)
{
    if (!std::isfinite(value)) throw ArgumentError("Drawing parameters must be finite");
}

void RequirePoint(Point point)
{
    RequireFinite(point.x);
    RequireFinite(point.y);
}

void RequireRadii(Canvas::CornerRadii radii)
{
    RequireFinite(radii.top_left);
    RequireFinite(radii.top_right);
    RequireFinite(radii.bottom_right);
    RequireFinite(radii.bottom_left);

    if (std::min({radii.top_left, radii.top_right, radii.bottom_left, radii.bottom_right}) < 0) throw ArgumentError("Negative corner radius");
}

void RequireRect(Rect rect)
{
    RequireFinite(rect.x);
    RequireFinite(rect.y);
    RequireFinite(rect.w);
    RequireFinite(rect.h);
    RequireFinite(rect.x + rect.w);
    RequireFinite(rect.y + rect.h);
}

void RequireRegion(Rect rect)
{
    RequireRect(rect);

    if (rect.w < 0 || rect.h < 0) throw ArgumentError("Rectangle width and height must be nonnegative");
}

void RequireColor(Color color)
{
    RequireFinite(color.r);
    RequireFinite(color.g);
    RequireFinite(color.b);
    RequireFinite(color.a);
}

float ToTransformFloat(double value)
{
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
    {
        throw ArgumentError("Transformed coordinates are not representable");
    }
    return static_cast<float>(value);
}

void RequireTransform(const Transform2D& transform)
{
    for (const float value : {transform.m00, transform.m01, transform.m10, transform.m11, transform.tx, transform.ty})
    {
        RequireFinite(value);
    }
}

int ToPixelCoordinate(double coordinate)
{
    if (!std::isfinite(coordinate) || coordinate < std::numeric_limits<int>::min() || coordinate > std::numeric_limits<int>::max())
    {
        throw ArgumentError("Text coordinate exceeds the integer pixel range");
    }
    return static_cast<int>(coordinate);
}

FramebufferRect::FramebufferRect(Rect rect) : rect_(rect)
{
    RequireRect(rect_);
}

static int ClipPixel(double coordinate, int extent)
{
    return static_cast<int>(std::clamp(std::floor(coordinate + 0.5), 0.0, static_cast<double>(extent)));
}

PixelRegion ToClippedPixelRegion(FramebufferRect input, PixelSize target)
{
    const Rect rect = input.Get();
    // Rounds shared edges with the same rule so adjacent regions still meet exactly on pixels.
    const int left = ClipPixel(rect.x, target.width);
    const int top = ClipPixel(rect.y, target.height);
    const int right = ClipPixel(double(rect.x) + rect.w, target.width);
    const int bottom = ClipPixel(double(rect.y) + rect.h, target.height);
    return {left, top, std::max(0, right - left), std::max(0, bottom - top)};
}

bool PixelRegionFits(PixelRegion region, PixelSize target) noexcept
{
    return region.x >= 0 && region.y >= 0 && region.width > 0 && region.height > 0 && region.x <= target.width && region.y <= target.height &&
           region.width <= target.width - region.x && region.height <= target.height - region.y;
}

// Limits the number of generated mesh vertices. Scan rows and pixel work are bounded by separate budgets.
static constexpr std::size_t kMaxCoverageVertices = 786432;
static constexpr std::size_t kMaxCoverageWork = std::size_t{8} * 1024 * 1024;

struct CoveragePoint
{
    double x = 0.0;
    double y = 0.0;
};

struct CoveragePolygon
{
    std::size_t count = 0;
    // Clipped-sequence temporary polygons fit in a fixed-length buffer so inner loops need no allocation.
    std::array<CoveragePoint, 12> points{};
};

static CoveragePolygon ClipCoveragePolygon(const CoveragePolygon& source, bool horizontal, double bound, bool minimum)
{
    CoveragePolygon result;

    if (source.count == 0) return result;

    CoveragePoint previous = source.points[source.count - 1];
    double previous_coordinate = previous.y;

    if (horizontal) previous_coordinate = previous.x;

    double previous_distance = previous_coordinate - bound;

    if (!minimum) previous_distance = -previous_distance;

    for (std::size_t i = 0; i < source.count; ++i)
    {
        const CoveragePoint current = source.points[i];
        double current_coordinate = current.y;

        if (horizontal) current_coordinate = current.x;

        double distance = current_coordinate - bound;

        if (!minimum) distance = -distance;

        if ((distance < 0) != (previous_distance < 0))
        {
            const double t = previous_distance / (previous_distance - distance);
            CoveragePoint intersection = CoveragePoint{previous.x + t * (current.x - previous.x), previous.y + t * (current.y - previous.y)};

            // Set the intersection's clip-axis coordinate to the exact bound so adjacent pixels do not produce different intersections.
            if (horizontal) intersection.x = bound;

            else intersection.y = bound;

            result.points.at(result.count++) = intersection;
        }
        if (distance >= 0) result.points.at(result.count++) = current;

        previous = current;
        previous_distance = distance;
    }
    return result;
}

static double SignedCoveragePolygonArea(const CoveragePolygon& polygon)
{
    double area = 0;
    for (std::size_t i = 1; i + 1 < polygon.count; ++i)
    {
        const CoveragePoint a = polygon.points[0], b = polygon.points[i], c = polygon.points[i + 1];
        area += (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    }
    return area * 0.5;
}

static double CoveragePolygonArea(const CoveragePolygon& polygon)
{
    return std::abs(SignedCoveragePolygonArea(polygon));
}

static void RequireCoverageWork(std::size_t& work)
{
    if (++work > kMaxCoverageWork) throw ArgumentError("Triangle coverage exceeds the rasterization work limit");
}

// Finds the interior span shared by all horizontal scanlines from the polygon's left and right monotone chains. The winding determines which edge is
// on the left.
static std::pair<double, double> CoverageInterior(const CoveragePolygon& polygon, bool positive_area)
{
    double left = -std::numeric_limits<double>::infinity();
    double right = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < polygon.count; ++i)
    {
        const CoveragePoint a = polygon.points[i], b = polygon.points[(i + 1) % polygon.count];

        if (a.y == b.y) continue;

        if ((b.y > a.y) == positive_area) right = std::min(right, std::min(a.x, b.x));

        else left = std::max(left, std::max(a.x, b.x));
    }
    return {left, right};
}

static void AppendCoverageSpan(std::vector<CoverageVertex>& mesh, int y, int first, int last, float coverage)
{
    if (coverage <= 0 || first >= last) return;

    if (mesh.size() > kMaxCoverageVertices - 6) throw ArgumentError("Triangle coverage produces too many mesh vertices");

    coverage = std::min(coverage, 1.0f);
    const float x0 = float(first), x1 = float(last), y0 = float(y), y1 = float(y + 1);
    mesh.insert(mesh.end(), {{x0, y0, coverage}, {x1, y0, coverage}, {x1, y1, coverage}, {x0, y0, coverage}, {x1, y1, coverage}, {x0, y1, coverage}});
}

std::vector<CoverageVertex> BuildTriangleCoverage(std::array<Point, 3> points, const Transform2D& transform, PixelSize target, PixelRegion scissor)
{
    // Limits the target size so every integer pixel boundary used by the mesh is representable as a float.
    if (target.width < 0 || target.height < 0 || target.width > (1 << 23) || target.height > (1 << 23))
    {
        throw ArgumentError("Triangle coverage target exceeds the exact pixel range");
    }
    const int left = scissor.x, top = scissor.y;
    const int right = left + scissor.width, bottom = top + scissor.height;
    std::vector<CoverageVertex> mesh;
    std::size_t work = 0;

    CoveragePolygon polygon;
    for (Point point : points)
    {
        const double x = double(transform.m00) * point.x + double(transform.m01) * point.y + transform.tx;
        const double y = double(transform.m10) * point.x + double(transform.m11) * point.y + transform.ty;
        (void)ToTransformFloat(x);
        (void)ToTransformFloat(y);
        polygon.points[polygon.count++] = {x, y};
    }

    if (left >= right || top >= bottom) return {};

    // Clips away invisible regions first so integration time depends on the visible area.
    polygon = ClipCoveragePolygon(polygon, true, left, true);
    polygon = ClipCoveragePolygon(polygon, true, right, false);
    polygon = ClipCoveragePolygon(polygon, false, top, true);
    polygon = ClipCoveragePolygon(polygon, false, bottom, false);
    const double polygon_area = SignedCoveragePolygonArea(polygon);

    if (polygon.count < 3 || polygon_area == 0) return {};

    double min_y = bottom, max_y = top;
    for (std::size_t i = 0; i < polygon.count; ++i)
    {
        min_y = std::min(min_y, polygon.points[i].y);
        max_y = std::max(max_y, polygon.points[i].y);
    }
    for (int y = int(std::floor(min_y)); y < int(std::ceil(max_y)); ++y)
    {
        RequireCoverageWork(work);
        CoveragePolygon row = ClipCoveragePolygon(polygon, false, y, true);
        row = ClipCoveragePolygon(row, false, y + 1, false);

        if (row.count < 3) continue;

        double min_x = right, max_x = left, row_low = y + 1, row_high = y;
        for (std::size_t i = 0; i < row.count; ++i)
        {
            min_x = std::min(min_x, row.points[i].x);
            max_x = std::max(max_x, row.points[i].x);
            row_low = std::min(row_low, row.points[i].y);
            row_high = std::max(row_high, row.points[i].y);
        }
        if (row_high <= row_low) continue;

        // The shared interior span collapses into one coverage run; only the pixels on either side need area integration.
        const std::pair<double, double> interior = CoverageInterior(row, polygon_area > 0);
        const int first = int(std::floor(min_x)), last = int(std::ceil(max_x));
        const int full_first = int(std::ceil(interior.first)), full_last = int(std::floor(interior.second));
        for (int x = first; x < last;)
        {
            RequireCoverageWork(work);
            if (x == full_first && full_first < full_last)
            {
                AppendCoverageSpan(mesh, y, full_first, full_last, static_cast<float>(row_high - row_low));
                x = full_last;
                continue;
            }
            CoveragePolygon pixel = ClipCoveragePolygon(row, true, x, true);
            pixel = ClipCoveragePolygon(pixel, true, x + 1, false);
            AppendCoverageSpan(mesh, y, x, x + 1, static_cast<float>(CoveragePolygonArea(pixel)));
            ++x;
        }
    }
    return mesh;
}
}
