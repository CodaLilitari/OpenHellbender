#version 450
/* What stands and flies in the level: corners as engine/data/model.h makes
 * them, one part of a model at a time. */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in vec3 a_at;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in ivec4 a_normal;                  /* 32767 for 1; w: the material's number */
layout(location = 3) in vec3 a_next;                     /* the same corner in the model's next shape */

struct Part { vec4 right, up, ahead, at, sun; };         /* struct Part of ../draw.c */
layout(std430, set = 0, binding = 0) readonly buffer Layers { uint layer[]; };
layout(std430, set = 0, binding = 1) readonly buffer Parts { Part part[]; };
layout(set = 1, binding = 0) uniform Block { View view; };

layout(location = 0) out vec3 v_uvw;
layout(location = 1) out vec3 v_from;
layout(location = 2) out float v_light;

void main() {
    Part p = part[gl_InstanceIndex];
    vec3 at = mix(a_at, a_next, p.right.w), n = vec3(a_normal.xyz) / 32767.0;
    v_from = p.at.xyz + p.right.xyz * at.x + p.up.xyz * at.y + p.ahead.xyz * at.z;
    n = p.right.xyz * n.x + p.up.xyz * n.y + p.ahead.xyz * n.z;
    /* The original's 0x48A6A0: what is everywhere, and the rest by the way the face looks. */
    float light = max(mix(p.sun.w, 1.0, clamp(-dot(n, p.sun.xyz), 0.0, 1.0)), view.flash.x);
    /* A face without a texture has a ramp of colours for it. */
    uint l = layer[a_normal.w];
    v_uvw = l >> 31 != 0u ? vec3(0.0, 0.0, -1.0 - float(l & 0x3FFFFFFFu)) : vec3(a_uv, float(l & 0x3FFFFFFFu));
    v_light = (l >> 30 & 1u) != 0u ? 2.0 : light;        /* it shines by itself: world.frag */
    gl_Position = view.clip * vec4(v_from, 1.0);
}
