#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "audio/Sounds.h"

namespace hm {

enum class ThemeId : std::uint8_t { Classic, Indian, French, Japanese, Count };
inline constexpr std::size_t kThemeCount = static_cast<std::size_t>(ThemeId::Count);

struct WeightedModel {
    const char* model;
    float weight;
};

/// A theme-specific decoration placed at a fixed spot in the shared farm layout.
struct ThemeExtra {
    const char* model;
    glm::vec2 position;
    float heading;
    float scale;
    float collisionRadius;  // 0 = walk-through
};

/// Ground colours (sRGB).
struct ThemePalette {
    glm::vec3 grassA, grassB, grassDry;
    glm::vec3 wildA, wildB;
    glm::vec3 pathA, pathB;
    glm::vec3 mudA, mudB;
    glm::vec3 sand, pondBed;
};

/// Everything that makes a village look and sound regional. The farm layout, rules and
/// collision footprints are shared, so every theme plays the same.
struct Theme {
    ThemeId id;
    const char* name;
    const char* tagline;
    const char* house;     // fills the barn footprint (6 x 8 m)
    const char* landmark;  // fills the windmill footprint; a "blades" part spins if present
    float landmarkSpin;    // rad/s at calm
    const char* coop;
    const char* fence;     // 2 m section along +X
    const char* lantern;
    float lanternLightHeight;
    const char* cow;
    const char* decor;     // scattered patch near the dog's start
    std::vector<WeightedModel> fieldTrees;
    std::vector<WeightedModel> forestTrees;
    std::vector<ThemeExtra> extras;
    ThemePalette palette;
    std::array<glm::vec4, 5> flowers;  // sRGB tints
    glm::vec3 lanternColor;            // linear
    MusicStyle music;
};

const Theme& theme(ThemeId id);
ThemeId nextTheme(ThemeId id, int step);

}  // namespace hm
