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

    // Vertical motion.
    if (intent.jump && !dog.airborne()) {
        dog.verticalSpeed = kJumpSpeed;
        events.push_back({GameEventType::DogJumped, dog.position});
    }
    if (dog.airborne()) {
        dog.verticalSpeed -= kGravity * dt;
        dog.height += dog.verticalSpeed * dt;
        if (dog.height <= 0.0f) {
            dog.height = 0.0f;
            dog.verticalSpeed = 0.0f;
            events.push_back({GameEventType::DogLanded, dog.position});
        }
    }

    const float topSpeed = dog.sneaking ? kSneakSpeed : (dog.sprinting ? kSprintSpeed : kWalkSpeed);
    const glm::vec2 desired = clampLength(intent.move, 1.0f) * topSpeed;
    const float control = dog.airborne() ? kAirControl : 1.0f;
    dog.velocity += clampLength(desired - dog.velocity, kAcceleration * control * dt);

    const glm::vec2 previous = dog.position;
    const auto fences = dog.height > kFenceClearance ? CollisionWorld::Fences::TallOnly : CollisionWorld::Fences::All;
    dog.position = world.resolve(dog.position + dog.velocity * dt, kRadius, fences);
    dog.velocity = (dog.position - previous) / dt;

    const float speed = glm::length(dog.velocity);
    if (speed > 0.2f) dog.heading = approachAngle(dog.heading, headingOf(dog.velocity), 14.0f * dt);
    if (!dog.airborne()) dog.gaitPhase += speed / kStrideLength * kTau * dt;

    dog.barkCooldown = std::max(0.0f, dog.barkCooldown - dt);
    dog.barkTimer = std::max(0.0f, dog.barkTimer - dt);
    dog.fireCooldown = std::max(0.0f, dog.fireCooldown - dt);
    dog.fireTimer = std::max(0.0f, dog.fireTimer - dt);
    if (intent.fire && dog.fireCooldown <= 0.0f) {
        dog.fireCooldown = kFireCooldown;
        dog.fireTimer = kFireDuration;
        events.push_back({GameEventType::DogFire, dog.position});
    }
    if (intent.bark && dog.barkCooldown <= 0.0f) {
        dog.barkCooldown = kBarkCooldown;
        dog.barkTimer = 0.35f;
        events.push_back({GameEventType::Bark, dog.position});
        return true;
    }
    return false;
}

}  // namespace hm
