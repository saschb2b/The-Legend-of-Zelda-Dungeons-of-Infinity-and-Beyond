// Blood and bones, which the game draws on floors with pixels and black lines. Here they lie on the ground: blood runs into its joints, and a skull
// has a round outline and its shade around it.
#pragma once

#include <cstdint>
#include <vector>

#include "view/ground.h"
#include "view/ground_paint.h"

namespace beyond {

class GroundRemains {
public:
    GroundRemains(const GroundPlan& ground, int fine);  // `ground` has to stay. So many texels lie side by side in a pixel.
    bool is_near(int column, int row) const { return !tiles_.empty() && tiles_[static_cast<size_t>(row / 8 * ground_.columns + column / 8)]; }  // whether something lies near a pixel
    void lay(const GroundPlace& here, GroundTexel& texel) const;  // over what is there

private:
    static constexpr int kReach = 2, kRow = 2 * kReach + 1;
    const GroundPlan& ground_;
    float close_[4][kRow], broad_[4][kRow];  // how much each pixel around has to say for every texel of one, about a bone and about blood
    std::vector<uint8_t> tiles_;             // whether something lies on a tile or beside it. Empty: nowhere
};

}  // namespace beyond
