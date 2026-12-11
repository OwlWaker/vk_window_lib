#include <cmath>
#include <iostream>
#include <limits>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/scene2d.hpp>

#include "check.hpp"

using namespace vk_window_lib;

static void CheckPoint(Point actual, Point expected)
{
    CheckTest(std::abs(actual.x - expected.x) < 0.0001f && std::abs(actual.y - expected.y) < 0.0001f, "Unexpected point");
}

int main()
try
{
    const Camera2D camera{{-2, 5}, {12, 15}, 90, 2};
    CheckPoint(camera.WorldToScreen(camera.target), camera.offset);
    CheckPoint(camera.WorldToScreen({-1, 5}), {12, 17});
    CheckPoint(camera.ScreenToWorld(camera.WorldToScreen({4, -7})), {4, -7});
    Transform2D inverse;
    CheckTest(!Transform2D::Scale(0, 1).TryInvert(inverse), "Singular transform was invertible");
    ExpectError<ArgumentError>([] { Camera2D{.zoom = 0}.GetTransform(); }, "Invalid camera zoom accepted");

    CheckPoint(CubicBezierPoint({0, 0}, {0, 4}, {4, 4}, {4, 0}, 0.5f), {2, 3});
    for (float t : {-0.1f, 1.1f, std::numeric_limits<float>::quiet_NaN()})
    {
        ExpectError<ArgumentError>([&] { CubicBezierPoint({}, {}, {}, {}, t); }, "Invalid Bezier parameter accepted");
    }

    const Rect a{0, 0, 2, 2}, b{2, 0, 1, 1};
    CheckTest(Intersects(a, b) && !Overlaps(a, b), "Shared edge must intersect without overlapping");
    CheckTest(!Intersects(a, Rect{1, 1, 0, 1}), "Empty rectangle intersected");
    const Circle2D circle{{0, 0}, 2};
    const Segment2D tangent{{-3, 2}, {3, 2}}, point{{2, 1}, {2, 1}};
    CheckTest(Intersects(tangent, circle) && !Intersects(circle, point), "Incorrect segment contact");
    CheckTest(Intersects(circle, b) && circle.Contains({0, 2}), "Boundary points must count");
    ExpectError<ArgumentError>([] { Circle2D{{}, -1}.Contains({}); }, "Negative radius accepted");
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
