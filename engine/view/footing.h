// Where bodies touch a floor of a room. Ground that has a body itself (ground_bodies.h) lies against whatever rises there and stays below what lies there.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/props.h"

namespace beyond {

struct Footing {
    // The foot of something upright, as a line seen from straight above
    struct Side {
        float left_x = 0, left_y = 0, right_x = 0, right_y = 0;
    };
    std::vector<Rectangle> lying;  // Something flat lies on the floor, slabs for example.
    std::vector<Side> standing;    // Something stands on it.
    std::vector<Rectangle> timbers;  // Those of a kerb lie on it (kerb_boards.h). It lies against them, and somebody may stand on them.
};

Footing find_footing(const Props& props, bool upper);  // on that floor

}  // namespace beyond
