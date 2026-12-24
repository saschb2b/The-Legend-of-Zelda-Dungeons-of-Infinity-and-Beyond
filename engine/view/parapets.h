// The low walls that divide some rooms, as bodies: stones below a coping, between pillars that carry a ball, a stud or a pyramid.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct Parapet {
    enum Form : uint8_t { kRest, kAcross, kAlong, kPillar };  // a part of one of the others, from west to east, from north to south
    int kind = 0;  // of dungeon
    Form form = kRest;
    int tiles = 1;  // as long as so many of them
    int seed = 0;   // no two of its stones are the same
};
// What it covers of the floor, from the upper left corner of the drawing of its first tile, and how high it is.
struct ParapetFoot {
    double left, top, right, bottom, high;
};
ParapetFoot parapet_foot(const Parapet& parapet);

// In the space of its first tile on the floor (models.h), whose drawing has its colours.
void build_parapet(Modeller& to, const Parapet& parapet);

}  // namespace beyond
