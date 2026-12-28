// What a hall is dressed with: the columns of its upper storey, made as the pilasters below are, and cloth between them. Between two windows hangs one great
// cloth: it tells from afar what the room is about, and its colours are those of the carpet below. And in both corners of the south a pier stands before the
// wall, dark and close: the picture ends there and not the world.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/modeller.h"
#include "view/upper_storey.h"

namespace beyond {

// All of these stand or hang before a wall: the model has its ways along that, out of it, and up.

// Half of one that goes into the wall: a pale slab, a ring, a fluted shaft, another ring, a dark neck and a pale head.
struct HallColumn {
    double middle, wide, out;  // where it is, half as wide as its shaft, and how far that stands out
    double foot, beam;         // from here up to there
};
void add_hall_column(Modeller& to, const HallColumn& column, int kind, bool fine);

// From a rod at `top` down to `low`, where it ends in a point. `half` as wide as it is, and so far before the wall
void hang_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine);
void hang_great_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine);
// The same one after a war: torn from its lower corner upwards, its lower end in strips, and its gold has gone brown.
void hang_torn_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine);

// `front` is where the low wall in the south begins, and `floor` how high the floor is.
void add_piers(const std::vector<UpperStorey::Run>& runs, double front, double floor, int kind, bool fine, std::vector<Corner>& to);
// The same for a hall without anything round: with eight sides, and a light line down the front
void add_sharp_piers(const std::vector<UpperStorey::Run>& runs, double front, double floor, int kind, bool fine, std::vector<Corner>& to);

}  // namespace beyond
