// The lights on the walls of dungeons as bodies: a niche between two piers of stone with a slab over them, or a plate in a smooth wall, and
// before it two bowls of iron. The game has the same ones everywhere.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

constexpr int kLightBowls = 2;

// The space of a light on its wall (pilasters.h), or on the top of one that is cut below it.
ModelSpace light_space(const WallFrame& frame);
// `kind` is that of the walls (wall_styles.h), or -1.
void build_wall_light(Modeller& to, const WallFrame& frame, bool lit, int kind);
// If it burns, its stones have that light: those of the corners from this one on.
void light_its_stones(const WallFrame& frame, std::vector<Corner>& corners, size_t first);
// The foot of the flame in one of its bowls, as a place in the room, and how high it burns.
Vector place_of_flame(const WallFrame& frame, int number);
double height_of_flame(const WallFrame& frame);

}  // namespace beyond
