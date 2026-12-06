#version 330 core
// Hemispheric ambient + shadowed key light + point lights + emission, distance fog.
// Outputs linear HDR radiance; tone mapping happens in post_composite.

in vec3 v_worldPos;
in vec3 v_normal;
in vec3 v_color;
in vec4 v_tint;
in vec4 v_lightPos;
in float v_emissive;

uniform sampler2DShadow u_shadowMap;
uniform float u_shadowTexel;
uniform vec3 u_sunDir;
uniform vec3 u_sunColor;
uniform vec3 u_skyColor;
uniform vec3 u_groundColor;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform vec3 u_cameraPos;
uniform float u_flash;
uniform float u_emissiveScale;

const int kMaxLights = 16;
uniform int u_lightCount;
uniform vec4 u_lightPosRadius[kMaxLights];
uniform vec3 u_lightColor[kMaxLights];

out vec4 o_color;

float shadowFactor() {
    vec3 proj = v_lightPos.xyz / v_lightPos.w * 0.5 + 0.5;
    if (proj.z >= 1.0 || proj.x <= 0.0 || proj.x >= 1.0 || proj.y <= 0.0 || proj.y >= 1.0) return 1.0;
    float sum = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            sum += texture(u_shadowMap, vec3(proj.xy + vec2(float(x), float(y)) * u_shadowTexel * 1.25, proj.z - 0.0004));
        }
    }
    return sum / 9.0;
}

void main() {
    vec3 n = normalize(v_normal);
    vec3 albedo = v_color * v_tint.rgb;
    vec3 toCamera = normalize(u_cameraPos - v_worldPos);

    float ndl = max(dot(n, u_sunDir), 0.0);
    float shadow = ndl > 0.0 ? shadowFactor() : 0.0;
    vec3 ambient = mix(u_groundColor, u_skyColor, n.y * 0.5 + 0.5);
    vec3 light = ambient + u_sunColor * ndl * shadow;

    for (int i = 0; i < kMaxLights; ++i) {
        if (i >= u_lightCount) break;
        vec3 toLight = u_lightPosRadius[i].xyz - v_worldPos;
        float dist = length(toLight);
        float falloff = clamp(1.0 - dist / u_lightPosRadius[i].w, 0.0, 1.0);
        falloff *= falloff;
        float lambert = max(dot(n, toLight / max(dist, 1e-3)), 0.0) * 0.85 + 0.15;
        light += u_lightColor[i] * falloff * lambert;
    }

    vec3 color = albedo * light;
    float rim = pow(1.0 - max(dot(n, toCamera), 0.0), 3.0);
    color += rim * u_skyColor * albedo * 0.6;
    color += albedo * v_emissive * u_emissiveScale;
    color += u_flash * (albedo * 0.8 + 0.05);

    float dist = length(v_worldPos - u_cameraPos);
    float fog = 1.0 - exp(-(dist * u_fogDensity) * (dist * u_fogDensity));
    color = mix(color, u_fogColor, clamp(fog, 0.0, 1.0));
    o_color = vec4(max(color, vec3(0.0)), v_tint.a);
}
