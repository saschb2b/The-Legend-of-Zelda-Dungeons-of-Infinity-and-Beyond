// The raised edge around a platform as a body: a kerb of stone with a band of ornament on it that turns with its corners. And the steps that
// lead there.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "view/modeller.h"

namespace beyond {

struct BorderTile {
    static constexpr int kColumns = 3, kRows = 4;
    enum Side : uint8_t { kNone, kNorth, kSouth, kWest, kEast };
    int kind = 0;               // of dungeon
    int place = 0;              // which of the 3 x 4 tiles of its drawing it is, row by row
    bool north = false, south = false, west = false, east = false;  // where it goes on
    int notch = kNone;          // the side at which there is one, through which a liquid runs out (outlets.h)
};

// In the space of its tile on the floor (models.h), whose drawing has its colours.
void build_border(Modeller& to, const BorderTile& tile);

struct PlatformSteps {
    int kind = 0;               // of dungeon
    int columns = 1, rows = 1;  // of tiles, with two steps in each row
    int seed = 0;               // tells its stones from those of others
};
// In the space of its first tile. The game has the platform as high as the floor before it, so these are only slabs that lie aslant, each with
// its front edge over the next.
void build_platform_steps(Modeller& to, const PlatformSteps& steps);

}  // namespace beyond
