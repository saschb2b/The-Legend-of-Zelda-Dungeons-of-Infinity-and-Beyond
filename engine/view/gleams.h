// The light of something that glows, on what lies around it: soft, brightest in its middle, and in one colour of the paint box. It is a
// shade that makes brighter (kGleams), so it costs hardly anything and needs no lamp.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/paint_box.h"
#include "view/vector.h"

namespace beyond {

// Around a place, and as far as `aside` and `up` reach from there. Where a room is dark there is as little of it as the game shows of the room, unless it `shines`.
void add_gleam(std::vector<Corner>& corners, const Vector& middle, const Vector& aside, const Vector& up, PaintBox::Colour colour, double strong, bool shines = false);
// Around a window: of_window has given it that paint, and that says how strong it is.
void add_gleam(std::vector<Corner>& corners, const Vector& middle, const Vector& aside, const Vector& up, const Modeller::Paint& paint, bool shines = false);

}  // namespace beyond
