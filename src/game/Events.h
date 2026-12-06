#pragma once

#include <vector>

#include <glm/vec2.hpp>

#include "game/Species.h"

namespace hm {

/// Things the simulation reports so presentation (audio, particles, HUD) can react
/// without the simulation knowing about any of them.
enum class GameEventType {
    AnimalPenned,   // value = points awarded
    AnimalLost,
    AnimalVocal,
    AnimalSpooked,
    Bark,
    DogJumped,
    DogFire,        // dragon breath starts
    AnimalBurned,
    DogLanded,
    FoxAppeared,
    FoxGrabbed,
    FoxScared,
    FoxEscaped,
    Thunder,
    DayStarted,
    AllPenned,
    DayEnded,
};

struct GameEvent {
    GameEventType type;
    glm::vec2 position{0.0f};
    Species species = Species::Sheep;
    int value = 0;
};

using EventQueue = std::vector<GameEvent>;

}  // namespace hm
