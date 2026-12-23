#version 450
layout(location = 0) in vec4 v_colour;
layout(location = 1) in noperspective vec4 v_at;
layout(location = 0) out vec4 o_colour;

void main() {                                            /* with round ends */
    float from = length(vec2(max(abs(v_at.x) - v_at.z, 0.0), v_at.y));
    o_colour = vec4(v_colour.rgb, v_colour.a * clamp(v_at.w - from + 0.5, 0.0, 1.0));
}
