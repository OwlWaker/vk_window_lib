#version 450

layout(location = 0) in vec2 v_uv;

layout(location = 0) out vec4 out_color;

// Shares the pixel canvas size push constant with text.vert; the third component selects nearest-neighbor sampling.
layout(push_constant, std430) uniform Push
{
    vec2 resolution;
    float use_nearest;
    float premultiplied;
    vec4 tint;
} pc;

layout(set = 0, binding = 0) uniform sampler2D image;
layout(set = 0, binding = 1) uniform sampler2D nearest_image;

void main()
{
    // Render textures already contain linear premultiplied RGB. Uploaded sRGB textures sample as linear straight RGB.
    vec4 texel;

    if (pc.use_nearest > 0.5) texel = texture(nearest_image, v_uv);

    else texel = texture(image, v_uv);

    const float alpha = texel.a * pc.tint.a;
    if (pc.premultiplied < 0.5) texel.rgb *= texel.a;

    out_color = vec4(texel.rgb * pc.tint.rgb * pc.tint.a, alpha);
}
