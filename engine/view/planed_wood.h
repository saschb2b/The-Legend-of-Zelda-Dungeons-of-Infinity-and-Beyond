// The picture of wood that has been cut and planed. It has one line for every year, dark where the summer ended, that runs around knots, a few splits,
// and fine fibres. All that is made of wood in one colour shows it along its fibres (wood_grain.h).
//
// Plain data out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/soft_noise.h"

namespace beyond {

class PlanedWood {
public:
    static constexpr int kSide = 256;  // 4 for each pixel of the game. The lines run from left to right, and it goes on at the other side of every edge.
    static constexpr double kRings = 21.5;  // so many pixels of the game below its top the rings of a cut end begin, where the lines are clearest (body_shaders.h)
    PlanedWood();
    double at(int x, int y) const { return tone_[static_cast<size_t>(y * kSide + x)]; }  // how much lighter it is than on the whole, below 0 for darker

private:
    struct Knot;
    void add_split(int number);
    std::vector<double> tone_;
};

}  // namespace beyond
