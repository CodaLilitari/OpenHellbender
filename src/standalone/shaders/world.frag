#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"

layout(location = 0) in vec3 v_uvw;                      /* w: the picture; -1 - w for a ramp of colours, from dark to bright */
layout(location = 1) in vec3 v_from;
layout(location = 2) in float v_light;                   /* 2: it shines by itself, and there is nothing where its picture has nothing */

layout(set = 2, binding = 0) uniform sampler2DArray art;
/* The lamps, two to each: where it is and how far it reaches, which way it
 * looks and how bright it is now. */
layout(std430, set = 2, binding = 1) readonly buffer Lamps { vec4 lamp[]; };
/* For each cell, 256 times where its list of lamps begins, and how many are on it; then the lists. */
layout(std430, set = 2, binding = 2) readonly buffer Near { uint near[]; };
layout(set = 3, binding = 0) uniform Block { View view; float clear_picture; };

layout(location = 0) out vec4 o_colour;

/* A lamp lights what is within 45 degrees of straight ahead, and what is
 * around it for a cell or so. The original works that out for each corner of a
 * face and draws the light between them in a line; here it is each pixel's,
 * and the edge between is as soft as that made it. */
float beam(vec3 to, vec4 way, float reach) {            /* from the lamp to here */
    float far = length(to), ahead = dot(to, way.xyz) / max(far, 0.001);
    float lit = smoothstep(0.58, 0.82, ahead) * (1.0 - smoothstep(0.75, 1.15, far / reach));
    return way.w * max(lit, 1.0 - smoothstep(4.0, 11.0, far));
}
float lamps() {
    ivec2 cell = ivec2(floor((v_from.xz + view.eye.xz) / 8.0)) & 127;
    uint list = near[cell.y * 128 + cell.x];
    float sum = 0.0;
    for (uint i = list >> 8, end = i + (list & 255u); i < end; i++) {
        vec4 where = lamp[2u * near[i]], way = lamp[2u * near[i] + 1u];
        vec3 to = where.xyz - view.eye.xyz;
        to.xz -= 1024.0 * floor((to.xz + 512.0) / 1024.0);
        sum += beam(v_from - to, way, where.w);
    }
    if (view.lamp.w > 0.0) sum += beam(v_from - view.lamp.xyz, vec4(view.beam.xyz, view.lamp.w), view.beam.w);
    for (int i = 0; i < 16 && view.glow[i].w > 0.0; i++) sum += view.glow[i].w * (1.0 - smoothstep(4.0, 11.0, distance(v_from, view.glow[i].xyz)));
    return sum;
}

/* Four samples across one pixel with the footprint of a picture twice
 * as wide and high. Keep the mipmaps and anisotropy even on steep slopes.
 * Ramps and cutouts retain the original coverage test. */
vec4 surface(vec2 dx, vec2 dy) {
    if (clear_picture < 0.5 || v_light > 1.5) return texture(art, v_uvw);
    vec3 a = vec3(0.5 * (dx + dy), 0.0), b = vec3(0.5 * (dx - dy), 0.0);
    return 0.25 * (textureGrad(art, v_uvw + a, dx, dy) + textureGrad(art, v_uvw - a, dx, dy)
                 + textureGrad(art, v_uvw + b, dx, dy) + textureGrad(art, v_uvw - b, dx, dy));
}

void main() {
    vec2 dx = 0.5 * dFdx(v_uvw.xy), dy = 0.5 * dFdy(v_uvw.xy);
    /* The clouds hide what is on their other side. */
    float over = v_from.y + view.eye.y - view.sky.x;
    if (view.sky.w == 0.0 && over * (view.eye.y - view.sky.x) < 0.0) discard;
    float away = view.flash.y > 0.5 ? dot(v_from, view.ahead.xyz) : length(v_from);
    float fog = clamp((away - view.reach.x) / view.reach.y, 0.0, 1.0);
    vec3 colour = view.fog.rgb;
    if (fog < 1.0) {
        float light = v_light > 1.5 ? 1.0 : min(v_light + lamps(), 1.0);
        vec4 texel = v_uvw.z < -0.5 ? texture(art, vec3(light * 63.0 / 64.0 + 0.5 / 64.0, 0.5, -1.0 - v_uvw.z)) : surface(dx, dy);
        if (v_light > 1.5 && texel.a < 0.5) discard;
        vec3 lit = v_uvw.z < -0.5 ? texel.rgb : texel.rgb * light;
        colour = mix(lit, view.fog.rgb, fog);
    }
    o_colour = vec4(colour, 1.0);
}
