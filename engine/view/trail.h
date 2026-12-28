// Where the player has walked: there the grass lies along his way, and gets up again slowly (meadow_shaders.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <cstdint>

#include "view/heroes.h"

namespace beyond {

class Trail {
public:
    static constexpr int kPoints = 12;  // that the shader has room for
    static constexpr int kLies = 330;   // pictures until the grass stands again

    // In every picture. Whoever jumps far leaves no way behind him.
    void follow(double x, double y, int64_t time);
    void go_on(int64_t time);  // without him, because he is elsewhere: the grass gets up again
    void clear() { count_ = 0; }
    bool empty() const { return count_ == 0; }

    // The present place comes first. `lies` is how much the grass there still lies, from 1 to 0. Of a way with only so many places the last one is always 0.
    struct Point {
        float x = 0, y = 0, lies = 0;
    };
    Point at(int which, int most = kPoints) const;

private:
    struct Place {
        double x = 0, y = 0;
        int64_t time = 0;  // when he was there last
    };
    Place places_[kPoints];
    int count_ = 0;
    int64_t now_ = 0;
};

using Trails = std::array<Trail, Heroes::kMost>;  // of each hero
// The ways of all in one row for the shader, which draws a line from each point to the next. Several share the places, and between two ways no grass lies.
// Behind those who are in the picture come the ways of others who have been there a moment ago.
using Ways = std::array<Trail::Point, Trail::kPoints>;
Ways lay_ways(const Trails& trails, const Heroes& heroes);

}  // namespace beyond
