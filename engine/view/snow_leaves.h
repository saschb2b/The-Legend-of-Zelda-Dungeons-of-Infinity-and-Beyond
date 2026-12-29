// Snow on what grows (snow.h). It lies on top of a crown, down to a ragged line, and what is below that keeps its leaves. It is made of round clumps as large
// as a leaf or two, which lie over each other like one soft cushion and move with the plant.
#pragma once

#include "view/leaves.h"
#include "view/plants.h"
#include "view/vector.h"

namespace beyond {

struct SnowyDome {
    PlantCorner like;               // what everything on it shares
    Vector middle;                  // of its foot
    double radius = 0, rise = 0;
    double ends = 0.76;             // Snow lies where its skin faces up more than that, as if it were a half of a ball.
    double nearer = 0;              // moves it to the front in the order (Leaves)
    int seed = 0;
    static constexpr double kEdge = 0.14;
    double line_at(double turn) const;  // where it ends on this side, in the same measure as `ends`
};
// For the eye behind the player. The edge sinks into the plant, and the centre stands this far above it.
void add_snow_cap(Leaves& leaves, const SnowyDome& dome, double thick);
void add_snow(Leaves& leaves, const SnowyDome& dome);

}  // namespace beyond
