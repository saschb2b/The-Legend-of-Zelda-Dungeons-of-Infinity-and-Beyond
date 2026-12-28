// How much of what one saw of a body is still there after somebody has built it anew (docs/BODIES.md): light on an edge, a seam, a stud, a fold, its grain.
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include "core/png.h"

namespace beyond {

struct Likeness {
    double lost = 0;   // Of a hundred parts of the detail that one saw before so many have nothing like it in their place now,
    double added = 0;  // and of that which one sees now so many had nothing like it before.
    double tone = 0;   // How far the colours of larger fields lie apart. One is what an eye can just tell.
};

// Two square pictures from the same side and in the same light, with so many pixels for one of the game. Their alpha says how much of a pixel the body covers.
// Something that has moved by half a pixel of the game is still in its place. What is lost gets pink in the old picture, and what is new gets blue in the other one.
Likeness compare_pictures(Pixels& was, Pixels& now, double scale);

}  // namespace beyond
