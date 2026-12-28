// What the first picture of a step shows of the way from the step before to this one (between.h).
#pragma once

namespace beyond {

// So many pixels of the game anything comes in a step. What has come further was put somewhere else, and does not glide. A hookshot, the fastest of all, has
// less.
constexpr float kFurthestStep = 14;

struct ShownPart {
    bool glides = false;     // some pictures may lie between two steps, from this one on
    double much = 1;         // so much of the way, 1 for all of it
    bool goes_on = false;    // others of the same step come after it
    double waits = 0;        // for so many seconds longer than a step lasts it may stay, because the player wants fewer pictures
};

}  // namespace beyond
