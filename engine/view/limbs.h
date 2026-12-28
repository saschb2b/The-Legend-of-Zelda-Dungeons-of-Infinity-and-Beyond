// Round wood along a smooth line (wood.h): the boughs of a crown, a trunk that has no ribs, dead twigs, and what has fallen. What a whole tree of the forest stands on
// is grown by wood_maker.h.
#pragma once

#include <cstddef>
#include <vector>

#include "view/vector.h"
#include "view/wood.h"

namespace beyond {

struct Limb {
    struct Bend {
        Vector at;
        double thick, light = 1;
    };
    std::vector<Bend> bends;
    BarkSort bark = BarkSort::kFurrowed;
    WoodKind kind = WoodKind::kBark;
    double moss = 0;                  // on its upper side
    double around = 12, along = 8;    // where on the picture of the bark it begins
    int sides = 6, steps = 3;         // around it, and between two bends
    bool is_aloft = false;            // see WoodCorner
    bool is_on_ground = false;        // Soil creeps up on it.
};
struct LimbQuad {
    WoodCorner corners[4];
    Vector facing, middle;            // The first one is not of any length.
    double thick;
    size_t step;                      // so many of them lie between it and the beginning
};
std::vector<LimbQuad> grow_limb(const Limb& limb);
void add_limb(const Limb& limb, std::vector<Corner>& to);  // all of it, for an eye that goes around

}  // namespace beyond
