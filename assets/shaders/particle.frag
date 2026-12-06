#version 330 core
in vec2 v_uv;
in vec4 v_color;
in float v_round;

uniform float u_light;

out vec4 o_color;

void main() {
    float alpha = v_color.a;
    if (v_round > 0.5) {
        float d = length(v_uv);
        if (d > 1.0) discard;
        alpha *= smoothstep(1.0, 0.55, d);
    } else {
        alpha *= 1.0 - abs(v_uv.x);
    }
    o_color = vec4(v_color.rgb * u_light, alpha);
}
