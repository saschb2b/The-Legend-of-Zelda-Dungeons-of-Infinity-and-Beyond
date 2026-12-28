// The curtains of roots in the sewers and the ruins. The game draws them as a mat that covers a piece of wall, and maybe a door. Here
// strands wind down the wall, one over the other. Once cut, their stumps are left, and the rest lies at the foot of the wall.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/root_fires.h"
#include "view/wall_frame.h"

namespace beyond {

// How they fall when a blade goes through them: from one side to the other the lower part of each drops, crumples on the floor and slides to where it
// lies from then on. The stumps lose its weight and swing once.
struct RootFall {
    static constexpr int kSteps = 14;  // then nothing moves any more
    int step = kSteps;                 // so many after the one in which the game cuts them
    bool to_right = false;             // the way of the blade along the wall
};

struct RootLook {
    bool cut;
    bool turned;  // the same the other way round, so that two beside each other differ
    double out;   // so much further in front of the wall, in pixels
    bool fine;    // with grooves in their bark, and thin ones between them
    RootFall fall = {};
    RootFires fires = {};
};
// Four corners for each face, in the order of solids.h, and the faces in that in which they have to be drawn. The colours are those of the
// game's picture, which is 32 pixels wide and high.
void add_roots(const WallFrame& frame, const RootLook& look, std::vector<Corner>& to);

}  // namespace beyond
