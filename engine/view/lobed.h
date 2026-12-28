// The bush of the game: seen from above a ball of eight lobes with dark creases between them. The one in the middle is the lightest, and each of
// the others is a cushion of leaves that point away from it.
#pragma once

#include "view/plants.h"

namespace beyond {

// From the back to the front, for one variant of its kind (plants.h).
std::vector<Corner> grow_lobed(const Tree& tree, int seed, int variant = 0);

}  // namespace beyond
