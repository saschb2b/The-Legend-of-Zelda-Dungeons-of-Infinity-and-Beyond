// Who leaves the floor loses his shadows, and who comes down gets them back. In the air only the round mark below him (air_marks.h) says where that will be, and a second dark spot
// beside it would say something else. But a leap takes him up within two steps. So his shadows leave him more slowly than he leaves the floor, and come back no faster.
#pragma once

#include <vector>

#include "view/things.h"

namespace beyond {

class Leaps {
public:
    static constexpr double kMost = 9;       // Nobody who is so high above the floor has one,
    static constexpr double kInAStep = 0.5;  // and that takes him so many steps.
    void clear() { known_.clear(); }
    // Says of everything how high it is for its shadows (Stand::Touch::parted), so many steps after the last time.
    void follow(std::vector<Stand>& stands, int passed);

private:
    struct Known {
        int instance = 0;
        double parted = 0;
    };
    std::vector<Known> known_, before_;  // of this step and of the one before it
};

}  // namespace beyond
