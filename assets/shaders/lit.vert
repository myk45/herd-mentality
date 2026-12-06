#version 330 core
// Instanced, flat-shaded, vertex-coloured geometry with optional wind sway.

layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec3 a_color;
layout(location = 3) in mat4 a_model;
layout(location = 7) in vec4 a_tint;
layout(location = 8) in float a_emissive;

uniform mat4 u_viewProj;
uniform mat4 u_lightViewProj;
uniform float u_time;
uniform float u_wind;  // 0 disables sway; amplitude scales with model-space height squared

out vec3 v_worldPos;
out vec3 v_normal;
out vec3 v_color;
out vec4 v_tint;
out vec4 v_lightPos;
out float v_emissive;

void main() {
    vec3 p = a_position;
    if (u_wind > 0.0) {
        vec3 root = a_model[3].xyz;
        float h = max(p.y, 0.0);
        float phase = u_time * 1.9 + root.x * 0.31 + root.z * 0.23;
        float gust = sin(phase) + 0.45 * sin(phase * 2.3 + root.z * 0.7);
        p.x += gust * u_wind * h * h;
        p.z += cos(phase * 0.8) * u_wind * 0.5 * h * h;
    }
    vec4 world = a_model * vec4(p, 1.0);
    v_worldPos = world.xyz;
    v_normal = mat3(a_model) * a_normal;
    v_color = a_color;
    v_tint = a_tint;
    v_emissive = a_emissive;
    v_lightPos = u_lightViewProj * world;
    gl_Position = u_viewProj * world;
}
