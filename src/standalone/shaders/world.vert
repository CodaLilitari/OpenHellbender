#version 450
/* The ground, the boxes and the caves: corners as engine/world/mesh.h makes them. */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in uvec4 a_place;                   /* the cell's x and z, the corner, which side */
layout(location = 1) in ivec2 a_what;                    /* height in 1/256, the texture's number */
layout(location = 2) in vec4 a_look;                     /* u, v, light, flags */

layout(std430, set = 0, binding = 0) readonly buffer Layers { uint layer[]; };
layout(set = 1, binding = 0) uniform Block { View view; };

layout(location = 0) out vec3 v_uvw;
layout(location = 1) out vec3 v_from;                    /* from the eye */
layout(location = 2) out float v_light;

void main() {
    /* The map goes on where it began: each cell is where it is nearest to the eye. */
    vec2 cell = vec2(a_place.xy) * 8.0 - view.eye.xz;
    cell -= 1024.0 * floor((cell + 508.0) / 1024.0);
    v_from = vec3(cell.x + float(a_place.z & 1u) * 8.0, float(a_what.x) / 256.0 - view.eye.y, cell.y + float(a_place.z >> 1 & 1u) * 8.0);
    v_uvw = vec3(a_look.xy, float(layer[a_what.y]));
    v_light = max(a_look.z, view.flash.x);
    gl_Position = view.clip * vec4(v_from, 1.0);
}
