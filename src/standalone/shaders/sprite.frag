#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in vec3 v_uvw;
layout(location = 1) in vec3 v_from;
layout(location = 2) in float v_alpha;
layout(set = 2, binding = 0) uniform sampler2DArray art;
layout(set = 3, binding = 0) uniform Block { View view; };
layout(location = 0) out vec4 o_colour;

void main() {
    vec4 texel = texture(art, v_uvw);
    float away = view.flash.y > 0.5 ? dot(v_from, view.ahead.xyz) : length(v_from);
    float fog = clamp((away - view.reach.x) / view.reach.y, 0.0, 1.0);
    float alpha = texel.a * v_alpha * (1.0 - fog);
    if (alpha < 0.004) discard;
    o_colour = vec4(texel.rgb, alpha);
}
