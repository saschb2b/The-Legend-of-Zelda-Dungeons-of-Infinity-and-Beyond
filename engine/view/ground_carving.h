// The carved pavement of the catacombs. The game draws it with three greens in a pattern of 16 x 16 pixels that repeats: plates with eight sides, every
// other row of them shifted by half, and in each one ribs between three sunken fields. Here these are cut with a chisel, at the places where they are drawn.
#pragma once

#include <vector>

#include "view/ground.h"
#include "view/ground_paint.h"
#include "view/ground_styles.h"

namespace beyond {

class GroundCarving {
public:
    struct Cut {
        float in = 0;     // so many pixels inside of a sunken field, or below 0 how far beside the next one,
        float below = 0;  // how far below the upper edge of that,
        float joint = 0;  // and how far from the middle of the next joint
        int right = 0, down = 0;  // so many pixels from there to the middle of its plate
    };
    // Each plate is a stone of its own: how many times its colour is what is drawn, and how it leans.
    struct Plate {
        Paint kin{1, 1, 1};
        float across = 0, down = 0;
    };
    // `fine` texels lie side by side in a pixel.
    GroundCarving(const GroundPlan& ground, const GroundStyle& style, int phase, int fine);

    void prepare(int row);  // has to be done for every row of pixels before one asks for it. Costs something only for the first sixteen
    const Cut& at(const GroundPlace& here) const { return cuts_[static_cast<size_t>(((here.row + down_) % kSide * fine_ + here.below) * kSide * fine_ + (here.column + right_) % kSide * fine_ + here.right)]; }

    const Plate& plate_of(const GroundPlace& here, const Cut& cut) const { return plates_[plate_at(here.column + cut.right, here.row + cut.down)]; }

private:
    static constexpr int kSide = 16;
    size_t plate_at(int column, int row) const { return static_cast<size_t>((row + kSide) / (kSide / 2) * across_ + (column + kSide) / kSide); }
    const int fine_, right_, down_, across_;
    std::vector<Cut> cuts_;
    std::vector<Plate> plates_;
    bool is_ready_[kSide] = {};
};

}  // namespace beyond
