#version 450
/* A ceiling of clouds, one picture of them each 128 units, that the fog takes
 * at the horizon (the original's 0x44FB10 and 0x44FD70). */
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in vec3 v_ray;
layout(set = 2, binding = 0) uniform sampler2DArray art;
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
        if (fog < 1.0) colour = mix(min(textureGrad(art, vec3(at, view.fog.w), dx, dy).rgb * (1.0 + view.flash.x), 1.0), view.fog.rgb, fog);
    }
    /* Above them: 16 colours up to 14 degrees from the horizon, and the last of them from there on (0x450D10). */
    if (view.sky.w == 0.0 && above < -2.0 && ray.y > 0.0) {
        float step = clamp(ray.y / length(ray.xz) * 4.0, 0.0, 1.0) * 15.0;
        int low = int(step);
        colour = mix(view.above[low].rgb, view.above[min(low + 1, 15)].rgb, step - float(low));
    }
    o_colour = vec4(colour, 1.0);
}
