// Snow on bodies (snow.h): whatever is level enough gets a cushion, however it has been built. Seen from straight above, one finds for every pixel what
// lies there on top, and where that goes on without a step. On each such place snow lies as it does: round at the edges, and higher where it has room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <functional>
#include <vector>

#include "draw/graphics.h"
#include "view/vector.h"

namespace beyond {

struct SnowCap {
    double thick = 1.7, round = 2.4;  // at most, and so far from its edge, in pixels
    double cell = 1;                  // how fine it is made,
    double joins = 1;                 // and about so many cells beside each other are one face in the end: more than 1 in the lighter qualities
    double level = 0.74;              // where a surface faces up less than that, all of it slides off
    double steep = 1.15;              // how much it may rise from one pixel to the next. More than that is a step, and what lies there is another cushion
    double broad = 0;                 // so far around a place its unevenness does not show through
    double hides = 0.7;               // so much of its thickness may something small reach up into it and is not seen
    double waves = 0.2, wide = 7;     // how much thicker and thinner the wind has made it here and there, and how wide those places are
    std::function<double(const Vector&)> much;  // how much stays at a place, from 0 to 1. Empty: all of it
};
// Four corners for each face, as a Modeller puts them. Each cushion comes right after the last face that it lies on, so whatever hides that hides it too.
// What moves in the wind (Modeller::moving) keeps its snow, and nothing from what is below it, but for the wheel, which has none.
void cover_with_snow(std::vector<Corner>& corners, const SnowCap& cap);

}  // namespace beyond
