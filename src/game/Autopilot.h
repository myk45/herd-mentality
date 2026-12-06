#pragma once

#include "game/Dog.h"
#include "game/Farm.h"
#include "game/GameSession.h"

namespace hm {

/// A simple herding AI: chases off the fox, otherwise circles behind the nearest stray and
/// pushes it toward its gate. Drives the title-screen attract mode and benchmarks.
class Autopilot {
public:
    DogIntent think(const GameSession& session, const Farm& farm, float dt);

private:
    int target_ = -1;
    float retargetTimer_ = 0.0f;
};

}  // namespace hm
