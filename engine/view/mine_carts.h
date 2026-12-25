// The carts of the mine: a tub of riveted iron on four wheels, heaped full of the crystals that grow in the rock there (crystals.h).
#pragma once

#include "view/shape_maker.h"
#include "view/thing_shapes.h"

namespace beyond {

// What one of them looks like. A form has room for one number, which is that of a frame, so all of this goes into that.
struct MineCart {
    static constexpr int kLoads = 11, kSteps = 4;  // of the game's pictures of what it carries, and of its wheels
    int load = 0, step = 0;
    bool reversed = false;  // it rolls to the left or to the front, and the game shows it the other way round

    // It shakes a little while it rolls: in the middle two of these steps it has sunk.
    bool has_sunk() const { return step == 1 || step == 2; }
    int number() const { return load + kSteps * kLoads * reversed + kLoads * step; }
    static MineCart of(int number) { return {number % kLoads, number / kLoads % kSteps, number >= kLoads * kSteps}; }
};

constexpr bool is_mine_cart(ThingShape shape) { return shape == ThingShape::kCartAlong || shape == ThingShape::kCartAcross; }
void add_mine_cart(ThingShape shape, const SolidPlace& place, const MineCart& cart, bool fine, ShapeFaces& to);

}  // namespace beyond
