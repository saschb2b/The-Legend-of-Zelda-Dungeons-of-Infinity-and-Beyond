// The cracks that the game draws on the walls of dungeons. Some of them show where a bomb opens a wall, so one has to find them as easily
// as in the game's own drawing. How they run over a wall's stones: WallCourses::add_cracks.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/cells.h"

namespace beyond {

struct RoomTiles;

// Whether a tile that lies on a wall is one of a crack.
bool is_crack(uint32_t tile);
// Counted from the room's corner, those on the lower floor first.
std::vector<WallCrack> find_cracks(const RoomTiles& tiles);

}  // namespace beyond
