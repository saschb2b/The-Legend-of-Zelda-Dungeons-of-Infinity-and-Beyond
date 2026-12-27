#include "view/hall.h"

#include <iterator>

// The numbers of the floors stand between them, here and in the table, so that two who add theirs at the same time do not touch each other's lines.
// 1
#include "view/storey_castle.h"
// 2
// 3
// 4
// 5
// 6
// 7
// 8
// 9
// 10
// 11
// 12
// 13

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
    none,
    // 3, the prison
    none,
    // 4, the catacombs
    none,
    // 5, the sewers
    none,
    // 6, the village
    none,
    // 7, the desert
    none,
    // 8, the ruins
    none,
    // 9, the Water Temple
    none,
    // 10, the mines
    none,
    // 11, Moldorm's tower
    none,
    // 12, the fortress
    none,
    // 13, its roof
    none,
};

}  // namespace

const Hall* Hall::of(int floor, bool is_outdoors, bool is_house) {
    if (floor < 0 || floor >= static_cast<int>(std::size(kHalls)) || is_outdoors || is_house) return nullptr;
    const Hall& hall = kHalls[floor]();
    return hall.raise ? &hall : nullptr;
}

Mood Hall::in(Mood mood) const {
    mood.back = back;
    mood.haze_strength = 0;
    mood.corners *= 0.6f;
    return mood;
}

}  // namespace beyond
