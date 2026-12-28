// The pictures of blades, flowers and whatever else a meadow is made of, for the lighter qualities. Their graphics processors cannot work out
// for every pixel which blades a card has there. So one card of every kind is drawn once, beside the pictures of trees (plant_page.h), and
// each card of a meadow shows the one that is most like it.
#pragma once

#include "view/meadow.h"

namespace beyond {

struct MeadowPictures {
    static constexpr int kFlowers = 3, kWet = 59;                  // from there on lie flowers in the rain, and before them the same in the sun
    static constexpr int kCount = kWet + 2 * kFlowers;             // The last ones are those of a season.
    static constexpr int kWidth = 12, kHeight = 9, kInRow = 36;    // the place of each, in pixels of the game, and how many are side by side
    static constexpr double kBeside = 0.5;                         // is empty on each side of it, so that none reaches into the next one
    static constexpr double kHue = 0.5;                            // of all grass there. The shader gives every card its own (kPlantNetVertex)

    static int find(const MeadowCard& card);  // the one to be shown
    static MeadowCard card(int number);       // and what is drawn there, with its root at 0
};

}  // namespace beyond
