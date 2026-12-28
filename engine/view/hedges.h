// Clipped hedges and roofs that a vine has overgrown, tile by tile. A hedge has small round leaves and is cut flat, light on its top and with a darker edge. A vine has
// large leaves with three points. As thick as the game draws it, it lies on a roof in round lobes, which also end it on every side.
#pragma once

#include "view/plants.h"

namespace beyond {

struct HedgeTile {
    enum Side { kNorth, kEast, kSouth, kWest, kSides };
    double x = 0, y = 0, z = 0;  // its upper left corner in the room, and how high its top lies there
    double deep = 0;             // from its top down to the ground. 0: a roof
    double rise[4] = {};         // of a roof over that height: its upper left, upper right, lower left and lower right corner
    double slope[4][2] = {};     // and how steep it goes up to the east and to the south at each of them
    bool open[kSides] = {};      // where it ends
    bool meets[kSides] = {};     // where another one begins at a corner, which may go while this one stays (wholes.h)
    bool notch[4] = {};          // at which of these corners, though it goes on at both sides of it
    bool snows = false;          // it is winter, and nothing blossoms
    Season season = {};          // or another time of the year (season_leaves.h)

    static constexpr double kStones = 6;  // how high the low wall is that a hedge grows on (hedge_walls.h)
};

// `foot` is the dark inside, which has to come before the leaves of all tiles beside it, and `crown` the leaves.
Plant grow_hedge(const HedgeTile& tile);

// For the lighter qualities: the same as a few quads that show pictures (plant_page.h), and what each of these pictures shows, around 0.
Plant grow_hedge_net(const HedgeTile& tile);
bool shows_vine(int number);  // whether that picture is one of an overgrown roof
std::vector<Corner> grow_hedge_picture(int number, bool snows, const Season& season = {});
bool is_inside_hedge(const Corner& corner);  // of such a picture, which is as large as the hedge. What surrounds it reaches further.

}  // namespace beyond
