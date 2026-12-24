// The forges of the mines: a basin of iron with eight corners, whose edge is red hot, and coals that glow in it. The game's tiles say how large
// each of them is, and its own coals lie on the floor below these.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/modeller.h"
#include "view/props.h"

namespace beyond {

class PropBuilder;

struct CoalPit {
    int left = 0, top = 0, columns = 0, rows = 0;  // tiles
};
std::vector<CoalPit> find_coal_pits(const Props& props, int plane);
// In the picture of the game, from its upper left corner.
void add_coal_pit(Modeller& to, double wide, double deep, int seed);

// Builds all of them, and says in `props` which tiles are theirs.
void build_coal_pits(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
