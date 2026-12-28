// The water in the basement: it comes in through an arch of its upper storey (storey_basement.h) and runs in a thin film over the ledge and down every step of the wall
// below it. On each of them it breaks: it glitters there, and goes on a little to one side. In it are three threads in which drops hurry down, and where they land rings
// open in a shallow pool. Nothing falls freely and nothing splashes: it is only what has got in. It moves by itself (film_there in body_shaders.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/upper_storey.h"
#include "view/vector.h"

namespace beyond {

struct CellarWater {
    static constexpr Vector kStorm{0.17, 0.24, 0.36};       // the light that comes in with it (FROM_STORM in the shaders)
    static constexpr double kHalf = 6, kAside = 1.1;       // half as wide as the film, and so far it goes to one side or the other from step to step
    static constexpr double kPoolWide = 13, kPoolDeep = 6;  // and as the pool at its foot, along the wall and out of it

    // A place on its way, out of the face of the storey and over the crown of the wall below
    struct Step {
        double out, high;
    };
    // From the crown of the wall in the north down to the floor. Water does not run back below a ledge: there it falls to the next stone that stands out as far.
    static std::vector<Step> way_down(const StoreySite& site);

    // `sill`: where it comes over that. `open`: with the light of the storm behind it, or else only that of his lamp falls on it.
    static void add(const StoreySite& site, const UpperStorey::Run& run, double middle, const std::vector<Step>& sill, bool open, std::vector<Corner>& to);

    // The rain behind an opening of a wall in the north that is as wide as twice `half`, from `low` to `high` over the crown, before the light that stands in there. At its foot it is darker.
    static void rain(const StoreySite& site, const UpperStorey::Run& run, double middle, double half, double low, double high, double out, std::vector<Corner>& to);
};

}  // namespace beyond
