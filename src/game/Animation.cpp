#include "game/Animation.h"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace hm {

Rig Rig::fromModel(const Model& model) {
    Rig rig;
    rig.head = model.findPart("head");
    rig.tail = model.findPart("tail");
    rig.legs[0] = model.findPart("leg_fl");
    rig.legs[1] = model.findPart("leg_fr");
    rig.legs[2] = model.findPart("leg_bl");
    rig.legs[3] = model.findPart("leg_br");
    rig.legLeft = model.findPart("leg_l");
    rig.legRight = model.findPart("leg_r");
    rig.blades = model.findPart("blades");
    return rig;
}

void buildPose(const Rig& rig, std::size_t partCount, const PoseParams& p, std::vector<glm::mat4>& pose) {
    pose.assign(partCount, glm::mat4(1.0f));
    const auto rotate = [&](int part, float angle, const glm::vec3& axis) {
        if (part >= 0 && static_cast<std::size_t>(part) < partCount) {
            pose[static_cast<std::size_t>(part)] = glm::rotate(pose[static_cast<std::size_t>(part)], angle, axis);
        }
    };
    const glm::vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};

    // Trot: diagonal pairs move together.
    const float swing = std::sin(p.gaitPhase) * 0.75f * p.stride;
    rotate(rig.legs[0], swing, kX);
    rotate(rig.legs[3], swing, kX);
    rotate(rig.legs[1], -swing, kX);
    rotate(rig.legs[2], -swing, kX);
    rotate(rig.legLeft, swing * 1.1f, kX);
    rotate(rig.legRight, -swing * 1.1f, kX);

    rotate(rig.head, p.headYaw, kY);
    rotate(rig.head, p.headPitch, kX);
    rotate(rig.tail, p.tailAngle, kY);
    rotate(rig.tail, p.tailLift, kX);
    rotate(rig.blades, p.bladeAngle, kZ);
}

}  // namespace hm
