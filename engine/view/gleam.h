// A lamp that something polished mirrors into the eye. Where the game draws a cross on a thing that shines, its artists had no other way to paint a light
// that is brighter than white. So that spark is no star that hovers there: it is born where the thing shows a lamp. First that light swells, then
// four fine rays run out of it, each of which ends in nothing, and it is gone (particle_shaders.h draws it).
//
// Plain numbers, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "view/figure_light.h"

namespace beyond {

struct Gleam {
    using Way = FigureLight::Way;
    // Where on something round, seen by the eye, one sees a light that comes from there: at the place that faces half way between that and the eye.
    // What stands far behind it shines at its rim. The shaders of bodies find the same place for each of their lamps.
    static Way mirrored(const Way& lamp);
    static constexpr Way kDrawn{-0.25f, -0.32f, 0.914f};  // Without a lamp near it, it is where the game draws it.

    static constexpr int kLasts = 16;  // steps
    static float bright(float part);   // after this part of its time,
    static float rays(float part);     // and how much of their length its rays have then

    // The game lets a thing flash again and again, always alike. Here a large one comes, then one or two small ones, and then it rests for a while.
    struct Beat {
        float size = 0;  // the part of the largest. 0: none
        float turn = 0;  // radians
    };
    static Beat beat(int64_t number, int whose);
};

}  // namespace beyond
