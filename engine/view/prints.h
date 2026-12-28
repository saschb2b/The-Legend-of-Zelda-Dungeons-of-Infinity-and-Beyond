// The prints of the player's feet in wet ground. At first each is a dent, then water collects in it, and in the end the mud closes over it.
// They are pressed into the slopes of the flat pictures (structure.h), where the shader of the ground finds them (mud_shaders.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <cstdint>

#include "view/heroes.h"

namespace beyond {

class Prints {
public:
    static constexpr int kMost = 44;    // the oldest ones make room
    static constexpr int kStays = 840;  // pictures until one is gone

    // In every picture. Whoever jumps far leaves none behind him.
    void follow(double x, double y, int64_t time);
    void go_on(int64_t time);           // without him, because he is elsewhere: they close as always
    void clear();

    struct Print {
        double x = 0, y = 0;            // the middle of the foot
        double across = 0, down = 1;    // the way it points
        double deep = 0;                // from 1 to 0
        double water = 0;               // how much of it is full, from 0 to 1
    };
    int count() const { return count_; }
    Print at(int which) const;          // the last one comes first

private:
    void forget();
    struct Place {
        double x = 0, y = 0, across = 0, down = 1;
        int64_t time = 0;
    };
    Place places_[kMost];
    int count_ = 0, last_ = 0;          // where the last one is
    Place foot_;                        // where he was when he set it down, or began
    double seen_x_ = 0, seen_y_ = 0;    // in the picture before
    int64_t now_ = -1;                  // below 0 he has not been seen yet
    bool left_ = false;
};
using AllPrints = std::array<Prints, Heroes::kMost>;  // of each hero

}  // namespace beyond
