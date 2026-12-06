#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <glm/vec4.hpp>

#include "audio/Sounds.h"

namespace hm {

enum class Species : std::uint8_t { Sheep, Pig, Cow, Chicken, Count };
inline constexpr std::size_t kSpeciesCount = static_cast<std::size_t>(Species::Count);

/// Data-driven behaviour and presentation per species.
struct SpeciesTraits {
    const char* name;
    const char* model;
    float radius;        // collision radius (m)
    float walkSpeed;     // calm wandering speed (m/s)
    float fleeSpeed;     // top speed when spooked
    float acceleration;  // steering responsiveness
    float fearRadius;    // dog distance that starts a flee
    float separation;    // flocking weights
    float cohesion;
    float alignment;
    float neighborRadius;
    float grazeChance;   // probability of grazing vs wandering when calm
    float jitter;        // erratic direction changes while fleeing (chickens!)
    float strideLength;  // metres per gait cycle
    int points;
    Sfx voice;
    glm::vec4 uiColor;   // sRGB
    float signScale;     // scale of the miniature on the pen sign
};

inline const SpeciesTraits& traits(Species s) {
    static const std::array<SpeciesTraits, kSpeciesCount> kTable = {{
        {"SHEEP", "sheep", 0.45f, 0.9f, 4.6f, 7.0f, 6.5f, 2.2f, 1.4f, 0.9f, 5.0f, 0.55f, 0.1f, 1.1f, 100, Sfx::Baa,
         {0.95f, 0.95f, 0.92f, 1.0f}, 0.9f},
        {"PIGS", "pig", 0.5f, 0.8f, 3.9f, 5.0f, 5.0f, 2.0f, 0.25f, 0.2f, 4.0f, 0.6f, 0.25f, 0.9f, 150, Sfx::Oink,
         {0.96f, 0.6f, 0.65f, 1.0f}, 0.8f},
        {"COWS", "cow", 0.85f, 0.6f, 3.1f, 3.2f, 3.6f, 2.4f, 0.5f, 0.4f, 6.0f, 0.7f, 0.05f, 1.6f, 200, Sfx::Moo,
         {0.35f, 0.3f, 0.28f, 1.0f}, 0.5f},
        {"CHICKENS", "chicken", 0.25f, 1.1f, 5.4f, 12.0f, 4.5f, 1.6f, 0.6f, 0.3f, 3.0f, 0.5f, 1.6f, 0.45f, 50,
         Sfx::Cluck, {0.98f, 0.82f, 0.3f, 1.0f}, 1.4f},
    }};
    return kTable[static_cast<std::size_t>(s)];
}

}  // namespace hm
