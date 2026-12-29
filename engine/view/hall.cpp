#include "view/hall.h"

#include <iterator>

// The numbers of the floors stand between them, here and in the table, so that two who add theirs at the same time do not touch each other's lines.
// 1
#include "view/storey_castle.h"
// 2
#include "view/storey_basement.h"
// 3
#include "view/storey_prison.h"
// 4
#include "view/storey_catacombs.h"
// 5
#include "view/storey_sewers.h"
// 6
// 7
#include "view/storey_dunes.h"
// 8
#include "view/storey_ruins.h"
// 9
#include "view/storey_temple.h"
// 10
#include "view/storey_mines.h"
// 11
#include "view/storey_rock.h"
// 12
#include "view/storey_fortress.h"
// 13
// Of whatever floor they are, all houses have the same.
#include "view/storey_house.h"
// But one
#include "view/storey_arcade.h"

namespace beyond {

namespace {

const Hall& none() {
    static constexpr Hall kNone;
    return kNone;
}

constexpr const Hall& (*kHalls[])() = {
    // 0, the forest
    none,
    // 1, the castle
    hall_of_the_castle,
    // 2, the basement
    hall_of_the_basement,
    // 3, the prison
    hall_of_the_prison,
    // 4, the catacombs
    hall_of_the_catacombs,
    // 5, the sewers
    hall_of_the_sewers,
    // 6, the village
    none,
    // 7, the desert
    hall_of_the_dunes,
    // 8, the ruins
    hall_of_the_ruins,
    // 9, the Water Temple
    hall_of_the_temple,
    // 10, the mines
    hall_of_the_mines,
    // 11, Moldorm's tower
    hall_of_the_tower,
    // 12, the fortress
    hall_of_the_fortress,
    // 13, its roof
    none,
};

}  // namespace

const Hall* Hall::of(int floor, bool is_outdoors, bool is_house, bool is_arcade) {
    constexpr int kVillage = 6;  // The dwarves live in the rock.
    if (is_arcade) return &hall_of_the_arcade();
    if (floor == kVillage && is_house && !is_outdoors) return &hall_of_the_houses();
    if (floor < 0 || floor >= static_cast<int>(std::size(kHalls)) || is_outdoors || is_house) return nullptr;
    const Hall& hall = kHalls[floor]();
    return hall.raise ? &hall : nullptr;
}

Mood Hall::in(Mood mood) const {
    mood.back = back;
    if (keeps_air) return mood;
    mood.haze_strength = 0;
    mood.corners *= 0.6f;
    return mood;
}

}  // namespace beyond
