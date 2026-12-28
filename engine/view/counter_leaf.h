// The leaf of a counter (counters.h). One that goes around a corner shuts off the place of whoever sells there, and its other end stands at a wall. So its last two tiles
// there are a leaf that one can lift: a seam goes through the cloth and down the front to its foot, two hinges of brass lie across it, and beside it the leaf has a post of its
// own. It is as wide as before, and nobody walks through it: that is up to the game.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "view/counters.h"
#include "view/modeller.h"
#include "view/props.h"

namespace beyond {

constexpr int kLeafTiles = 2;  // as wide as a person

// At which side of a tile the leaf begins that is a part of its counter (CounterTile::Side), or 0 if it does not. `front` is the row with the counter's front.
uint8_t find_seam(const Props& props, int plane, int column, int front);

// The seam on one tile of the top, over its cloth and its braid, with a hinge. And the one behind it, which is seen only by an eye behind the player.
void add_leaf_top(Modeller& to, const CounterTile& tile);
void add_leaf_back(Modeller& to, const CounterTile& tile);
// The seam in one tile of the front, and the leaf's post beside it
void add_leaf_front(Modeller& to, const CounterTile& tile);

}  // namespace beyond
