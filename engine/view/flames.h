// What the flame of each kind of fire looks like, as numbers for its shader (fire_shaders.h). Whoever has a new fire takes one of these, or gives it a
// line in `kLooks` (docs/VIEW.md, *Fire*).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/burning.h"

namespace beyond {

struct Flame {
    // As the shader takes them
    float shape[4];  // half as wide as it is high, how fine what streams through it is, how much that tears it, and how far apart its tongues are
    float bent[3];   // how far it is carried aside by what is large and what is small, and how far its tip leans to the right
    float flow[4];   // where the noise is now that streams up through it
    float tall;      // and how high it is, in pixels

    // `tall` is its height in calm air. `leans` is what the wind does to it, in parts of its height.
    static Flame of(Burning::Kind kind, int own, const Burning::Moment& now, float tall, float time, float leans = 0);
};

}  // namespace beyond
