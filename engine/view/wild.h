// Plants without boughs, whose leaves all come out of the ground at one place: reeds, and rosettes of thick or broad leaves.
#pragma once

#include <vector>

#include "view/plants.h"

namespace beyond {

// Four corners for each quad, from the back to the front. `seed` makes one differ from the next.
std::vector<Corner> grow_reeds(const Tree& tree, int seed);
std::vector<Corner> grow_rosette(const Tree& tree, int seed);

}  // namespace beyond
