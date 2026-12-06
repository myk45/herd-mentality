#version 330 core
// Gradient sky with sun disc, drifting fbm clouds and storm darkening.

in vec2 v_uv;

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
uniform float u_night;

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
    vec4 farPoint = u_invViewProj * vec4(v_uv * 2.0 - 1.0, 1.0, 1.0);
    vec3 dir = normalize(farPoint.xyz / farPoint.w - u_cameraPos);

    float up = max(dir.y, 0.0);
    vec3 color = mix(u_horizonColor, u_zenithColor, pow(up, 0.55));
    if (dir.y < 0.0) color = u_horizonColor;

    float sunAmount = max(dot(dir, u_sunDir), 0.0);
    float clear = 1.0 - u_storm;
    float day = 1.0 - u_night;
    // Sun disc by day; at night the key light is the moon: a crisp disc with a soft halo.
    color += u_sunColor * (pow(sunAmount, 900.0) * 40.0 + pow(sunAmount, 12.0) * 0.35) * clear * day;
    float moonDisc = smoothstep(0.99935, 0.99955, sunAmount);
    color += (vec3(2.6, 2.7, 3.0) * moonDisc + vec3(0.06, 0.08, 0.14) * pow(sunAmount, 32.0)) * clear * u_night;

    // Stars: hashed cells on the sky dome, twinkling, hidden by clouds and storm.
    if (u_night > 0.0 && dir.y > 0.0) {
        vec3 cell = floor(dir * 220.0);
        float h = hash(cell.xy + cell.z * 17.13);
        float star = step(0.9965, h) * (0.6 + 0.4 * sin(u_time * 3.0 + h * 400.0));
        color += vec3(0.9, 0.95, 1.0) * star * 1.5 * u_night * clear * smoothstep(0.0, 0.25, dir.y);
    }

    if (dir.y > 0.0) {
        vec2 uv = dir.xz / (dir.y + 0.12) * 1.3 + vec2(u_time * 0.012, u_time * 0.005);
        float n = fbm(uv);
        float threshold = mix(0.62, 0.28, u_cloudCover);
        float density = smoothstep(threshold, threshold + 0.25, n) * smoothstep(0.0, 0.12, dir.y);
        vec3 lit = u_cloudColor * (0.85 + 0.4 * pow(sunAmount, 4.0) * clear);
        density *= 1.0 - 0.45 * u_night * (1.0 - u_storm);
        vec3 shade = mix(lit, lit * 0.55, smoothstep(threshold, threshold + 0.5, n));
        color = mix(color, shade, density * 0.95);
    }

    color += u_flash * vec3(0.7, 0.75, 0.9);
    o_color = vec4(max(color, vec3(0.0)), 1.0);
}
