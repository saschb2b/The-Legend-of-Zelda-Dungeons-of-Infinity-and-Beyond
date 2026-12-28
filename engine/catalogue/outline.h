// The outline of a body: how far it has moved since another state of the program, and how well it is that of the game's drawing (docs/BODIES.md).
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include <array>

#include "catalogue/bodies.h"
#include "core/png.h"

namespace beyond {

struct Moved {
    double shared = 1;           // Of what either of the two covers, so much is covered by both.
    double out = 0, behind = 0;  // pixels of the game that the new one reaches out over the old one, and stays behind it
};
constexpr int kOutlines = 6;  // seen by the camera of the game, from the front, the left, the back and the right, and from above
// The camera of the game gets a form of its own (AllAround), which may be higher. So the first outline is that of `was_drawn` and `now_drawn`, the others are of the whole.
std::array<Moved, kOutlines> compare_outlines(const Built& was, const Built& now, const Built& was_drawn, const Built& now_drawn);

// Of what either the body or its drawing covers for the camera of the game so much is covered by both, if they lie on each other as well as they can. Where the
// drawing belongs is another question (judge.h). 0 for what has no drawing that shows only itself. `form` is the one that this camera gets.
double fit_of(const Body& body, const Built& form, const Pixels& drawing);

}  // namespace beyond
