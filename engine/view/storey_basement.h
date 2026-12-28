// The upper storey of the basement (floor 2): the rain got here before the player. The castle's blocks stand on old brickwork, and over their ledge that comes back: low
// round arches spring straight from it, one beside the other, with small bricks in them and over them, until all is lost in the dark. At the sides, where one looks along
// the wall, chains of large blocks go up between the bricks instead. One arch is open to the yard, and the storm's water comes in through its bars and runs down the wall (cellar_water.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/upper_storey.h"

namespace beyond {

struct Hall;
const Hall& hall_of_the_basement();

struct BasementBay : UpperStorey::Bay {
    double half = 0;     // as wide is the opening of its arch,
    bool wet = false;    // water comes down below it,
    bool open = false;   // and there one sees the yard
};
std::vector<BasementBay> lay_basement_bays(const StoreySite& site, const UpperStorey::Run& run);

}  // namespace beyond
