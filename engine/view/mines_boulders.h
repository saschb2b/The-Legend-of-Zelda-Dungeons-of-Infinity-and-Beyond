// Boulders for all of the mines' rock that is over their rooms (mines_street.h), like those that the game draws on every wall there: a front that is almost flat, broken
// edges around it, light above and dark below, and the dark between them. They lie in rows, each over the joints of the row below.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <functional>

#include "view/street_timber.h"
#include "view/vector.h"

namespace beyond {

struct Boulders {
    // Where something on a cliff is along the street (StreetTimber): so far along that cliff, so far up, and so far before what is behind them
    using Place = std::function<Vector(double along, double up, double out)>;

    double left = 0, right = 0, low = 0, high = 0;  // what all of them cover
    double wide = 9.5, tall = 8.8;                  // and about how large each is
    double stands = 3;                              // so far it comes forward
    double laps = 0;                                // so far those at both ends may reach over what is beside them
    double dark = 1.2, light = 3.2;                 // the tones of the drawing for sides that look away from the light, and for those that look at it,
    double bright = 1;                              // and how much light there is
    int seed = 0;
    bool fine = true;                               // false: a stone has an edge along its middle, and no front with broken edges around it
    double cornered = 0;                            // so many of the edges at their sides have a corner
};
// What is behind all of them comes first. It ends before the corner with the number that this gives.
size_t lay_boulders(StreetTimber& timber, const Boulders& boulders, const Boulders::Place& place);

}  // namespace beyond
