// The faces of a carving (carvings.h) on a wall. Cells of nearly the same height run into each other, so that a shield is round. Between
// all others there are edges.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/carvings.h"
#include "view/wall_frame.h"

namespace beyond {

// Where a carving lies on the drawing of its wall: its upper left corner in pixels, and how far in front of the wall. A step of its heights
// is so many times as high as others.
struct CarvingSpot {
    double along = 0, down = 0, out = 0, stretch = 1;
    int first = 0, last = 255;  // only these columns
    double shaded = 0;          // so many pixels below its upper edge lie in the shade of what stands out above, and some beside it
};

// Adds four corners for each face, in the order of solids.h, and the faces in that in which they have to be drawn: from the foot of the wall
// to its top. `more_u` is added to the place of its picture. Gives the number of faces that were added when each row was done, from the lowest.
std::vector<uint32_t> add_carving(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot, double more_u, std::vector<Corner>& to);
// The soft shade that something throws on the wall behind it: the part of the drawing that it covers, and how dark, from 0 to 1.
struct WallShade {
    double left = 0, top = 0, right = 0, bottom = 0, dark = 0;
};
void add_wall_shade(const WallShade& shade, const WallFrame& frame, std::vector<Corner>& to);

}  // namespace beyond
