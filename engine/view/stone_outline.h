// Where the edge of a stone is that one sees from close by (ground_bodies.h): where it is painted, or where something flat lies on it. Whoever has laid that there has cut
// the stones beside it. One stone after the other.
#pragma once

#include <vector>

#include "view/footing.h"
#include "view/grit.h"
#include "view/ground_cast.h"
#include "view/ground_slabs.h"
#include "view/height_map.h"

namespace beyond {

class StoneOutline {
public:
    static constexpr int kHigh = 2 * HeightMap::kSteps;  // What is no higher than this lies on the floor, and everything else stands there.

    // These have to stay as long as it does. `full` is for the better qualities.
    StoneOutline(const Grit& grit, const HeightMap& stands, const Footing& footing, bool full) : grit_(grit), stands_(stands), footing_(footing), full_(full) {}

    // How high whatever stands or lies there rises, with the bits of a height map. 0 outside
    int rise_at(int x, int y) const;
    // The middle of what one sees of this stone. False if something flat lies on nearly all of it
    bool begin(const Slab& slab, float& x, float& y);
    // How far its edge is from there in each of these directions
    void find(const GroundCast::Stone& stone, const GroundCast::Rings& ways, float* far) const;

private:
    bool is_low_at(float x, float y) const;

    const Grit& grit_;
    const HeightMap& stands_;
    const Footing& footing_;
    const bool full_;
    const Slab* slab_ = nullptr;
    std::vector<Rectangle> beside_;  // what lies flat where it is and around it
};

}  // namespace beyond
