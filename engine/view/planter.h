// Plants what grows on the ground, one thing after the other in any order, and makes a meadow of it (meadow.h).
#pragma once

#include <vector>

#include "view/meadow.h"
#include "view/soft_noise.h"

namespace beyond {

class Planter {
public:
    // For a room that begins at this row and is so high.
    Planter(double top, double height);

    // From now on things are planted in this layer, on ground of this height. `mirrored` says that puddles are close by.
    void go_to(Meadow::Layer layer, double z, bool mirrored = false);

    // Short blades side by side, of which a lawn is made.
    void add_blades(double x, double y, double high, double light = 1);
    void add_blade(double x, double y, double high, double lean, double wide);
    void add_tuft(double x, double y, double wide, int count, double high);  // from one root, the longest in the middle
    void add_flower(double x, double y, double high, double kind);           // white, pink or blue, from 0 to 1
    void add_clover(double x, double y);
    void add_fern(double x, double y, double size);
    void add_mushroom(double x, double y);
    void add_fallen(double x, double y);  // a leaf or a twig
    void add(MeadowCard card);

    Meadow take();

private:
    double hue_at(double x, double y) const;

    const SoftNoise broad_;
    const double top_;
    const int rows_;
    struct Placed {
        int slot;  // the row, counted through all layers
        MeadowCard card;
    };
    std::vector<Placed> cards_;
    Meadow::Layer layer_ = Meadow::kOnUpper;
    double z_ = 0;
    bool mirrored_ = false;
};

}  // namespace beyond
