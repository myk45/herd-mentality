#include "game/Autopilot.h"

#include <limits>

#include "core/MathUtil.h"

namespace hm {

DogIntent Autopilot::think(const GameSession& session, const Farm& farm, float dt) {
    DogIntent intent;
    const Dog& dog = session.dog();
    const Fox& fox = session.fox();
    const auto& animals = session.animals();

    if (fox.state == FoxState::Stalking || fox.state == FoxState::Carrying) {
        const glm::vec2 to = fox.position - dog.position;
        intent.move = safeNormalize(to);
        intent.sprint = true;
        intent.bark = glm::length(to) < dog_tuning::kBarkRadius * 0.9f;
        return intent;
    }

    retargetTimer_ -= dt;
    const bool targetValid = target_ >= 0 && static_cast<std::size_t>(target_) < animals.size() &&
                             animals[static_cast<std::size_t>(target_)].isFree();
    if (!targetValid || retargetTimer_ <= 0.0f) {
        retargetTimer_ = 6.0f;
        target_ = -1;
        float best = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < animals.size(); ++i) {
            if (!animals[i].isFree()) continue;
            const float d = glm::length(animals[i].position - dog.position);
            if (d < best) {
                best = d;
                target_ = static_cast<int>(i);
            }
        }
    }
    if (target_ < 0) return intent;

    const Animal& a = animals[static_cast<std::size_t>(target_)];
    const Pen& pen = farm.penFor(a.species);
    const glm::vec2 gate = pen.gateCenter() + pen.gateNormal() * 2.5f;
    const glm::vec2 awayFromGate = safeNormalize(a.position - gate);
    const glm::vec2 herdSpot = a.position + awayFromGate * (traits(a.species).fearRadius * 0.8f);
    const glm::vec2 toSpot = herdSpot - dog.position;

    if (glm::length(toSpot) > 2.0f) {
        // Circle around the animal rather than charging through it.
        glm::vec2 dir = safeNormalize(toSpot);
        const glm::vec2 fromAnimal = dog.position - a.position;
        const float d = glm::length(fromAnimal);
        const float personal = traits(a.species).fearRadius * 0.9f;
        if (d < personal) dir = safeNormalize(dir + safeNormalize(fromAnimal) * (1.0f - d / personal) * 1.5f);
        intent.move = dir;
        intent.sprint = glm::length(toSpot) > 12.0f && dog.stamina > 0.5f;
    } else {
        intent.move = safeNormalize(a.position - dog.position) * 0.8f;
        intent.bark = a.species == Species::Cow && glm::length(a.position - dog.position) < 5.0f;
    }
    return intent;
}

}  // namespace hm
