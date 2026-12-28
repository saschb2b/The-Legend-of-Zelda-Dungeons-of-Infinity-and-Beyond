// Bushes that somebody keeps in shape: calm domes, light on their tops and dark at their feet, so that one tells each from the next at once.
//
// Those in tubs have a ring cut into them, from whose middle a knob looks out. The green one is of small leaves. The others are all blossoms: the
// pink one with a star around its ring, the red one of two domes in a row, and the small yellow one, whose tip is nearly white.
#pragma once

#include "view/plants.h"

namespace beyond {

// From the back to the front, for one variant of its kind (plants.h). In a season its leaves are others (season_leaves.h), and in autumn one sees the boughs of some.
std::vector<Corner> grow_clipped(const Tree& tree, int seed, int variant = 0);

}  // namespace beyond
