// The roots on the walls of the ruins and of Moldorm's floor. The game draws knots with a dark hole in each of them. Here every one of those roots comes out of the
// wall, ties itself into such knots, thickest where it bends, and goes back into it.
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include "view/modeller.h"

namespace beyond {

// A drawing of 32 by 24 pixels, twice nearly the same beside each other, in the colours that it has on its floor
void add_knotted_roots(Modeller& to);
void add_wet_roots(Modeller& to);

}  // namespace beyond
