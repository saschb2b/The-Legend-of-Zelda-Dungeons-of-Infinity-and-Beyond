// What people plant beside trees: cactuses and flowers, and the tubs in which their trees stand.
#pragma once

#include <vector>

#include "view/plants.h"

namespace beyond {

// Four corners for each quad, from the back to the front. `seed` makes one differ from the next.
std::vector<Corner> grow_tub(const Tree& tree, int seed);
std::vector<Corner> grow_cactus(const Tree& tree, int seed);   // with ribs, spines and a blossom on its top
std::vector<Corner> grow_flowers(const Tree& tree, int seed);  // some on their stalks, out of one tuft of leaves

}  // namespace beyond
