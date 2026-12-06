#include "game/Dog.h"

#include <algorithm>

#include "core/MathUtil.h"

namespace hm {

bool updateDog(Dog& dog, const DogIntent& intent, const CollisionWorld& world, float dt, EventQueue& events) {
    using namespace dog_tuning;

    const bool moving = glm::dot(intent.move, intent.move) > 0.01f;
    dog.sneaking = intent.sneak;
    dog.sprinting = intent.sprint && moving && !dog.sneaking && !dog.exhausted && dog.stamina > 0.0f;

    if (dog.sprinting) {
        dog.stamina = std::max(0.0f, dog.stamina - kStaminaDrain * dt);
        if (dog.stamina <= 0.0f) dog.exhausted = true;
    } else {
        dog.stamina = std::min(1.0f, dog.stamina + kStaminaRegen * dt);
        if (dog.exhausted && dog.stamina >= kRecoverThreshold) dog.exhausted = false;
    }

    const float topSpeed = dog.sneaking ? kSneakSpeed : (dog.sprinting ? kSprintSpeed : kWalkSpeed);
    const glm::vec2 desired = clampLength(intent.move, 1.0f) * topSpeed;
    dog.velocity += clampLength(desired - dog.velocity, kAcceleration * dt);

    const glm::vec2 previous = dog.position;
    dog.position = world.resolve(dog.position + dog.velocity * dt, kRadius);
    dog.velocity = (dog.position - previous) / dt;

    const float speed = glm::length(dog.velocity);
    if (speed > 0.2f) dog.heading = approachAngle(dog.heading, headingOf(dog.velocity), 14.0f * dt);
    dog.gaitPhase += speed / kStrideLength * kTau * dt;

    dog.barkCooldown = std::max(0.0f, dog.barkCooldown - dt);
    dog.barkTimer = std::max(0.0f, dog.barkTimer - dt);
    if (intent.bark && dog.barkCooldown <= 0.0f) {
        dog.barkCooldown = kBarkCooldown;
        dog.barkTimer = 0.35f;
        events.push_back({GameEventType::Bark, dog.position});
        return true;
    }
    return false;
}

}  // namespace hm
