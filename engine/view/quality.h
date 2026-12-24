// The looks of the view, from the one for weak graphics processors to the one for fast computers.
#pragma once

namespace beyond {

enum class Quality {
    kSmallest,  // the lamps and the main light at the corners of the models, and on floors from a small canvas. No shadows but at the feet
    kLight,     // light for every pixel of the game, and shadows, without what costs most
    kFull,      // everything
    kBest,      // and that finer, for computers with time to spare
};
constexpr int kQualities = 4;

constexpr bool is_full(Quality quality) { return quality >= Quality::kFull; }

}  // namespace beyond
