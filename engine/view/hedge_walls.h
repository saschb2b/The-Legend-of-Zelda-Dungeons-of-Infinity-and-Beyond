// The low wall that a hedge grows on: two courses of small teal stones along each side where the hedge ends, or meets another one that may go while it stays.
// The game shows it only from the south, where its own picture is enough. This one is for an eye that goes around (all_around.h).
#pragma once

#include "view/hedges.h"
#include "view/modeller.h"

namespace beyond {

// The upper left corner of the tile is at 0, and its ground at the height 0.
void add_hedge_wall(Modeller& to, const HedgeTile& tile);

}  // namespace beyond
