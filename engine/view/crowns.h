// The crown of a tree or a bush. It is made of boughs that bulge and leave dark gaps between them. On each of them grow leaves of three
// sizes, turned and tilted by chance. Those on its top are small and stand upright, and here and there is a young one, which is lighter.
#pragma once

#include <vector>

#include "view/leaves.h"
#include "view/plants.h"

namespace beyond {

// Four corners for each leaf, from the back to the front. `seed` makes one crown differ from the next. Leaves only grow where one sees them who
// looks from that way.
std::vector<Corner> grow_crown(const Tree& tree, int seed, const Vector& eye = kPlantEye);

}  // namespace beyond
