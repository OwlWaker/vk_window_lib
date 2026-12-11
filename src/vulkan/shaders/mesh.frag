#version 450

layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform sampler2D image;
layout(push_constant, std430) uniform Push
{
    layout(offset = 12) float restrict_source;
    layout(offset = 32) vec4 uv_bounds;
} pc;

void main()
{
    vec4 texel = pc.restrict_source > 0.5 ? textureLod(image, clamp(uv, pc.uv_bounds.xy, pc.uv_bounds.zw), 0.0)
                                         : texture(image, uv);
    color = vec4(texel.rgb * tint.rgb * tint.a, texel.a * tint.a);
}
