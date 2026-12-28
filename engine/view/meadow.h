// The green fields: blades everywhere on grass, high where nobody walks and low in the open, and what else grows and lies among them:
// clover, flowers, ferns and mushrooms at the foot of trees, leaves that have fallen. On bare ground there are only a few of them, with dry
// grass, moss and small stones. planter.h plants them, and meadow_builder.h says where.
//
// Everything is made of cards, and a card's four corners all lie at its root: the shader (meadow_shaders.h) unfolds and bends them, and its
// pixels cut out what they show. Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/props.h"

namespace beyond {

struct MeadowCard {
    enum Kind : uint8_t { kBlades, kPetals, kClover, kFrond, kMushroom, kLying, kStump, kStraw };  // the last has the shape of the first
    enum Bloom { kEveryDay = 1, kPoppy, kCornflower, kPrimrose };  // what blooms, as the count of petals. The last three have their season (season_meadow.h)
    // What lies there, as the count of the card. The last two grow close to the ground: a few broad leaves around one point, and a mat of small round ones.
    enum Fallen { kLeaf = 1, kTwig, kGreenLeaf, kPetal, kPebble, kMoss, kRosette, kMat };
    static constexpr double kRosyPetal = 0.5, kGoldenPetal = 0.8;  // from this hue on. The others are violet
    enum Moss : uint8_t { kFresh, kDeep, kSlime, kDry, kSea, kPale };  // the hue of moss is one of them (Planter::add_moss)
    static constexpr int kMossTones = 6;
    enum Frond { kFern = 1, kIvy };  // the same of a frond. Ivy hangs down from its root
    enum Cap { kBrown = 1, kRosy, kOrange, kYellow, kTeal };  // the same of a mushroom. All but the brown ones of the forest shine a little
    Kind kind = kBlades;
    double x = 0, y = 0, z = 0;  // its root
    double wide = 1, high = 4;   // half its width, and how long it is. Of petals: how large they are, and how long their stem is
    double lean = 0;             // how far aside its tip is without wind
    int count = 1;               // blades side by side, up to 8
    double number = 0;           // from 0 to 1: decides about its shape, and when it moves
    double hue = 0.5;            // from 0 for a blue and dark green to 1 for a yellow and light one
    double light = 1;            // from above
    bool mirrored = false;       // close to puddles, which show it

    static constexpr double kBelow = 7;  // so far south of its root a stump is, so that whoever steps on it comes after it
    static constexpr double kAroundPebble = 1.35;  // times the stone: what its card has room for, with its shade
    static constexpr double kWidest = 7.8, kHighest = 15.8, kFarthest = 7.9;
    // Four of them. v is below 0, which nothing else that grows has: -1 - 2 * the picture that the lighter qualities show, and 1 less if it is mirrored.
    void add_to(std::vector<Corner>& corners) const;
};

struct Meadow {
    enum Layer { kOnLower, kOnUpper, kOnWalls, kLayers };
    static constexpr double kRow = 2;  // pixels from one row to the next
    // Scenery so far south of somebody's feet is still drawn behind them (each_from_the_back). What grows there is not.
    static constexpr double kInFront = 4;
    double top = 0;                    // where the first of them begins in the room
    int rows = 0;
    std::vector<Corner> corners;       // of all cards, from north to south in each layer
    std::vector<uint32_t> starts;      // the first card of every row of one layer after the other, and at last the end

    // The cards of a layer whose roots lie north of `to` but not of `from`, both in the room.
    Props::Range between(Layer layer, double from, double to) const;
    Props::Range in_row(Layer layer, int row) const;
};

}  // namespace beyond
