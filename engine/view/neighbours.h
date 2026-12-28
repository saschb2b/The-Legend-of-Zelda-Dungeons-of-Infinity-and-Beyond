// What stands side by side in a house, and which of it is drawn first. There are no depths (scene.h): what comes later covers what came before, and a room is
// drawn from the north to the south. That says nothing about two things with their feet in one row. But the eye is over the middle of a house, and from there the
// end of a cupboard hides a part of the stove beside it. So of two neighbours the one further away from that eye comes first, if need be in the row of the other.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

namespace beyond {

struct Neighbour {
    double left = 0, right = 0, back = 0, front = 0;  // the ground on which it stands
    int row = 0;                                      // the one in which it is drawn,
    int before = 0;                                   // and so many places before the others there
};

// `eye` is the column over which it stays.
void order_neighbours(std::vector<Neighbour>& all, double eye);

}  // namespace beyond
