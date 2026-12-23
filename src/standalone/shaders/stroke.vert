#version 450
/* Lines and points in the world: engine/world/weather.h's, each a rectangle
 * that faces the eye. */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

struct Stroke { vec4 from, to, colour; };                /* w: its width in units, its alpha */
layout(std430, set = 0, binding = 0) readonly buffer Strokes { Stroke stroke[]; };
layout(set = 1, binding = 0) uniform Block { View view; };

layout(location = 0) out vec4 v_colour;
layout(location = 1) out noperspective vec4 v_at;                      /* pixels: along it and across, from its middle; half its length, and half its width */

const float NEAR = 0.1;

void main() {
    Stroke s = stroke[gl_InstanceIndex];
    vec4 a = view.clip * vec4(s.from.xyz, 1.0), b = view.clip * vec4(s.to.xyz, 1.0);
    v_colour = vec4(s.colour.rgb, s.to.w), v_at = vec4(0.0, 0.0, 0.0, 1.0);
    if (a.w < NEAR && b.w < NEAR) { gl_Position = vec4(0.0, 0.0, 2.0, 1.0); return; }
    if (a.w < NEAR) a = mix(a, b, (NEAR - a.w) / (b.w - a.w));
    if (b.w < NEAR) b = mix(b, a, (NEAR - b.w) / (a.w - b.w));
    vec2 size = view.flash.zw * 0.5, pa = a.xy / a.w * size, pb = b.xy / b.w * size, way = pb - pa;
    float half_length = length(way) * 0.5;
    way = half_length > 0.01 ? normalize(way) : vec2(1.0, 0.0);
    bool second = gl_VertexIndex == 1 || gl_VertexIndex == 2 || gl_VertexIndex == 4;
    float side = gl_VertexIndex == 2 || gl_VertexIndex >= 4 ? 1.0 : -1.0;
    vec4 end = second ? b : a;
    float wide = s.from.w * size.y / (view.up.w * end.w) * 0.5, most = size.y * 0.006, half_width = clamp(wide, 0.7, max(most, 0.7));
    /* Thinner than a pixel is fainter instead, and so is what passes right before the eye. */
    if (s.from.w > 0.0) v_colour.a *= clamp(wide / 0.7, 0.35, 1.0) * clamp(most / wide, 0.2, 1.0);
    vec2 at = (second ? pb : pa) + (way * (second ? 1.0 : -1.0) + vec2(-way.y, way.x) * side) * (half_width + 0.5);
    v_at = vec4((second ? 1.0 : -1.0) * (half_length + half_width + 0.5), side * (half_width + 0.5), half_length, half_width);
    gl_Position = vec4(at / size * end.w, end.z, end.w);
}
