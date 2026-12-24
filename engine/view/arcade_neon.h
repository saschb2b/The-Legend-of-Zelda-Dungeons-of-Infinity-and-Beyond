// The signs of glass tubes on the walls of the arcade's hall, and the line along the foot of these: their lines are those of the flat pictures
// (arcade_signs.h), and here the glass is bent along them. It stands a little before the wall, and its ends go back into it.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/wall_frame.h"

namespace beyond {

// How long the sign with this picture is, and how many of its rows lie on the floor before the wall. Nothing if there is none.
struct NeonSize {
    int wide = 0, on_floor = 0;
};
NeonSize size_of_neon(const char* sprite);
void add_neon(const char* sprite, const WallFrame& frame, bool fine, std::vector<Corner>& to);

}  // namespace beyond
