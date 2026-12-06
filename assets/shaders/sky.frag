#version 330 core
// Gradient sky with sun disc, drifting fbm clouds and storm darkening.

in vec2 v_ndc;

uniform mat4 u_invViewProj;
uniform vec3 u_cameraPos;
uniform vec3 u_sunDir;
uniform vec3 u_sunColor;
uniform vec3 u_zenithColor;
uniform vec3 u_horizonColor;
uniform vec3 u_cloudColor;
uniform float u_cloudCover;
uniform float u_storm;
uniform float u_flash;
uniform float u_time;

out vec4 o_color;

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; ++i) {
        v += a * noise(p);
        p = p * 2.03 + vec2(17.1, 9.2);
        a *= 0.5;
    }
    return v;
}

void main() {
    vec4 farPoint = u_invViewProj * vec4(v_ndc, 1.0, 1.0);
    vec3 dir = normalize(farPoint.xyz / farPoint.w - u_cameraPos);

    float up = max(dir.y, 0.0);
    vec3 color = mix(u_horizonColor, u_zenithColor, pow(up, 0.55));
    if (dir.y < 0.0) color = u_horizonColor;

    float sunAmount = max(dot(dir, u_sunDir), 0.0);
    float clear = 1.0 - u_storm;
    color += u_sunColor * (pow(sunAmount, 900.0) * 8.0 + pow(sunAmount, 12.0) * 0.35) * clear;

    if (dir.y > 0.0) {
        vec2 uv = dir.xz / (dir.y + 0.12) * 1.3 + vec2(u_time * 0.012, u_time * 0.005);
        float n = fbm(uv);
        float threshold = mix(0.62, 0.28, u_cloudCover);
        float density = smoothstep(threshold, threshold + 0.25, n) * smoothstep(0.0, 0.12, dir.y);
        vec3 lit = u_cloudColor * (0.85 + 0.4 * pow(sunAmount, 4.0) * clear);
        vec3 shade = mix(lit, lit * 0.55, smoothstep(threshold, threshold + 0.5, n));
        color = mix(color, shade, density * 0.95);
    }

    color += u_flash * vec3(0.7, 0.75, 0.9);
    o_color = vec4(pow(max(color, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
}
