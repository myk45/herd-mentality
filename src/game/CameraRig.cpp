#include "game/CameraRig.h"

#include <algorithm>
#include <cmath>

#include "core/MathUtil.h"

namespace hm {
namespace {
constexpr float kMouseSensitivity = 0.0035f;
constexpr float kKeyTurnRate = 2.2f;  // rad/s
constexpr float kMinPitch = 0.12f;
constexpr float kMaxPitch = 1.25f;
constexpr float kMinDistance = 6.0f;
constexpr float kMaxDistance = 32.0f;

glm::vec3 eyeFor(const glm::vec3& target, float yaw, float pitch, float distance) {
    const glm::vec2 f = forwardOf(yaw);
    const float horizontal = std::cos(pitch) * distance;
    return target + glm::vec3(-f.x * horizontal, std::sin(pitch) * distance, -f.y * horizontal);
}
}  // namespace

void CameraRig::reset(const glm::vec3& target, float yaw) {
    target_ = target;
    yaw_ = yaw;
    eye_ = eyeFor(target_, yaw_, pitch_, distance_);
}

void CameraRig::follow(float dt, const glm::vec3& target, const Input& input, bool acceptMouse,
                       const Terrain& terrain) {
    if (acceptMouse) {
        const glm::vec2 mouse = input.lookDelta();
        yaw_ -= mouse.x * kMouseSensitivity;
        pitch_ += mouse.y * kMouseSensitivity;
        targetDistance_ = std::clamp(targetDistance_ - input.wheelDelta() * 1.5f, kMinDistance, kMaxDistance);
    }
    const glm::vec2 rate = input.lookRate();
    yaw_ -= rate.x * kKeyTurnRate * dt;
    pitch_ += rate.y * kKeyTurnRate * 0.6f * dt;
    pitch_ = std::clamp(pitch_, kMinPitch, kMaxPitch);

    distance_ += (targetDistance_ - distance_) * damp(8.0f, dt);
    target_ += (target - target_) * damp(10.0f, dt);
    eye_ = eyeFor(target_, yaw_, pitch_, distance_);
    const float ground = terrain.height({eye_.x, eye_.z}) + 0.8f;
    eye_.y = std::max(eye_.y, ground);
}

void CameraRig::orbit(float dt, const glm::vec3& center, float radius, float height, float angularSpeed) {
    yaw_ += angularSpeed * dt;
    target_ = center;
    const glm::vec2 f = forwardOf(yaw_);
    eye_ = center + glm::vec3(-f.x * radius, height, -f.y * radius);
}

void CameraRig::apply(Camera& camera, float aspect) const {
    camera.setPerspective(glm::radians(55.0f), aspect, 0.2f, 400.0f);
    camera.lookAt(eye_, target_);
}

glm::vec2 CameraRig::planarForward() const { return forwardOf(yaw_); }

}  // namespace hm
