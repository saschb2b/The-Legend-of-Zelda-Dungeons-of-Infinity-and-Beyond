// What the effects (effects.h) have seen happen in a room, for those who go on with it: the air carries it to all that hangs and burns there
// (draughts.h).
#pragma once

#include <cstdint>

#include "view/mood.h"

namespace beyond {

struct Happening {
    enum Kind : uint8_t {
        kBlast,    // of a bomb or something like it
        kFire,     // burns there: once for every picture of it
        kFrost,    // ice was there
        kPiece,    // of something that broke, lies there now
        kStubble,  // of a bush that somebody has cut down
        kPassing,  // somebody walks there: once for every picture of him
        kStroke,   // of a blade
        kSlam,     // of a door that falls shut
    };
    Kind kind = kBlast;
    bool low = false;                    // on the lower floor
    uint8_t what = 0;                    // of a piece: what it is
    float x = 0, y = 0, z = 0;           // in the room
    float size = 0;                      // so far it reaches. Of a piece half of its length
    float much = 1;                      // how strong it is, from 0 to 1. Of a fire how much it burns in this picture
    float across = 0, down = 0;          // the way it goes in a step, or how a piece lies
    Colour colour{0, 0, 0}, other{0, 0, 0};  // of a piece and of stubble
};

}  // namespace beyond
