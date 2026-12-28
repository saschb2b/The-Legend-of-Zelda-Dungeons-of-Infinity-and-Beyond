// What has gathered on a floor where nobody walks: straw in the corners of a cell, leaves and chips of stone in a ruin, bones that look out of the
// dust, shells. Each piece lies whole and flat on the ground, and is as quiet as that, so nobody takes it for something to pick up. So rubble has the
// colour of the stone it lies on, and there is none near anything that one has to see: a hole, spikes, a switch, a door, the place before a chest.
#pragma once

#include <vector>

#include "view/ground.h"
#include "view/ground_paint.h"
#include "view/ground_use.h"

namespace beyond {

// It runs along a line that may bend a little.
struct GroundPiece {
    GroundStyle::What what = GroundStyle::kBare;
    float x = 0, y = 0;                  // its middle, in pixels of the room
    float across = 1, down = 0;          // the way it runs, of length 1,
    float half = 1, wide = 1, bend = 0;  // half of its length and of its width there, and how far aside its middle lies
    float left = 0, top = 0, right = 0, bottom = 0;
    Paint colour;
};
std::vector<GroundPiece> scatter(const GroundPlan& ground, const GroundUse& use);

// What a texel shows of one. `in` goes from 1 in its middle to 0 at its edge, and below that it is outside. There its shadow falls.
struct GroundTouch {
    float in = -1;
    float along = 0, aside = 0;          // from -1 to 1
};
GroundTouch touch(const GroundPiece& piece, float x, float y);
void lay_piece(const GroundPiece& piece, const GroundTouch& at, const GroundPlace& here, GroundTexel& texel);

}  // namespace beyond
