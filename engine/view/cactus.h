// Barrel cacti in the gardens and the sand. The column and the row at their feet are local to the room.
#pragma once

#include "view/plants.h"

namespace beyond {

int cactus_at(int column, int row);
std::vector<Corner> grow_cactus(const Tree& tree, int variant);

}  // namespace beyond
