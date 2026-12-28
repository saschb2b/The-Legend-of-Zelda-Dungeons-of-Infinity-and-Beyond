// The cone of sand on which a thread lands (threads.h). It lies at the foot of a wall, as steep as dry sand can be, and leans against the stones: so it is closed, and
// there is nothing of it inside them. Below a wide fall it has a ridge instead of a tip.
#pragma once

#include "view/modeller.h"

namespace beyond {

struct SandCone {
    static constexpr double kSteep = 0.65;  // 33 degrees
    static constexpr double kOut = 2;
    double x = 0, out = kOut;   // its tip in the model's space: along the wall, and so far before the foot of that, which lies at y 0
    double high = 8;
    double half = 0;            // of its ridge
    double lean = 0;            // how much further back the wall is with every pixel of height
    int seed = 0;

    double wide() const { return high / kSteep; }  // from its tip to its foot
    // A place on it. `around` goes from its back over the west, its front and the east to its back again, and `down` from its tip to its foot, both from 0 to 1. Further
    // down than 1 is the floor around it.
    Vector at(double around, double down) const;
    void add_to(Modeller& to, const Modeller::Paint& paint) const;
};

}  // namespace beyond
