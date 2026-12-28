// How much brighter than white a phone's pictures may be, as so many times white.
//
// Its display has more or less light left for that from one moment to the next. Less counts at once, because all of a picture that asks for more than there
// is gets too dark. More comes within half a second, so that no flame flares up.
#pragma once

#include <algorithm>
#include <cmath>

namespace beyond {

class Headroom {
public:
    // Before every picture: what the display has now, and the time in seconds. Gives what this picture may use.
    float follow(float given, double now) {
        constexpr double kDoublesInASecond = 4, kMostAtOnce = 0.1;
        const double passed = std::clamp(now - last_, 0.0, kMostAtOnce);
        last_ = now;
        const float reached = now_ * static_cast<float>(std::exp2(kDoublesInASecond * passed));
        now_ = given > 1 ? std::min(given, reached) : 1;  // also where it is no number
        return now_;
    }
    float now() const { return now_; }

private:
    float now_ = 1;
    double last_ = 0;
};

}  // namespace beyond
