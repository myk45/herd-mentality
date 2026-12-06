#pragma once

#include <cstddef>

namespace hm {

/// One-shot sound effects.
enum class Sfx : std::size_t {
    Bark, Baa, Moo, Oink, Cluck, FoxYip, Thunder, Chime, DayStart, DayWin, DayLose, Squawk, Count
};

/// Continuous loops whose volume is driven by game state.
enum class Loop : std::size_t { Music, Wind, Rain, Count };

}  // namespace hm
