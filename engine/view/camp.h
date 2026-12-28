// What a traveller cooks before the tent in which he rests (Staging::rest): soup in a small kettle with a spoon in it, for he eats alone. It hangs from a stick over the
// game's own firewood. The soup is cold until he lights the fire. Then it steams (Effects::watch_fire).
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include "view/modeller.h"
#include "view/thing_shapes.h"

namespace beyond {

struct Camp {
    // The mouth of the kettle, as seen from the upper left corner of the wood's picture
    static constexpr double kX = 8, kY = 7, kHigh = 12.8;
    // Under it the flames are low, and they go up on both sides: so far from its middle.
    static constexpr double kAside = 4.7;
};

// From the lower left corner of that picture, so `y` is below 0
void add_camp(Modeller& to);
void add_camp(const SolidPlace& place, bool fine, ShapeFaces& to);

}  // namespace beyond
