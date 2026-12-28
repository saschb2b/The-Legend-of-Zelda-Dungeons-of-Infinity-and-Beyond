// Crystals that have broken out of the foot of a wall in those rooms of the mines that have no lamp: three to five of them, each with six sides and a point, out of a broken piece
// of rock. They are the blue ones that the game has in the terraces of that floor. They shine a little by themselves, so that one sees where a room ends, and his
// lamp shines back from them. They are large, never alone and a part of the wall, so nobody takes one for something to pick up.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/wall_feet.h"

namespace beyond {

class PropBuilder;

// Where a room has them, always at the same places
std::vector<WallFeet::Place> find_dim_crystals(const WallFeet& feet);
// Those of one place: four corners for each face, as those of bodies. First their light on what is around them. `size` is 1 for the largest.
void build_dim_crystals(std::vector<Corner>& to, const WallFeet::Place& place, double size, int seed, bool fine);
// All of a room (Hall::at_feet)
void add_dim_crystals(PropBuilder& to, const WallFeet& feet);

}  // namespace beyond
