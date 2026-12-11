#version 450

layout(location = 0) in vec2 v_position;

layout(location = 0) out vec4 out_color;

// Binding matches the C++ ShapeUniform. Colors arrive in linear space and the output is premultiplied by coverage and alpha.
layout(push_constant, std430) uniform Push
{
    vec2 resolution;
    vec2 rect_pos;
    vec2 rect_size;
    vec4 radius;
    vec4 color;
    vec4 border_color;
    float border_width;
    int segments;
    vec2 line_p0;
    vec2 line_p1;
    float thickness;
    int mode;
    vec2 control1;
    vec2 control2;
} pc;

const int kRect = 0;

// Selects the radius for the quadrant from the packed bottom-right, top-right, bottom-left, top-left order.
float RoundedBoxDistance(vec2 point, vec2 half_size, vec4 radius)
{
    vec2 horizontal = radius.zw;

    if (point.x > 0.0) horizontal = radius.xy;

    float corner = horizontal.y;

    if (point.y > 0.0) corner = horizontal.x;

    vec2 q = abs(point) - half_size + corner;
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - corner;
}

float SegmentDistanceSquared(vec2 p, vec2 a, vec2 b)
{
    vec2 ab = b - a;
    // Clamps the projection between the endpoints; beyond them the distance to the nearest endpoint forms the round cap.
    float t = clamp(dot(p - a, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
    vec2 delta = p - a - ab * t;
    return dot(delta, delta);
}

float SegmentDistance(vec2 p, vec2 a, vec2 b)
{
    return sqrt(SegmentDistanceSquared(p, a, b));
}

vec2 BezierPoint(int index)
{
    float t = float(index) / float(pc.segments);
    float s = 1.0 - t;
    return s * s * (s * pc.line_p0 + 3.0 * t * pc.control1)
         + t * t * (3.0 * s * pc.control2 + t * pc.line_p1);
}

// Find the nearest part of the stroke before applying opacity. The control polygon bounds the
// curve speed, so a fragment far from the current point can skip several whole segments safely.
bool ClosestSegment(vec2 p, float padding, out vec2 a, out vec2 b)
{
    a = pc.line_p0;
    b = pc.line_p1;
    if (pc.segments == 1) return true;

    float longest = max(length(pc.control1 - a), max(length(pc.control2 - pc.control1), length(b - pc.control2)));
    float max_step = max(longest * (3.0 / float(pc.segments)), 1e-6);
    float reach = 0.5 * pc.thickness + padding;
    float best = reach * reach;
    vec2 previous = a;
    bool found = false;
    for (int i = 0; i < pc.segments;)
    {
        float gap = length(p - previous) - reach;
        if (gap > max_step)
        {
            i += int(min(floor(gap / max_step), float(pc.segments - i)));
            previous = BezierPoint(i);
            continue;
        }

        vec2 next = BezierPoint(++i);
        float distance2 = SegmentDistanceSquared(p, previous, next);
        if (distance2 <= best)
        {
            a = previous;
            b = next;
            best = distance2;
            found = true;
        }
        previous = next;
    }
    return found;
}

float GetCoverageBand(float dx, float dy)
{
    // Combines both axis derivatives into a distance band of about half a target pixel and keeps the smoothstep bounds from coinciding.
    return max(0.5 * length(vec2(dx, dy)), 1e-6);
}

void main()
{
    // Samples the distance field on both sides of the fragment center using the screen-space derivatives along each axis.
    vec2 step_x = 0.5 * dFdx(v_position);
    vec2 step_y = 0.5 * dFdy(v_position);
    if (pc.mode == kRect)
    {
        vec2 half_size = pc.rect_size * 0.5;
        vec2 center = pc.rect_pos + half_size;
        vec2 local = v_position - center;
        float sd = RoundedBoxDistance(local, half_size, pc.radius);
        float band = GetCoverageBand(RoundedBoxDistance(local + step_x, half_size, pc.radius) -
                                     RoundedBoxDistance(local - step_x, half_size, pc.radius),
                                     RoundedBoxDistance(local + step_y, half_size, pc.radius) -
                                     RoundedBoxDistance(local - step_y, half_size, pc.radius));

        float coverage_body = 1.0 - smoothstep(-band, band, sd);
        if (pc.border_width <= 0.0)
        {
            float alpha = pc.color.a * coverage_body;
            out_color = vec4(pc.color.rgb * alpha, alpha);
            return;
        }
        // Composite the inward border over the fill within their shared outer coverage.
        float coverage_inner = 1.0 - smoothstep(-band, band, sd + pc.border_width);
        float coverage_border = max(coverage_body - coverage_inner, 0.0);
        float border_weight = pc.border_color.a * coverage_border;
        float fill_weight = pc.color.a * (coverage_body - border_weight);
        vec3 rgb = pc.color.rgb * fill_weight + pc.border_color.rgb * border_weight;
        out_color = vec4(rgb, fill_weight + border_weight);
        return;
    }

    vec2 a, b;
    float padding = max(length(vec2(length(step_x), length(step_y))), 1e-6);
    if (!ClosestSegment(v_position, padding, a, b)) discard;
    float sd = SegmentDistance(v_position, a, b) - pc.thickness * 0.5;
    float band = GetCoverageBand(SegmentDistance(v_position + step_x, a, b) -
                                 SegmentDistance(v_position - step_x, a, b),
                                 SegmentDistance(v_position + step_y, a, b) -
                                 SegmentDistance(v_position - step_y, a, b));
    float coverage = 1.0 - smoothstep(-band, band, sd);
    float alpha = pc.color.a * coverage;
    out_color = vec4(pc.color.rgb * alpha, alpha);
}
