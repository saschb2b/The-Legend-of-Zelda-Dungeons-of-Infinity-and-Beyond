// Thin seams in the rock, and the light that reaches the rock along them.
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/fangs.h"

namespace beyond {

// A piece of one, in the ways of its wall (StoreyMason)
struct Vein {
    static constexpr double kReach = 16;    // of its light: beside the broken lip
    struct End {
        Vector at;
        double wide = 0;  // It runs out thin.
        double hot = 0;   // how bright it is there itself, from 0 to 1
    };
    End from, to;
    static bool is_hot(const StoreySite& site);  // Red ground lights them more strongly.
};
// Of one wall, or some of these
struct Veins {
    struct Stretch {
        Vector from, to;
    };
    std::vector<Vein> pieces;
    std::vector<Stretch> light;  // the length of each seam, from end to end
};
Veins lay_veins(const StoreySite& site, const UpperStorey::Run& run);
// How much of their light gets to a place that faces this way, from 0 to 1
double near_veins(const std::vector<Veins::Stretch>& light, const Vector& at, const Vector& facing);

}  // namespace beyond
