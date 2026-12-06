#pragma once

#include <vector>

#include <glm/vec2.hpp>

#include "core/Random.h"
#include "game/Animal.h"
#include "game/Events.h"
#include "game/Farm.h"

namespace hm {

/// What the herd is afraid of this step.
struct Threats {
    glm::vec2 dogPosition{0.0f};
    float dogSpeed = 0.0f;
    bool dogSneaking = false;
    bool barked = false;
    bool foxVisible = false;
    glm::vec2 foxPosition{0.0f};
};

/// Steering-behaviour simulation for every farm animal: flocking (separation, cohesion,
/// alignment), fleeing threats, grazing/wandering, obstacle avoidance and penning.
class HerdSystem {
public:
    void update(std::vector<Animal>& animals, const Threats& threats, const Farm& farm, float dt, Random& rng,
                EventQueue& events);

private:
    struct Neighborhood {
        glm::vec2 separation{0.0f};
        glm::vec2 cohesionCenter{0.0f};
        glm::vec2 averageVelocity{0.0f};
        int sameSpecies = 0;
    };

    void rebuildGrid(const std::vector<Animal>& animals);
    template <typename Fn>
    void forEachNear(glm::vec2 p, float radius, Fn&& fn) const;
    Neighborhood gatherNeighbors(const std::vector<Animal>& animals, const Animal& self) const;

    void steerFree(Animal& a, const std::vector<Animal>& animals, const Threats& threats, const Farm& farm, float dt,
                   Random& rng, EventQueue& events);
    void steerPenned(Animal& a, const std::vector<Animal>& animals, const Farm& farm, float dt, Random& rng);
    void separateOverlaps(std::vector<Animal>& animals) const;

    static constexpr float kCellSize = 4.0f;
    static constexpr float kGridOrigin = -52.0f;
    static constexpr int kGridDim = 26;
    std::vector<std::vector<int>> grid_ = std::vector<std::vector<int>>(kGridDim * kGridDim);
};

}  // namespace hm
