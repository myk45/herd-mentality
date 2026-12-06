#pragma once

#include <glm/glm.hpp>

#include "core/Input.h"
#include "game/Terrain.h"
#include "gfx/Camera.h"

namespace hm {

/// Third-person orbit camera that trails a target; also does slow cinematic orbits.
class CameraRig {
public:
    void reset(const glm::vec3& target, float yaw);
    void follow(float dt, const glm::vec3& target, const Input& input, bool acceptMouse, const Terrain& terrain);
    void orbit(float dt, const glm::vec3& center, float radius, float height, float angularSpeed);
    void apply(Camera& camera, float aspect) const;

    /// Horizontal forward direction (x, z) of the view.
    glm::vec2 planarForward() const;
    float yaw() const { return yaw_; }

private:
    glm::vec3 target_{0.0f};
    glm::vec3 eye_{0.0f, 10.0f, 10.0f};
    float yaw_ = 3.14159265f;
    float pitch_ = 0.5f;
    float distance_ = 13.0f;
    float targetDistance_ = 13.0f;
};

}  // namespace hm
