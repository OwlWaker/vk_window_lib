#pragma once

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// The target maps to offset in canvas logical points. Positive rotation is clockwise.
struct Camera2D
{
    Point target{};
    Point offset{};
    float rotation_degrees = 0;
    float zoom = 1;
    Transform2D GetTransform() const;
    Point WorldToScreen(Point world) const;
    Point ScreenToWorld(Point screen) const;
};

Point CubicBezierPoint(Point start, Point control1, Point control2, Point end, float t);

struct Circle2D
{
    Point center{};
    float radius = 0;
    bool Contains(Point point) const;
};
struct Segment2D
{
    Point start{};
    Point end{};
};

bool Overlaps(Rect a, Rect b);
bool Intersects(Rect a, Rect b);
bool Intersects(Circle2D a, Circle2D b);
bool Intersects(Circle2D circle, Rect rect);
bool Intersects(Circle2D circle, Segment2D segment);
bool Intersects(Rect rect, Circle2D circle);
bool Intersects(Segment2D segment, Circle2D circle);
}
