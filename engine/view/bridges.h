// The wooden bridges over the river of the village, and the stakes that hold its banks. The game's tiles say where they are, and all else is
// built here: worn boards, rails between posts, stakes of which no two are as high.
#pragma once

#include <vector>

#include "view/prop_builder.h"
#include "view/props.h"

namespace beyond {

struct Bridge {
    int left = 0, top = 0, columns = 0, rows = 0;  // of its picture, in tiles
    bool along = false;                            // it goes from north to south
    bool begins = false, ends = false;             // it does so in this room, and not beyond its edge
};
// Those on one of the two floors.
std::vector<Bridge> find_bridges(const Props& props, int plane);

// Builds all of that, and says in `props` which tiles are theirs.
void build_bridges(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
