#version 450
/* One triangle over the whole picture, behind everything. */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(set = 1, binding = 0) uniform Block { View view; };
layout(location = 0) out vec3 v_ray;

void main() {
    vec2 at = vec2(gl_VertexIndex == 1 ? 3.0 : -1.0, gl_VertexIndex == 2 ? 3.0 : -1.0);
    v_ray = view.ahead.xyz + view.right.xyz * at.x * view.right.w + view.up.xyz * (at.y - view.ahead.w) * view.up.w;
    gl_Position = vec4(at, 0.0, 1.0);
}
