// The castle without an end, which rises behind the wall of the title's place: terraces one above the other with halls and towers, and
// behind them more and more towers, each layer higher than the one before it, up into the clouds. Nobody gets there from the wall.
//
// It has a room of its own: 0, 0, 0 is the court behind the wall, x goes to the east, y to the south and z up.
#pragma once

#include "view/far_builder.h"

namespace beyond {

struct EndlessCastle {
    // Where that lies in the room of the game, and how large one of its pixels is there.
    static constexpr double kX = 930, kY = 330, kZ = -10, kSize = 0.45;
    // From here on to the north there are the layers of towers one behind the other. Clouds hang between them.
    static constexpr double kSecond = -440, kThird = -760, kFourth = -1700, kFifth = -3600;

    static void build(FarBuilder& builder);
};

}  // namespace beyond
