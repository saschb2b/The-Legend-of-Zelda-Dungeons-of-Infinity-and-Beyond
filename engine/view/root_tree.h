// A tree of the wood that has taken a ruin back. It stands behind the crown of a wall, on a level with that. Its trunk is a bundle of the roots that leave it at its
// foot. Some of them are soon gone in the soil, others run along the crown, go over the edge and down into the curtains of roots (wall_roots.h) that hang on that
// wall, and one may hold the last stone at a breach.
//
// Like the curtains they are a net of roots (root_net.h), but its ground has folds: down the wall, over the edge of that, back along its crown and up to where the
// trunk stands. One looks at a wall in the north from before it, and there the trunk turns its front to the room. At the sides it does so to the south.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/wall_frame.h"

namespace beyond {

struct RootTree {
    // One that it goes down into: where that begins along the wall, and whether it is the other one (RootLook)
    struct Curtain {
        double along;
        bool turned;
    };
    // A piece of the wall with something on it, like a lamp, a crack or a door. No root hangs over the edge there.
    struct Kept {
        double from, to;
    };
    double trunk = 0;               // the middle of its foot along the wall. All of these are pixels of the frame
    std::vector<Curtain> curtains;  // the nearest one first
    double holds = 0;               // where the last stone at a breach is that it holds, as seen from its foot. 0: none
    double high = 46;               // so much of its trunk there is over the crown
    int seed = 0;
    bool fine = true;
    std::vector<Kept> kept;
};
// Four corners for each face, in the order of solids.h, and the faces in that in which they have to be drawn: after the curtains, and before whatever stands on
// the crown in front of it. `frame` lies on the wall like that of a curtain, only wider. The colour is that of the first curtain. Beside those nothing of it hangs
// lower than `kRootTreeHangs` rows.
constexpr double kRootTreeHangs = 8;
void add_root_tree(const WallFrame& frame, const RootTree& tree, std::vector<Corner>& to);

// One root on a wall under a roof: it comes out of one joint and goes back into another. Its two places are along the wall and down it.
struct JointRoot {
    double along, down, to_along, to_down;
    int seed = 0;
    bool fine = true;
};
void add_joint_root(const WallFrame& frame, const JointRoot& root, std::vector<Corner>& to);

}  // namespace beyond
