// What was in a chest comes out of it. The game shows that over the chest as soon as it is open, and lets it rise there for 32 steps. Here the lid takes its time
// (chest_motion.h), and nothing can stand before it that is still below it. So until the lid has gone by, the find is in the box, behind the front of that. Then it rises
// faster than in the game, is soon where the game has it, and at the top in the same step.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/chest.h"
#include "view/things.h"

namespace beyond {

struct ChestFind {
    double risen = 0;        // how far it is on its way from the bottom of the box, 0, to where the game has it, 1
    bool is_hidden = false;  // Nobody sees into the chest yet.
    bool is_below = false;   // One does, and the lid is still over it.
};
// So many steps after the game has opened a chest (Stand::opened)
ChestFind find_in(const ChestKind& kind, double since);

// Puts what rises (Stand::rises) into the chest that it comes from: at first so low that the shut lid hides all of it, however tall it is. Today's camera sees no depths, so
// it gets its place between the box and the lid, which stand there as two things for that time, and before both when the lid has gone by. Whoever stands before the chest stands
// before the find, too, until that is up. An eye that goes around sees where it stands: in the game that is before a small chest and behind the front of a large one. So there it
// rises in the middle of both, from below the hollow lid to just over the rim, where one sees it as high as in the game. It is as wide as it is drawn from all sides, so where
// it would look out of the ends or the front of the box it is cut off (Stand::room).
void raise_finds(std::vector<Stand>& stands, const TiltedCamera& camera);

}  // namespace beyond
