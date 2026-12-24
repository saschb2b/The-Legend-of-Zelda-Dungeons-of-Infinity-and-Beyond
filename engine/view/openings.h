// The light that falls into a room from outside, as patches on its floor. Nobody sees where it comes from: the walls end above the camera's head, and
// what is over them is not there. But the shape of a patch tells what is up there: tall windows, bars, a broken roof.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

struct Opening {
    enum Kind : uint8_t {
        kPool,     // nothing but a little more light in the middle of the room
        kArch,     // tall windows with an arch and bars of stone
        kBars,     // narrow ones behind bars of iron
        kGrate,    // round grates in the ceiling
        kLeaves,   // holes in a roof that has fallen in, with leaves around them
        kGlass,    // coloured glass
        kPointed,  // narrow ones that end in a point
        kSquare,   // the panes of a house
    };
    Kind kind = kPool;
    float x = 0, y = 0;     // the middle of the end where the light comes from, or of all of a pool
    float half = 0;         // half its width
    float length = 0;       // down the picture. Of a pool half of that
    float slant = 0;        // pixels to the right for every one down
    float strength = 1;
};

Opening::Kind openings_on(int floor);  // the game's number, 0 to 13

// Those of a room, for a light that falls so far to the right and down for every pixel of height. In one that is higher than the picture there are
// several rows. `pool` and `panes` say how strong they are.
std::vector<Opening> openings_of(const Rectangle& room, Opening::Kind kind, float across, float down, float pool, float panes);

// How much of the main light arrives at a place, from 0 to 1, without the bars.
float light_through(const std::vector<Opening>& openings, float x, float y);

}  // namespace beyond
