// The body of a clay pot (pot_form.h), which shows its picture (pot_paint.h).
#pragma once

#include "view/pot_form.h"
#include "view/shape_maker.h"

namespace beyond {

constexpr double kPotX = 8, kPotY = -3.9;  // its axis, from the left end of its picture in the game and from the row of its foot,
constexpr double kPotMiddle = 5.8;         // and so high over the floor is the middle around which it turns in the air

void add_pot(ShapeMaker& make, const PotForm& form, bool fine);
void add_pot(const SolidPlace& place, const PotForm& form, bool fine, ShapeFaces& to);  // all of it, in order

}  // namespace beyond
