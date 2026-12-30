// Which quads of the scenery of a room (props.h) belong to one whole thing: a table with all that stands on it, a tree, the frame of a door. An eye that goes
// around the player makes what stands between them thin, and always all of it (thinning.h). Nobody else needs them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/props.h"

namespace beyond {

// Some quads that are drawn together, and the box around them
struct WholePart {
    Props::Quads quads;
    Rectangle place;
    float low = 0, high = 0;
    bool is_body = false;  // of its own, not only a few faces of a tile
    int own = -1;          // Its builder knows to which one it belongs: a house, a hedge up to its next corner, a tree or a bridge. Below 0: it does not
    bool is_deck = false, stays = false, is_barrier = false;  // see Props::Whole
    int house = -1;        // of Props::houses
    float leaves = 0;      // see Props::Whole
    bool hangs = false;    // on the wall of a house. That one stays, so it never goes with what stands before it
    Props::Quads shades{};  // what lies on it, if there is any
};

// Bodies that touch each other are one thing, unless that would be too long, as a fence is. That one, and what is made of single tiles, is put together from
// blocks of two by two tiles.
void find_wholes(const std::vector<WholePart>& parts, Props& to);

}  // namespace beyond
