#pragma once

#include <glm/vec2.hpp>

#include "game/Collision.h"
#include "game/Events.h"

namespace hm {

/// What the player (or the autopilot) wants the dog to do this step, in world space.
struct DogIntent {
    glm::vec2 move{0.0f};  // desired direction, length <= 1
    bool sprint = false;
    bool sneak = false;
    bool bark = false;
    bool jump = false;
    bool fire = false;
};

struct Dog {
    glm::vec2 position{0.0f};
    glm::vec2 velocity{0.0f};
    float heading = 0.0f;
    float stamina = 1.0f;
    float barkCooldown = 0.0f;
    float barkTimer = 0.0f;  // > 0 while the bark animation plays
    float fireCooldown = 0.0f;
    float fireTimer = 0.0f;  // > 0 while breathing fire

    bool breathingFire() const { return fireTimer > 0.0f; }
    float gaitPhase = 0.0f;
    float height = 0.0f;          // above the ground while jumping
    float verticalSpeed = 0.0f;
    bool sprinting = false;
    bool sneaking = false;
    bool exhausted = false;  // must recover before sprinting again

    bool airborne() const { return height > 0.0f || verticalSpeed > 0.0f; }
};

namespace dog_tuning {
inline constexpr float kRadius = 0.35f;
inline constexpr float kWalkSpeed = 5.6f;
inline constexpr float kSprintSpeed = 9.2f;
inline constexpr float kSneakSpeed = 2.3f;
inline constexpr float kAcceleration = 28.0f;
inline constexpr float kStaminaDrain = 0.3f;
inline constexpr float kStaminaRegen = 0.18f;
inline constexpr float kRecoverThreshold = 0.35f;
inline constexpr float kBarkCooldown = 1.1f;
inline constexpr float kBarkRadius = 10.0f;
inline constexpr float kFireCooldown = 10.0f;
inline constexpr float kFireDuration = 0.7f;
inline constexpr float kFireRange = 7.5f;
inline constexpr float kFireHalfAngle = 0.42f;  // radians either side of the snout
inline constexpr float kStrideLength = 0.7f;
inline constexpr float kJumpSpeed = 7.2f;      // apex ~1.2 m
inline constexpr float kGravity = 22.0f;
inline constexpr float kFenceClearance = 0.55f;  // height at which pen fences stop blocking
inline constexpr float kAirControl = 0.35f;
}  // namespace dog_tuning

/// Moves the dog. Returns true if it barked this step.
bool updateDog(Dog& dog, const DogIntent& intent, const CollisionWorld& world, float dt, EventQueue& events);

}  // namespace hm
