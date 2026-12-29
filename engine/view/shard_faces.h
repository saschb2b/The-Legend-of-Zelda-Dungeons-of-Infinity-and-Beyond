// What one sees of the pieces of something (shards.h): their faces that turn to the eye, in order from the back to the front, and the soft dark on the floor below them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/shards.h"

namespace beyond {

// How all pieces of one thing look
struct ShardLook {
    int matter = 0;             // and its flags, as the colour of a corner has them (solids.h)
    bool is_painted = false;    // Its corners are those of painted_shaders.h instead.
    float u = 0;                // where in its texture the picture begins
    double open = 1;            // So much light falls into it. 0: it is still as dark inside as when it was whole.
    double light = 1;           // What lies has dust on it, and does not catch the eye like something that one can take.
};

// Those of one piece in the air, seen at this place. The eye is there, seen from the room.
void add_flying(const Shard& body, const FlyingShard::Place& place, const ShardLook& look, const Vector& eye, std::vector<Corner>& to);
// Those of one that lies still, for every eye that is above the floor. One behind the player is low (AllAround), so for that nothing is left out but what lies on
// the floor.
void add_lying(const FlyingShard& piece, const ShardLook& look, std::vector<Corner>& to);

// The soft dark below it: its middle on the floor, half of its size, and how dark it is, up to 1. It gets wider and fainter the higher the piece is.
struct ShardShade {
    double x = 0, y = 0, wide = 0, deep = 0, dark = 0;
};
ShardShade shade_of(const FlyingShard& piece, const FlyingShard::Place& place);

}  // namespace beyond
