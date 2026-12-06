#version 330 core
// Water with screen-space ray-traced reflections and depth-aware refraction.
// A reflected ray is marched through the depth buffer of the opaque scene; on a hit
// the scene colour at that point is reflected, otherwise the sky is.

in vec3 v_worldPos;
in vec3 v_normal;
in vec3 v_color;
in vec4 v_tint;
in vec4 v_lightPos;
in float v_emissive;

uniform sampler2D u_sceneColor;
uniform sampler2D u_sceneDepth;
uniform sampler2DShadow u_shadowMap;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform mat4 u_invProj;
uniform vec2 u_screenSize;
uniform vec3 u_cameraPos;
uniform vec3 u_sunDir;
uniform vec3 u_sunColor;
uniform vec3 u_skyColor;
uniform vec3 u_zenithColor;
uniform vec3 u_horizonColor;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform float u_time;
uniform float u_flash;
uniform int u_rayTrace;

const int kMaxLights = 16;
uniform int u_lightCount;
uniform vec4 u_lightPosRadius[kMaxLights];
uniform vec3 u_lightColor[kMaxLights];

out vec4 o_color;

vec3 viewPosAt(vec2 uv) {
    float d = texture(u_sceneDepth, uv).r;
    vec4 p = u_invProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

vec3 skyColor(vec3 dir) {
    float up = max(dir.y, 0.0);
    vec3 sky = mix(u_horizonColor, u_zenithColor, pow(up, 0.55));
    float sun = pow(max(dot(dir, u_sunDir), 0.0), 600.0);
    return sky + u_sunColor * sun * 6.0;
}

// Returns reflected radiance; alpha = 1 if the ray hit scene geometry.
vec4 traceReflection(vec3 originVS, vec3 dirVS) {
    float stepLen = 0.35;
    vec3 p = originVS + dirVS * 0.2;
    vec2 lastUv = vec2(0.0);
    for (int i = 0; i < 48; ++i) {
        vec3 prev = p;
        p += dirVS * stepLen;
        stepLen *= 1.08;
        vec4 clip = u_proj * vec4(p, 1.0);
        if (clip.w <= 0.0) break;
        vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) break;
        float sceneZ = viewPosAt(uv).z;
        float diff = sceneZ - p.z;  // > 0: the ray went behind the surface
        if (diff > 0.0 && diff < 1.2 + stepLen) {
            // Binary refinement between the last two samples.
            vec3 a = prev, b = p;
            for (int j = 0; j < 5; ++j) {
                vec3 mid = (a + b) * 0.5;
                vec4 c = u_proj * vec4(mid, 1.0);
                vec2 muv = c.xy / c.w * 0.5 + 0.5;
                if (viewPosAt(muv).z - mid.z > 0.0) b = mid; else a = mid;
                uv = muv;
            }
            vec2 edge = smoothstep(vec2(0.0), vec2(0.08), uv) * (1.0 - smoothstep(vec2(0.92), vec2(1.0), uv));
            return vec4(texture(u_sceneColor, uv).rgb, edge.x * edge.y);
        }
        lastUv = uv;
    }
    return vec4(0.0);
}

void main() {
    vec2 w = v_worldPos.xz;
    vec3 n = normalize(vec3(0.06 * sin(w.x * 1.7 + u_time * 1.3) + 0.035 * sin(w.y * 2.9 - u_time * 1.7),
                            1.0,
                            0.06 * cos(w.y * 1.9 + u_time * 1.1) + 0.035 * cos((w.x + w.y) * 1.3 + u_time)));
    vec3 toCamera = normalize(u_cameraPos - v_worldPos);
    vec2 uv = gl_FragCoord.xy / u_screenSize;

    // Refraction tinted by the water depth below this pixel.
    vec3 surfaceVS = (u_view * vec4(v_worldPos, 1.0)).xyz;
    float depthBelow = max(surfaceVS.z - viewPosAt(uv).z, 0.0);
    vec2 refrUv = clamp(uv + n.xz * 0.04 * clamp(depthBelow, 0.0, 1.0), vec2(0.001), vec2(0.999));
    vec3 refracted = texture(u_sceneColor, refrUv).rgb;
    vec3 deepColor = vec3(0.02, 0.09, 0.11) * (u_skyColor * 2.0 + u_sunColor * 0.3);
    vec3 absorb = exp(-depthBelow * vec3(1.1, 0.55, 0.42));
    vec3 below = mix(deepColor, refracted, absorb);

    // Reflection.
    vec3 r = reflect(-toCamera, n);
    vec3 reflected = skyColor(r);
    if (u_rayTrace == 1) {
        vec3 dirVS = normalize(mat3(u_view) * r);
        vec4 hit = traceReflection(surfaceVS, dirVS);
        reflected = mix(reflected, hit.rgb, hit.a);
    }
    for (int i = 0; i < kMaxLights; ++i) {
        if (i >= u_lightCount) break;
        vec3 toLight = u_lightPosRadius[i].xyz - v_worldPos;
        float d = length(toLight);
        float spec = pow(max(dot(r, toLight / d), 0.0), 120.0);
        reflected += u_lightColor[i] * spec * clamp(1.0 - d / (u_lightPosRadius[i].w * 2.5), 0.0, 1.0) * 3.0;
    }

    float fresnel = 0.03 + 0.97 * pow(1.0 - max(dot(n, toCamera), 0.0), 5.0);
    vec3 color = mix(below, reflected, clamp(fresnel * 1.4, 0.0, 1.0));
    vec3 h = normalize(toCamera + u_sunDir);
    color += u_sunColor * pow(max(dot(n, h), 0.0), 200.0) * 2.5;

    float foam = 1.0 - smoothstep(0.0, 0.18, depthBelow);
    color = mix(color, (u_skyColor + u_sunColor) * 0.9, foam * 0.5);
    color += u_flash * 0.2;

    float dist = length(v_worldPos - u_cameraPos);
    float fog = 1.0 - exp(-(dist * u_fogDensity) * (dist * u_fogDensity));
    o_color = vec4(mix(color, u_fogColor, clamp(fog, 0.0, 1.0)), 1.0);
}
