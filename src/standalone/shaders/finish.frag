#version 450
/* After the world resolves, before the cockpit and the lettering. */
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(location = 0) out vec4 o_colour;

void main() {
    vec3 c = texelFetch(scene, ivec2(gl_FragCoord.xy), 0).rgb;
    /* Lift the shadows without sharpening texture noise. A single gain
       keeps the hue. Fade at both ends to leave black and highlights alone. */
    float peak = max(c.r, max(c.g, c.b));
    float d = 1.0 - peak;
    float gain = 1.0 + 0.25 * d*d*d*d*d * smoothstep(0.01, 0.09, peak);
    o_colour = vec4(c * gain, 1.0);
}
