#version 330 core
// Hemispheric ambient + shadowed sun, rim light, distance fog; optional water surface.

in vec3 v_worldPos;
in vec3 v_normal;
in vec3 v_color;
in vec4 v_tint;
in vec4 v_lightPos;

uniform sampler2DShadow u_shadowMap;
uniform float u_shadowTexel;
uniform vec3 u_sunDir;
uniform vec3 u_sunColor;
uniform vec3 u_skyColor;
uniform vec3 u_groundColor;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform vec3 u_cameraPos;
uniform float u_time;
uniform float u_water;
uniform float u_flash;

out vec4 o_color;

float shadowFactor() {
    vec3 proj = v_lightPos.xyz / v_lightPos.w * 0.5 + 0.5;
    if (proj.z >= 1.0) return 1.0;
    float sum = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            sum += texture(u_shadowMap, vec3(proj.xy + vec2(x, y) * u_shadowTexel * 1.25, proj.z - 0.0004));
        }
    }
    return sum / 9.0;
}

void main() {
    vec3 n = normalize(v_normal);
    vec3 albedo = v_color * v_tint.rgb;
    float alpha = v_tint.a;
    vec3 toCamera = normalize(u_cameraPos - v_worldPos);

    if (u_water > 0.5) {
        vec2 w = v_worldPos.xz;
        n = normalize(vec3(0.07 * sin(w.x * 1.7 + u_time * 1.3) + 0.04 * sin(w.y * 2.9 - u_time * 1.7),
                           1.0,
                           0.07 * cos(w.y * 1.9 + u_time * 1.1) + 0.04 * cos((w.x + w.y) * 1.3 + u_time)));
    }

    float ndl = max(dot(n, u_sunDir), 0.0);
    float shadow = ndl > 0.0 ? shadowFactor() : 0.0;
    vec3 ambient = mix(u_groundColor, u_skyColor, n.y * 0.5 + 0.5);
    vec3 color = albedo * (ambient + u_sunColor * ndl * shadow);

    float rim = pow(1.0 - max(dot(n, toCamera), 0.0), 3.0);
    color += rim * u_skyColor * albedo * 0.6;

    if (u_water > 0.5) {
        vec3 h = normalize(toCamera + u_sunDir);
        float spec = pow(max(dot(n, h), 0.0), 90.0) * shadow;
        float fresnel = pow(1.0 - max(dot(n, toCamera), 0.0), 4.0);
        color = mix(color, u_skyColor * 1.6, fresnel * 0.7) + u_sunColor * spec * 2.0;
        alpha = mix(alpha, 1.0, fresnel * 0.8);
    }

    color += u_flash * (albedo * 0.8 + 0.05);

    float dist = length(v_worldPos - u_cameraPos);
    float fog = 1.0 - exp(-(dist * u_fogDensity) * (dist * u_fogDensity));
    color = mix(color, u_fogColor, clamp(fog, 0.0, 1.0));

    o_color = vec4(pow(max(color, vec3(0.0)), vec3(1.0 / 2.2)), alpha);
}
