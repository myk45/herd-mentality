#pragma once

#include "gfx/Renderer.h"

namespace hm {

/// Maps the time of day and storm intensity to sky, sun and fog parameters.
/// `progress` runs 0 (morning) .. 1 (dusk); `storm` 0 (clear) .. 1 (downpour).
Environment computeEnvironment(float progress, float storm, float flash, float time);

}  // namespace hm
