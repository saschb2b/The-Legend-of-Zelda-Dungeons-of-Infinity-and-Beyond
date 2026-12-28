// What a season (season.h) makes of all that grows along the ways of the village and on its cliffs (meadow_builder.h). In spring there are fresh blades and small flowers in groups, at
// midsummer high grass with corn poppies and cornflowers, and in autumn dry blades and mushrooms. Whatever has fallen from trees lies on the ground, where ground_leaves.h paints it.
#pragma once

#include "view/flora.h"
#include "view/meadow.h"
#include "view/planter.h"
#include "view/season.h"

namespace beyond {

// How much of everything grows by the wayside then
Flora::Wayside wayside_in(const Season& season, Flora::Wayside wayside);
// The colours of what is planted, and its light: that of the dark turf, if it grows on a cliff
void turn_with(const Season& season, MeadowCard& card, bool on_cliff = false);
// Plants what grows only then at this place by the wayside, on soil or between stones. False: there is nothing of it here.
bool grow_in(const Season& season, Planter& planter, double x, double y, bool soft, bool sheltered);
// And on the turf over the cliffs, around the middle of a tile
void grow_on_turf(const Season& season, Planter& planter, double x, double y);

}  // namespace beyond
