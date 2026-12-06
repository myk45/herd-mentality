#pragma once

#include <vector>

#include <glm/mat4x4.hpp>

#include "gfx/Model.h"

namespace hm {

/// Part indices of a creature model, resolved once by naming convention.
struct Rig {
    int head = -1;
    int tail = -1;
    int legs[4] = {-1, -1, -1, -1};  // front-left, front-right, back-left, back-right
    int legLeft = -1;                // bipeds
    int legRight = -1;
    int blades = -1;                 // windmill sails

    static Rig fromModel(const Model& model);
};

/// Procedural animation inputs.
struct PoseParams {
    float gaitPhase = 0.0f;  // radians
    float stride = 0.0f;     // 0 (standing) .. 1 (full run)
    float headPitch = 0.0f;  // + looks down (grazing)
    float headYaw = 0.0f;
    float tailAngle = 0.0f;  // yaw of the tail
    float tailLift = 0.0f;   // pitch of the tail
    float bladeAngle = 0.0f;
};

/// Fills `pose` with one local transform per model part (identity for unanimated parts).
void buildPose(const Rig& rig, std::size_t partCount, const PoseParams& params, std::vector<glm::mat4>& pose);

}  // namespace hm
