#version 450

layout(location = 0) in vec4 position_uv;
layout(location = 1) in vec4 vertex_color;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 tint;

layout(push_constant, std430) uniform Push
{
    vec2 resolution;
} pc;

void main()
{
    gl_Position = vec4(2.0 * position_uv.xy / pc.resolution - 1.0, 0.0, 1.0);
    uv = position_uv.zw;
    tint = vertex_color;
}
