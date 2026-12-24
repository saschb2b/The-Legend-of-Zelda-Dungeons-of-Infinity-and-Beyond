// Where the player has walked: there the grass lies along his way, and gets up again slowly (meadow_shaders.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

namespace beyond {

class Trail {
public:
    static constexpr int kPoints = 12;  // that the shader has room for
    static constexpr int kLies = 330;   // pictures until the grass stands again

    // In every picture. Whoever jumps far leaves no way behind him.
    void follow(double x, double y, int64_t time);
    void clear() { count_ = 0; }

    // The present place comes first. `lies` is how much the grass there still lies, from 1 to 0.
    struct Point {
        float x = 0, y = 0, lies = 0;
    };
    Point at(int which) const;

private:
    struct Place {
        double x = 0, y = 0;
        int64_t time = 0;  // when he was there last
    };
    Place places_[kPoints];
    int count_ = 0;
    int64_t now_ = 0;
};

}  // namespace beyond
