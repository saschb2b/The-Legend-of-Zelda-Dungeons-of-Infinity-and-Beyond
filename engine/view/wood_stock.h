// The wood of the forest's trees (wood.h). Every room has the same few of them, so each one is grown once and then kept. That takes longer than a picture,
// and whoever builds something in small steps grows it like that, too.
#pragma once

#include <memory>
#include <vector>

#include "view/plants.h"
#include "view/wood_maker.h"

namespace beyond {

class WoodStock {
public:
    static WoodStock& all();  // of this program

    // A little more of one variant. False when it is there. `is_rough`: in a few large quads and with nothing else on it, for what is made much thinner
    // on the title (grow_stem)
    bool grow(int variant, const PlantSight& sight, bool is_rough = false);
    // All of it, where the lower left corner of the tree's picture is at 0
    const std::vector<Corner>& wood(int variant, const PlantSight& sight, bool is_rough = false);
    // The same wood once more in a few large quads, for its shadow and for water that shows it (WoodKind::kPlain)
    const std::vector<Corner>& plain(int variant, const PlantSight& sight);
    // How high it is over a place on the ground, from the middle of the trunk (wood_over)
    double over(int variant, double x, double y);

private:
    struct Kept {
        std::unique_ptr<WoodMaker> maker;  // while it grows
        std::vector<Corner> corners, plain;
        std::vector<float> heights;  // over every pixel of the game around it, once somebody has asked
    };
    static std::vector<float> measured(const std::vector<Corner>& wood, double trunk);
    Kept& kept(int variant, const PlantSight& sight, bool is_rough = false) { return kept_[is_rough ? 3 : sight.around ? (sight.coarse ? 4 : 2) : sight.is_low()][variant % kTreeVariants]; }
    Kept kept_[5][kTreeVariants];
};

}  // namespace beyond
