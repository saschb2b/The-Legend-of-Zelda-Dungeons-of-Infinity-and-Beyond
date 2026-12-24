// The rails around upper floors as bodies: a post, and pieces that run between posts. The game has two of them, a smooth round bar and a row of
// studs, and every kind of dungeon makes them of what it has: a coping on vases, a pipe, loaves of sandstone, logs, studs of rough or glazed stone.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct RailTile {
    enum Form : uint8_t { kNone, kPost, kAlong, kAcross };  // from north to south, and from west to east
    int kind = 0;             // of dungeon
    Form form = kNone;
    double from = 0, to = 8;  // where the piece begins and ends in its tile
    int seed = 0;             // no two rocks are the same
};
constexpr double kRailHigh = 6.6;  // and a post is half as high again

// In the space of its tile on the floor (models.h), whose drawing has its colours. The drawing shows it from above, three pixels too far north.
void build_rail(Modeller& to, const RailTile& tile);

}  // namespace beyond
