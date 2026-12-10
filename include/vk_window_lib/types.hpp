#pragma once

namespace vk_window_lib
{

// The color's RGB uses unpremultiplied sRGB values and a is linear opacity. Defaults to opaque white.
struct Color
{
    // sRGB red component, usually in [0, 1].
    float r = 1.0f;
    // sRGB green component, usually in [0, 1].
    float g = 1.0f;
    // sRGB blue component, usually in [0, 1].
    float b = 1.0f;
    // Linear opacity; zero is fully transparent.
    float a = 1.0f;
};

// Constructs a Color from the given values. Normalize byte colors before calling.
inline constexpr Color MakeColor(float r, float g, float b, float a)
{
    return {r, g, b, a};
}

// Floating-point size expressed in logical points.
struct Size
{
    // Horizontal extent.
    float width = 0.0f;
    // Vertical extent.
    float height = 0.0f;
};

// Floating-point source rectangle in texture pixels. Fractional texel coordinates are preserved.
struct PixelRect
{
    float x = 0, y = 0, width = 0, height = 0;
};

// Integer pixel rectangle in the destination image, with open right and bottom bounds.
struct PixelRegion
{
    // Pixel position of the region's left bound.
    int x = 0;
    // Pixel position of the region's top bound.
    int y = 0;
    // Number of pixel columns covered by the region.
    int width = 0;
    // Number of pixel rows covered by the region.
    int height = 0;
};

// Integer size expressed in physical pixels.
struct PixelSize
{
    // Horizontal extent.
    int width = 0;
    // Vertical extent.
    int height = 0;
};

// Two-dimensional point or vector. The accepting interface determines the units.
struct Point
{
    // Constructs a point at the origin.
    Point() = default;
    // Constructs a 2D point from the given x and y.
    Point(float x, float y);
    // Horizontal coordinate.
    float x = 0.0f;
    // Vertical coordinate.
    float y = 0.0f;
    // Computes the component-wise sum of two 2D vectors.
    Point operator+(Point o) const;
};

// Axis-aligned rectangle defined by its top-left corner and size. Negative sizes are preserved on construction.
struct Rect
{
    // Constructs a zero-sized rectangle at the origin.
    Rect() = default;
    // Constructs a rectangle from top-left coordinates and size.
    Rect(float x, float y, float w, float h);

    // Determines whether a point falls inside the half-open region. The left and top bounds are included; the right and bottom bounds are excluded.
    bool Contains(Point point) const;
    bool Contains(float px, float py) const;

    // Returns the sum of x and w.
    float GetRight() const;
    // Returns the sum of y and h.
    float GetBottom() const;
    // Returns the horizontal coordinate midway between the two vertical edges.
    float GetCenterX() const;
    // Returns the vertical coordinate midway between the two horizontal edges.
    float GetCenterY() const;

    // Returns the top-left corner formed by x and y.
    Point GetTopLeft() const;

    // Constructs a rectangle with its top-left corner at the origin.
    static Rect FromSize(float w, float h);
    // Horizontal coordinate.
    float x = 0.0f;
    // Vertical coordinate.
    float y = 0.0f;
    // Horizontal span of the rectangle.
    float w = 0.0f;
    // Vertical span of the rectangle.
    float h = 0.0f;
};

// 2D affine transform applied to column vectors. The default value is the identity matrix.
struct Transform2D
{
    // Linear part, first row and first column; applies to the input point's x component.
    float m00 = 1;
    // Linear part, first row and second column; applies to the input point's y component.
    float m01 = 0;
    // Linear part, second row and first column; applies to the input point's x component.
    float m10 = 0;
    // Linear part, second row and second column; applies to the input point's y component.
    float m11 = 1;
    // Horizontal translation applied after the linear transform.
    float tx = 0;
    // Vertical translation applied after the linear transform.
    float ty = 0;

    // Compares the matrix with the identity transform exactly, component by component.
    bool IsIdentity() const noexcept;
    // Attempts to compute an inverse matrix representable with finite floats.
    // `inverse` — Inverse transform written only when the computation succeeds.
    // Returns true when the inverse matrix is representable.
    bool TryInvert(Transform2D& inverse) const noexcept;
    // Maps a point to coordinates after this affine transform.
    // Throws UsageError if a component cannot be represented with a finite float.
    Point ToTransformed(Point point) const;
    // Constructs a translation matrix with the given horizontal and vertical offsets.
    static Transform2D Translation(float x, float y);
    // Constructs a rotation matrix.
    // `degrees` — Rotation amount in degrees; positive values rotate clockwise when the Y axis points down.
    static Transform2D Rotation(float degrees);
    // Constructs a per-axis scale matrix. Zero values make the matrix non-invertible, and negative values can produce a mirror.
    static Transform2D Scale(float x, float y);
    // Composes transforms under the column-vector convention. For a point, other is applied first, then the current matrix.
    Transform2D operator*(const Transform2D& other) const;
};

}
