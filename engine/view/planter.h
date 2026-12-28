// Plants what grows on the ground, one thing after the other in any order, and makes a meadow of it (meadow.h).
#pragma once

#include <vector>

#include "view/ground_form.h"
#include "view/meadow.h"
#include "view/season.h"
#include "view/soft_noise.h"

namespace beyond {

class Planter {
public:
    // For a room that begins at this row and is so high. Where it `snows` only what is high enough looks out: dry blades, and large stones.
    Planter(double top, double height, bool snows = false, const Season& season = {});

    // From now on things are planted in this layer, on ground of this height. `mirrored` says that puddles are close by.
    void go_to(Meadow::Layer layer, double z, bool mirrored = false);
    // On the upper floor of a room that begins there the ground lies like this. It has to stay.
    void set_land(const GroundForm::Land& land, double left) {
        land_ = &land;
        left_ = left;
    }
    void set_hue(double hue) { hue_ = hue; }  // of green grass, from 0 for a cool one to 1 for a warm one

    enum Grass { kGreen, kStraw };
    // Short blades side by side, of which a lawn is made.
    void add_blades(double x, double y, double high, double light = 1);
    void add_blade(double x, double y, double high, double lean, double wide, Grass grass = kGreen, double light = 1);
    void add_tuft(double x, double y, double wide, int count, double high, Grass grass = kGreen);  // from one root, the longest in the middle
    void add_sprout(double x, double y, int count, double high, Grass grass = kGreen);  // the same for an eye close to it: thin blades, each bent its own way
    void add_flower(double x, double y, double high, double kind, double wide = 3);           // white, pink or blue, from 0 to 1
    void add_bloom(double x, double y, double high, MeadowCard::Bloom bloom, double wide);
    void add_clover(double x, double y);
    void add_fern(double x, double y, double size);
    void add_mushroom(double x, double y);
    void add_mushroom(double x, double y, double wide, double high, MeadowCard::Cap cap, double light = 1);
    void add_fallen(double x, double y, bool only_leaves = false);  // a leaf or a twig
    void add_leaf(double x, double y, double hue);  // a dry one, from 0 for a brown one over a golden one to 1 for one that is still green
    enum Petal { kViolet, kRosy, kGolden };
    void add_petal(double x, double y, double wide, Petal kind);
    // A stone that lies there, half so wide. The brown ones are of the ground, the grey ones of the cliffs, the others of what people have built.
    enum Tone { kOchre, kGrey, kMint, kSlate };
    static constexpr int kTones = 4;
    void add_pebble(double x, double y, double wide, Tone tone);
    void add_moss(double x, double y, double wide, MeadowCard::Moss tone);  // a cushion
    // Of a bush: the leaves that lie around it, or petals, and unless a low camera would see it as a post, the stump itself.
    void add_stump(double x, double y, bool petals, bool has_wood);
    void add(MeadowCard card);

    // For an eye close to the ground whatever has been planted in this layer until now stands on what lies there. The room begins at `left`. These pebbles have a body
    // there, and their pictures stay below it for an eye far away.
    std::vector<GroundForm::Pebble> pebbles(Meadow::Layer layer, double left) const;
    void raise(Meadow::Layer layer, const GroundForm::Near& near, double left);

    Meadow take();

private:
    double hue_at(double x, double y) const;
    static bool looks_out(const MeadowCard& card);  // of the snow
    static bool has_body(const MeadowCard& card);   // for an eye close to it

    const SoftNoise broad_;
    const double top_;
    const int rows_;
    const bool snows_;
    const Season season_;
    struct Placed {
        int slot;  // the row, counted through all layers
        MeadowCard card;
    };
    std::vector<Placed> cards_;
    Meadow::Layer layer_ = Meadow::kOnUpper;
    double z_ = 0, left_ = 0;
    const GroundForm::Land* land_ = nullptr;
    bool mirrored_ = false;
    double hue_ = 0.5;
};

}  // namespace beyond
