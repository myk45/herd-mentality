#pragma once

#include "gfx/Renderer.h"

namespace hm {

/// Maps the time of day and storm intensity to sky, sun and fog parameters.
/// `progress` runs 0 (start) .. 1 (end of the day); `storm` 0 (clear) .. 1 (downpour).
/// Day mode runs morning -> dusk; night mode runs moonrise -> midnight under the moon.
Environment computeEnvironment(float progress, float storm, float flash, float time, bool nightMode);

}  // namespace hm
