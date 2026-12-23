#version 450
/* A ceiling of clouds, one picture of them each 128 units, that the fog takes
 * at the horizon (the original's 0x44FB10 and 0x44FD70). */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in vec3 v_ray;
layout(set = 2, binding = 0) uniform sampler2D clouds;
layout(set = 3, binding = 0) uniform Block { View view; };
layout(location = 0) out vec4 o_colour;

void main() {
    vec3 ray = normalize(v_ray);
    float above = view.sky.x - view.eye.y, away = above / ray.y;
    vec2 at = (view.eye.xz + ray.xz * away) / 128.0 + view.sky.yz;
    vec2 dx = dFdx(at), dy = dFdy(at);
    vec3 colour = view.fog.rgb;
    if (view.sky.w == 0.0 && away > 0.0 && abs(above) > 2.0) {
        float fog = clamp((away - view.reach.z) / view.reach.w, 0.0, 1.0);
        if (fog < 1.0) colour = mix(textureGrad(clouds, at, dx, dy).rgb, view.fog.rgb, fog);
    }
    o_colour = vec4(colour, 1.0);
}
