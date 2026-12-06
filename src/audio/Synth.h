#pragma once

#include <vector>

#include "audio/Sounds.h"

namespace hm::synth {

inline constexpr int kSampleRate = 44100;

/// Procedurally generates a mono sample buffer in [-1, 1] for each sound.
std::vector<float> generate(Sfx sfx);
std::vector<float> generate(Loop loop);

}  // namespace hm::synth
