// Trees that somebody keeps in shape: a ball of fine twigs with needles.
#pragma once

#include "view/plants.h"

namespace beyond {

// From the back to the front, for one variant of its kind (plants.h).
std::vector<Corner> grow_clipped(const Tree& tree, int seed);

}  // namespace beyond
