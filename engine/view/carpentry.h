// The sides of furniture that the game never shows: the back of a shelf and its ends, or what the one behind a counter sees of it. They are there for an eye
// that goes around the player (all_around.h), and nobody else needs them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

// A frame of posts and rails with upright boards in it.
struct Boarding {
    double wide = 0, high = 0;     // of all of it
    double post = 2, rail = 2.4;   // how broad its frame is there. 0: none
    double middle = 0;             // another rail lies so high. 0: none
    double deep = 0.9;             // the boards lie so much further inside than the frame,
    double board = 5;              // and each is about as broad as this.
    Modeller::Paint frame{}, plain{};  // the boards are `plain`, every second one a little darker
};
// In the space of one side: x to the right and y down from its lower left corner, as one sees it from there, and the frame begins at 0.
void add_boarding(Modeller& side, const Boarding& how);

// That space for something as wide and as deep as this, which begins at `left` and ends in the north at `back`.
enum class Side { kFront, kEast, kBack, kWest };
Modeller seen_from(const Modeller& to, Side side, double left, double back, double wide, double deep, double foot = 0);

// A flat face: its upper corners from the left to the right and then its lower ones, as one sees it from outside.
void add_sheet(Modeller& to, const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Modeller::Paint& paint);

// Courses of stones, each half a stone beside the one below it: the back and the two sides of what is built of them.
struct Masonry {
    double left = 0, back = 0, wide = 0, deep = 0, top = 0, foot = 0;  // where it stands, and from where to where it goes up
};
struct StoneTones {
    Modeller::Paint one, other, joint;
    double course = 5, stone = 8;  // how high and how long about they are
};
void close_with_stones(Modeller& to, const Masonry& where, const StoneTones& tones, int seed);

}  // namespace beyond
