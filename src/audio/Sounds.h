#pragma once

#include <cstddef>

namespace hm {

/// One-shot sound effects.
enum class Sfx : std::size_t {
    Bark, Baa, Moo, Oink, Cluck, FoxYip, Thunder, Chime, DayStart, DayWin, DayLose, Squawk, Jump, Land, Click, Fire, Sizzle, Count
};

/// Continuous loops whose volume is driven by game state.
enum class Loop : std::size_t { Music, Wind, Rain, Crickets, Birds, Count };

/// Regional flavour of the procedural music.
enum class MusicStyle { Classic, Indian, French, Japanese };

}  // namespace hm
