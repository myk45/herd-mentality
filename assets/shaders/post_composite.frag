#version 330 core
// Combines scene, ray-marched AO, volumetric light and bloom; ACES tone mapping to sRGB.
in vec2 v_uv;

uniform sampler2D u_scene;
uniform sampler2D u_ao;
uniform sampler2D u_volumetric;
uniform sampler2D u_bloom;
uniform int u_useRayTracing;
uniform int u_useBloom;
uniform float u_exposure;
uniform float u_bloomStrength;

out vec4 o_color;

vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec3 color = texture(u_scene, v_uv).rgb;
    if (u_useRayTracing == 1) {
        color *= mix(0.35, 1.0, texture(u_ao, v_uv).r);
        color += texture(u_volumetric, v_uv).rgb;
    }
    if (u_useBloom == 1) color += texture(u_bloom, v_uv).rgb * u_bloomStrength;
    color = aces(color * u_exposure);
    // ACES desaturates bright colours; win some saturation back for the toy-like palette.
    float grey = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = max(mix(vec3(grey), color, 1.08), 0.0);
    color = pow(color, vec3(1.0 / 2.2));
    vec2 c = v_uv - 0.5;
    color *= 1.0 - dot(c, c) * 0.45;  // gentle vignette
    float luma = dot(color, vec3(0.299, 0.587, 0.114));
    o_color = vec4(color, luma);
}
