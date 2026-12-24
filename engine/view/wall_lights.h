// The lights on the walls of dungeons as bodies: a niche between two piers of stone with a slab over them, and before it two bowls of iron on
// a shelf. The game has the same ones everywhere.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

constexpr int kLightBowls = 2;

// The space of a light on its wall (pilasters.h), or on the top of one that is cut below it.
ModelSpace light_space(const WallFrame& frame);
void build_wall_light(Modeller& to, const WallFrame& frame, bool lit);
// The foot of the flame in one of its bowls, as a place in the room.
Vector place_of_flame(const WallFrame& frame, int number);

}  // namespace beyond
