#pragma once

#include <glm/vec2.hpp>

#include "game/Species.h"

namespace hm {

enum class AnimalState : std::uint8_t {
    Grazing,    // standing, head down
    Wandering,  // calm stroll
    Fleeing,    // spooked by the dog, a bark or the fox
    Penned,     // safely home; confined to its pen
    Carried,    // in the fox's jaws
    Lost,       // taken by the fox; no longer simulated or drawn
};

struct Animal {
    int id = 0;
    Species species = Species::Sheep;
    AnimalState state = AnimalState::Grazing;
    glm::vec2 position{0.0f};
    glm::vec2 velocity{0.0f};
    glm::vec2 wanderDir{0.0f, 1.0f};
    float heading = 0.0f;
    float stateTimer = 0.0f;
    float panic = 0.0f;       // 0..1, raised by barks, decays over time
    float gaitPhase = 0.0f;   // radians, advanced by distance travelled
    float vocalTimer = 0.0f;
    float happyTimer = 0.0f;  // celebratory hop after being penned

    bool isFree() const {
        return state == AnimalState::Grazing || state == AnimalState::Wandering || state == AnimalState::Fleeing;
    }
    bool isActive() const { return state != AnimalState::Lost; }
};

}  // namespace hm
