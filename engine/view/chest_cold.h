// The cold air that has lain in a large chest. While the lid goes up it wells over the rim on both sides of the lock, runs out over the floor (ground_fog.h) and dries up there
// some seconds after the lid is at rest. The lock stays free, and so does what rises out of the box. Its light is its own, cold and white: it stays in what lies on the floor.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/chest.h"
#include "view/stir.h"

namespace beyond {

constexpr int kColdEnds = 180;  // So many steps after the game has opened a chest no more of it comes.

// What comes so many steps after that, for one with its middle at x and its front on this row of the floor. `much` is 0 if nothing does: a small chest holds too little of it, and in
// a present nobody has it.
Pour cold_from(const ChestKind& kind, double since, float x, float front);

}  // namespace beyond
