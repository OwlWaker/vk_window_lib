#version 450

layout(location = 0) in vec2 v_uv;

layout(location = 0) out vec4 out_color;

// Shares the pixel canvas size push constant with text.vert; the third component selects nearest-neighbor sampling.
layout(push_constant, std430) uniform Push
{
    vec2 resolution;
    float use_nearest;
    float restrict_source;
    vec4 tint;
    vec4 uv_bounds;
} pc;

layout(set = 0, binding = 0) uniform sampler2D image;
layout(set = 0, binding = 1) uniform sampler2D nearest_image;

void main()
{
    vec4 texel;
    if (pc.restrict_source > 0.5)
    {
        // Lower mip levels can already contain neighboring atlas tiles.
        vec2 uv = clamp(v_uv, pc.uv_bounds.xy, pc.uv_bounds.zw);
        texel = pc.use_nearest > 0.5 ? textureLod(nearest_image, uv, 0.0) : textureLod(image, uv, 0.0);
    }
    else
    {
        texel = pc.use_nearest > 0.5 ? texture(nearest_image, v_uv) : texture(image, v_uv);
    }
    out_color = vec4(texel.rgb * pc.tint.rgb * pc.tint.a, texel.a * pc.tint.a);
}
