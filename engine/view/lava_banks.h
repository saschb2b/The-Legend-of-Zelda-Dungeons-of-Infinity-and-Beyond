// The rock around the lava of the mines. The game draws it as it draws that around a lower floor (Walls::slope_down): one bank on all four sides, as wide as every other, that gets
// redder towards its foot. So the lava lies in a pit of its own.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/cells.h"

namespace beyond {

struct RoomTiles;
class WallCourses;

// Every pool of lava in a room that has such rock on all of its sides, and nothing over it. Around any other it stands upright.
std::vector<LavaPit> find_lava_pits(const RoomTiles& tiles, const CellGrid& grid);

// Adds what lies in these rows of tiles, from the back to the front.
void lay_lava_banks(const WallCourses& courses, const CellGrid& grid, int first, int last, std::vector<Corner>& corners);

}  // namespace beyond
