#include "game/Atmosphere.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/MathUtil.h"

namespace hm {
namespace {

struct SkyKey {
    float progress;
    float elevationDeg;
    glm::vec3 sun;
    glm::vec3 zenith;
    glm::vec3 horizon;
    glm::vec3 ambient;
};

// Linear-space colours.
constexpr std::array<SkyKey, 5> kKeys = {{
    {0.00f, 22.0f, {1.45f, 1.2f, 0.95f}, {0.2f, 0.38f, 0.75f}, {0.78f, 0.74f, 0.72f}, {0.38f, 0.42f, 0.5f}},
    {0.40f, 58.0f, {1.7f, 1.6f, 1.45f}, {0.16f, 0.36f, 0.82f}, {0.6f, 0.74f, 0.9f}, {0.4f, 0.47f, 0.58f}},
    {0.75f, 28.0f, {1.65f, 1.3f, 0.85f}, {0.18f, 0.32f, 0.7f}, {0.78f, 0.72f, 0.62f}, {0.4f, 0.42f, 0.48f}},
    {0.92f, 12.0f, {1.5f, 0.8f, 0.4f}, {0.16f, 0.2f, 0.45f}, {0.9f, 0.55f, 0.35f}, {0.36f, 0.32f, 0.4f}},
    {1.00f, 4.0f, {1.1f, 0.45f, 0.22f}, {0.08f, 0.09f, 0.22f}, {0.7f, 0.35f, 0.25f}, {0.24f, 0.2f, 0.3f}},
}};

}  // namespace

Environment computeEnvironment(float progress, float storm, float flash, float time, bool nightMode) {
    progress = std::clamp(progress, 0.0f, 1.0f);
    storm = std::clamp(storm, 0.0f, 1.0f);

    std::size_t k = 0;
    while (k + 2 < kKeys.size() && progress > kKeys[k + 1].progress) ++k;
    const SkyKey& a = kKeys[k];
    const SkyKey& b = kKeys[k + 1];
    const float t = std::clamp((progress - a.progress) / (b.progress - a.progress), 0.0f, 1.0f);

    Environment env;
    const float elevation = glm::radians(glm::mix(a.elevationDeg, b.elevationDeg, t));
    const float azimuth = glm::mix(0.15f * kPi, 0.92f * kPi, progress);  // east -> south -> west
    env.sunDirection = glm::normalize(glm::vec3(std::cos(azimuth) * std::cos(elevation), std::sin(elevation),
                                                std::sin(azimuth) * std::cos(elevation)));
    env.sunColor = glm::mix(a.sun, b.sun, t);
    env.zenithColor = glm::mix(a.zenith, b.zenith, t);
    env.horizonColor = glm::mix(a.horizon, b.horizon, t);
    env.skyAmbient = glm::mix(a.ambient, b.ambient, t);
    env.groundAmbient = env.skyAmbient * glm::vec3(0.55f, 0.6f, 0.4f);
    env.cloudColor = glm::mix(glm::vec3(1.0f), env.horizonColor * 1.2f, 0.35f);
    env.cloudCover = 0.25f + 0.15f * progress;
    env.fogDensity = 0.0042f;
    env.wind = 0.22f;
    env.exposure = 0.72f;
    env.volumetric = 0.006f;
    // Lanterns light up as the sun sets (and when the storm darkens the sky).
    env.emissive = 3.0f * std::max(smoothstep01((progress - 0.82f) / 0.15f), storm * 0.8f);

    if (nightMode) {
        // The key light is the moon, rising in the east and arcing over the farm.
        const float moonElevation = glm::radians(glm::mix(25.0f, 62.0f, std::sin(progress * kPi * 0.8f)));
        const float moonAzimuth = glm::mix(0.1f * kPi, 0.75f * kPi, progress);
        env.sunDirection = glm::normalize(glm::vec3(std::cos(moonAzimuth) * std::cos(moonElevation),
                                                    std::sin(moonElevation),
                                                    std::sin(moonAzimuth) * std::cos(moonElevation)));
        env.sunColor = glm::vec3(0.12f, 0.16f, 0.30f);
        env.zenithColor = glm::vec3(0.006f, 0.01f, 0.03f);
        env.horizonColor = glm::vec3(0.03f, 0.045f, 0.085f);
        env.skyAmbient = glm::vec3(0.022f, 0.032f, 0.065f);
        env.groundAmbient = glm::vec3(0.008f, 0.01f, 0.014f);
        env.cloudColor = glm::vec3(0.05f, 0.06f, 0.09f);
        env.cloudCover = 0.25f;
        env.fogDensity = 0.006f;
        env.night = 1.0f;
        env.emissive = 3.0f;
        env.exposure = 1.35f;
        env.volumetric = 0.03f;
    }

    // Storm: dim and desaturate everything, thicken fog and clouds, whip up the wind.
    const glm::vec3 stormSky{0.1f, 0.11f, 0.14f};
    const glm::vec3 stormHorizon{0.15f, 0.16f, 0.19f};
    const glm::vec3 stormTint = nightMode ? glm::vec3(0.35f) : glm::vec3(1.0f);
    env.sunColor *= 1.0f - 0.88f * storm;
    env.zenithColor = glm::mix(env.zenithColor, stormSky * stormTint, storm);
    env.horizonColor = glm::mix(env.horizonColor, stormHorizon * stormTint, storm);
    env.skyAmbient = glm::mix(env.skyAmbient, glm::vec3(0.13f, 0.14f, 0.18f) * stormTint, storm);
    env.groundAmbient = glm::mix(env.groundAmbient, glm::vec3(0.06f, 0.065f, 0.06f) * stormTint, storm);
    env.cloudColor = glm::mix(env.cloudColor, glm::vec3(0.16f, 0.17f, 0.2f) * stormTint, storm);
    env.cloudCover = glm::mix(env.cloudCover, 1.0f, storm);
    env.fogDensity = glm::mix(env.fogDensity, 0.014f, storm);
    env.wind = glm::mix(env.wind, 0.85f, storm);
    env.storm = storm;
    env.flash = flash;
    env.time = time;
    return env;
}

}  // namespace hm
