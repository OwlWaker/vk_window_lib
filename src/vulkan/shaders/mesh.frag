#version 450

layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform sampler2D image;
layout(push_constant, std430) uniform Push
{
    layout(offset = 12) float premultiplied;
} pc;

void main()
{
    vec4 texel = texture(image, uv);

    if (pc.premultiplied < 0.5) texel.rgb *= texel.a;

    color = vec4(texel.rgb * tint.rgb * tint.a, texel.a * tint.a);
}
