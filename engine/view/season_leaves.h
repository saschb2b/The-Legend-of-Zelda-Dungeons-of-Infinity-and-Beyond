// What a season (season.h) makes of all that has leaves. In spring many of them are blossoms, white or rose, between young ones of a lighter green. In autumn every plant turns in colours of
// its own, from gold to deep red, each leaf by itself, and some plants are half bare. Their shapes stay, so that one knows each of them again (clipped.h, lobed.h, hedges.h).
//
// Which colour a leaf has is a row of kPlantPalette. In a season some of these rows are others: in autumn those of blossoms that nobody sees then, and that of the old trees of the
// forest, which are golden around the village.
#pragma once

#include "view/mood.h"
#include "view/plants.h"
#include "view/season.h"

namespace beyond {

// What the rows are in autumn. The last one has not turned yet.
constexpr PlantColours kGoldLeaves = kTreeColours, kOrangeLeaves = kWhiteColours, kRedLeaves = kVineColours, kCopperLeaves = kHedgeColours, kLateLeaves = kNeedleColours;

// What hangs where a leaf would
struct SeasonLeaf {
    enum What : uint8_t { kGreen, kBlossom, kGone };
    What what = kGreen;
    PlantColours colours = kTreeColours;
};

// The crown of a tree or a bush. `variant` is which one of its kind it is, so that those beside each other differ.
class SeasonCrown {
public:
    SeasonCrown(const Tree& tree, int variant);
    // `early` is from 0 to 1, higher for what turns before others, and `chance` a number of the leaf's own.
    SeasonLeaf leaf(double early, double chance) const;
    double bare() const { return bare_; }          // so many of its leaves have fallen, from 0 to 1,
    double blossoms() const { return blossoms_; }  // and so many of them are blossoms
    // The colours of most of its leaves, for those that lie below it
    PlantColours most() const { return first_; }

private:
    const Tree& tree_;
    PlantColours first_, second_, third_;
    double of_first_ = 1, of_second_ = 0;  // so many leaves have these, and the others the third one
    double green_ = 0;                     // so many of them have not turned
    double blossoms_ = 0, white_ = 0;      // so many are blossoms, and so many of those white
    double bare_ = 0;
};

// Which one of its kind a tree is whose picture begins at this place of a room, so that no two beside each other are the same
int season_variant(double x, double y);

// A hedge and a roof of leaves change from place to place. `patch` is from 0 to 1: how far everything around that place is ahead of the rest.
double season_patch_at(double x, double y);
SeasonLeaf leaf_of_hedge(const Season& season, bool roof, double patch, double chance);
int count_hedge_blossoms(const Season& season, double patch, double chance);  // on a tile of one, in spring

// How much of all that grows there has turned, from 0 to 1, and how open the blossoms of spring are
double turned_by(const Season& season);
double open_by(const Season& season);

// One that has fallen, without any light on it: `own` tells it from others, from 0 to 1. What lies there for a while gets brown and dark, and is not `fresh` any more.
Colour fallen_tone(PlantColours colours, const Season& season, double own, bool fresh = false);
// What the shader of the relief has to know of the turf on the cliffs (Roofs::place_of): 3 in autumn, 4 in spring, and in the part behind the point how far its colour has come. 0: that
// of every day
float turf_in(const Season& season);

// Four numbers for each colour of all rows
void colour_season(const Season& season, float* colours);

}  // namespace beyond
