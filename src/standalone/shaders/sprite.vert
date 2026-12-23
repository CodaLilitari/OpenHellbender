#version 450
/* Pictures in the world that look to the eye: explosions, which stand upright
 * however the eye is tilted, as the original's do, and strips of smoke. */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

struct Sprite {
    vec4 at;                                             /* from the eye, and its picture */
    vec4 size;                                           /* half its width, its lower and its upper edge, and how much of it one sees */
    vec4 along;                                          /* a strip: how far it goes from there */
};
layout(std430, set = 0, binding = 0) readonly buffer Sprites { Sprite sprite[]; };
layout(set = 1, binding = 0) uniform Block { View view; };

layout(location = 0) out vec3 v_uvw;
layout(location = 1) out vec3 v_from;
layout(location = 2) out float v_alpha;

void main() {
    Sprite s = sprite[gl_InstanceIndex];
    vec2 corner = vec2(gl_VertexIndex == 1 || gl_VertexIndex == 2 || gl_VertexIndex == 4 ? 1.0 : 0.0, gl_VertexIndex == 2 || gl_VertexIndex >= 4 ? 1.0 : 0.0);
    vec3 ahead = view.ahead.xyz, right = vec3(ahead.z, 0.0, -ahead.x);
    right = dot(right, right) > 1e-6 ? normalize(right) : view.right.xyz;
    vec3 up = cross(ahead, right);
    vec3 rise = up * mix(s.size.y, s.size.z, corner.y);
    if (dot(s.along.xyz, s.along.xyz) > 0.0) {
        vec3 side = cross(s.along.xyz, s.at.xyz + s.along.xyz * 0.5);
        right = dot(side, side) > 1e-9 ? normalize(side) : right;
        rise = s.along.xyz * corner.y;
    }
    v_from = s.at.xyz + right * mix(-s.size.x, s.size.x, corner.x) + rise;
    v_uvw = vec3(mix(4.0, 251.0, corner.x) / 256.0, mix(251.0, 4.0, corner.y) / 256.0, s.at.w);
    v_alpha = s.size.w;
    gl_Position = view.clip * vec4(v_from, 1.0);
}
