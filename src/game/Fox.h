#pragma once

#include <vector>

#include <glm/vec2.hpp>

#include "core/Random.h"
#include "game/Animal.h"
#include "game/Dog.h"
#include "game/Events.h"
#include "game/Farm.h"

namespace hm {

enum class FoxState { Hidden, Stalking, Carrying, Fleeing };

struct Fox {
    FoxState state = FoxState::Hidden;
    glm::vec2 position{0.0f, 80.0f};
    glm::vec2 velocity{0.0f};
    glm::vec2 exit{0.0f};
    float heading = 0.0f;
    float timer = 0.0f;
    float gaitPhase = 0.0f;
    int prey = -1;  // index into the animal list

    bool visible() const { return state != FoxState::Hidden; }
};

/// The chicken thief: sneaks in from the woods, snatches a free chicken and runs for the
/// fence. A bark or a close dog makes it drop its prize and bolt.
class FoxBrain {
public:
    void reset(Fox& fox, float firstAppearance) const;
    void update(Fox& fox, std::vector<Animal>& animals, const Dog& dog, bool barked, const Farm& farm, float dt,
                float respawnInterval, Random& rng, EventQueue& events) const;

private:
    int choosePrey(const Fox& fox, const std::vector<Animal>& animals) const;
    void moveToward(Fox& fox, glm::vec2 target, float speed, const Dog& dog, bool avoidDog, const Farm& farm,
                    float dt) const;
    static glm::vec2 nearestExit(glm::vec2 p);
};

}  // namespace hm
