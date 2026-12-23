#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in vec3 v_uvw;
layout(location = 1) in vec3 v_from;
layout(location = 2) in float v_light;

layout(set = 2, binding = 0) uniform sampler2DArray art;
layout(set = 3, binding = 0) uniform Block { View view; };

layout(location = 0) out vec4 o_colour;

void main() {
    /* The clouds hide what is on their other side. */
    float over = v_from.y + view.eye.y - view.sky.x;
    if (view.sky.w == 0.0 && over * (view.eye.y - view.sky.x) < 0.0) discard;
    vec3 colour = texture(art, v_uvw).rgb * min(v_light, 1.0);
    float fog = clamp((length(v_from) - view.reach.x) / view.reach.y, 0.0, 1.0);
    o_colour = vec4(mix(colour, view.fog.rgb, fog), 1.0);
}
