#include "game/Fox.h"

#include <cmath>
#include <limits>

#include "core/MathUtil.h"

namespace hm {
namespace {
constexpr float kStalkSpeed = 5.4f;
constexpr float kCarrySpeed = 4.3f;
constexpr float kFleeSpeed = 8.0f;
constexpr float kRadius = 0.35f;
constexpr float kGrabDistance = 0.8f;
constexpr float kScareDistance = 3.2f;
constexpr float kStrideLength = 0.75f;
}  // namespace

void FoxBrain::reset(Fox& fox, float firstAppearance) const {
    fox = Fox{};
    fox.timer = firstAppearance;
}

glm::vec2 FoxBrain::nearestExit(glm::vec2 p) {
    const float d = Farm::kFieldHalfSize + 7.0f;
    const float toEast = d - p.x, toWest = d + p.x, toSouth = d - p.y;
    if (toEast <= toWest && toEast <= toSouth) return {d, p.y};
    if (toWest <= toSouth) return {-d, p.y};
    return {p.x, d};
}

int FoxBrain::choosePrey(const Fox& fox, const std::vector<Animal>& animals) const {
    int best = -1;
    float bestDist = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < animals.size(); ++i) {
        const Animal& a = animals[i];
        if (a.species != Species::Chicken || !a.isFree()) continue;
        const float d = glm::length(a.position - fox.position);
        if (d < bestDist) {
            bestDist = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

void FoxBrain::moveToward(Fox& fox, glm::vec2 target, float speed, const Dog& dog, bool avoidDog, const Farm& farm,
                          float dt) const {
    glm::vec2 dir = safeNormalize(target - fox.position);
    if (avoidDog) {
        const glm::vec2 fromDog = fox.position - dog.position;
        const float d = glm::length(fromDog);
        constexpr float kWary = 8.0f;
        if (d < kWary) dir = safeNormalize(dir + safeNormalize(fromDog) * 1.6f * (1.0f - d / kWary));
    }
    fox.velocity += clampLength(dir * speed - fox.velocity, 30.0f * dt);
    const glm::vec2 previous = fox.position;
    fox.position = farm.collision().resolve(fox.position + fox.velocity * dt, kRadius,
                                                CollisionWorld::Fences::None);
    fox.velocity = (fox.position - previous) / dt;
    const float s = glm::length(fox.velocity);
    if (s > 0.2f) fox.heading = approachAngle(fox.heading, headingOf(fox.velocity), 12.0f * dt);
    fox.gaitPhase += s / kStrideLength * kTau * dt;
}

void FoxBrain::update(Fox& fox, std::vector<Animal>& animals, const Dog& dog, bool barked, const Farm& farm, float dt,
                      float respawnInterval, Random& rng, EventQueue& events) const {
    const float dogDist = glm::length(fox.position - dog.position);
    const bool scared =
        fox.visible() && (dogDist < kScareDistance || (barked && dogDist < dog_tuning::kBarkRadius * 1.2f));

    if (scared && (fox.state == FoxState::Stalking || fox.state == FoxState::Carrying)) {
        if (fox.state == FoxState::Carrying && fox.prey >= 0) {
            Animal& chicken = animals[static_cast<std::size_t>(fox.prey)];
            chicken.state = AnimalState::Fleeing;
            chicken.panic = 1.0f;
            chicken.position = fox.position + forwardOf(fox.heading) * 0.6f;
            chicken.position = farm.collision().resolve(chicken.position, traits(Species::Chicken).radius);
            chicken.velocity = glm::vec2(0.0f);
        }
        fox.prey = -1;
        fox.state = FoxState::Fleeing;
        fox.exit = nearestExit(fox.position);
        events.push_back({GameEventType::FoxScared, fox.position});
    }

    switch (fox.state) {
        case FoxState::Hidden:
            fox.timer -= dt;
            if (fox.timer <= 0.0f) {
                if (choosePrey(fox, animals) < 0) {
                    fox.timer = 5.0f;  // nothing to steal right now; check again later
                    break;
                }
                fox.position = farm.randomEdgePoint(rng);
                fox.velocity = glm::vec2(0.0f);
                fox.state = FoxState::Stalking;
                fox.timer = 0.0f;
                events.push_back({GameEventType::FoxAppeared, fox.position});
            }
            break;

        case FoxState::Stalking: {
            fox.timer -= dt;
            if (fox.timer <= 0.0f || fox.prey < 0 || !animals[static_cast<std::size_t>(fox.prey)].isFree()) {
                fox.prey = choosePrey(fox, animals);
                fox.timer = 1.0f;
            }
            if (fox.prey < 0) {
                fox.state = FoxState::Fleeing;
                fox.exit = nearestExit(fox.position);
                break;
            }
            Animal& target = animals[static_cast<std::size_t>(fox.prey)];
            moveToward(fox, target.position, kStalkSpeed, dog, true, farm, dt);
            if (glm::length(target.position - fox.position) < kGrabDistance) {
                target.state = AnimalState::Carried;
                target.velocity = glm::vec2(0.0f);
                fox.state = FoxState::Carrying;
                fox.exit = nearestExit(fox.position);
                events.push_back({GameEventType::FoxGrabbed, fox.position, Species::Chicken});
            }
            break;
        }

        case FoxState::Carrying: {
            moveToward(fox, fox.exit, kCarrySpeed, dog, true, farm, dt);
            Animal& chicken = animals[static_cast<std::size_t>(fox.prey)];
            chicken.position = fox.position + forwardOf(fox.heading) * 0.55f;
            chicken.heading = fox.heading + kPi * 0.5f;
            if (glm::length(fox.exit - fox.position) < 1.5f) {
                chicken.state = AnimalState::Lost;
                events.push_back({GameEventType::FoxEscaped, fox.position});
                events.push_back({GameEventType::AnimalLost, fox.position, Species::Chicken});
                fox.prey = -1;
                fox.state = FoxState::Hidden;
                fox.timer = respawnInterval;
            }
            break;
        }

        case FoxState::Fleeing:
            moveToward(fox, fox.exit, kFleeSpeed, dog, false, farm, dt);
            if (glm::length(fox.exit - fox.position) < 1.5f) {
                fox.state = FoxState::Hidden;
                fox.timer = respawnInterval;
            }
            break;
    }
}

}  // namespace hm
