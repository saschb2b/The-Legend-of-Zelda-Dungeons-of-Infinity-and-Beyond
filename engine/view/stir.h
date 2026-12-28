// What moves the air close to the ground for a moment: somebody who walks there, a blade, something that goes off or lands. Things and effects say
// it, and the fog that lies there answers (fog_flow.h). And what lets cold air out itself.
#pragma once

#include "view/mood.h"

namespace beyond {

struct Stir {
    enum Kind { kWalks, kCuts, kBlows };
    Kind kind = kWalks;
    float x = 0, y = 0;          // on the ground. Of a blade the middle of its arc
    float across = 0, down = 0;  // so far who walks has come in a step
    float near = 0, far = 6.5f;  // so far from its middle it begins, and there it ends
    float from = 0, to = 0;      // what a blade has swept in this step, in radians
    float strength = 1;          // how fast the air is then, in pixels for a step. Who walks takes it along
    int lasts = 1;               // steps
};

// Cold air that wells over an edge: the rim of a chest that opens, a sill, ice. It falls to the floor before that and runs on over it, around
// whoever stands there. For as long as it comes it is on the stage (stage.h) in every step, and a few seconds later the last of it is gone. A room that
// has no fog of its own has some only for so long.
struct Pour {
    float x = 0, y = 0;          // the place on the floor right below the middle of the edge
    float across = 0, down = 1;  // where it runs to, and how fast: pixels in a step
    float wide = 8;              // half of the edge,
    float high = 0;              // how far above the floor it is,
    float deep = 0;              // and so far behind it the cold air already lies at that height, as in a chest that is full of it
    float much = 1;              // how thick it comes, from 0 to 1. It begins and ends slowly if this does
    float spares = 0;            // so far to both sides of its middle none comes over the edge, because a lock is there,
    float clears = 0;            // and none lies so far behind that edge, while something rises out of there
    Colour light;                // that shines in it at the edge, more than there is in the room,
    float reach = 48;            // and up to there one sees that
    bool low = false;            // it is on the lower floor (cells.h), as in most rooms of the castle
};

}  // namespace beyond
