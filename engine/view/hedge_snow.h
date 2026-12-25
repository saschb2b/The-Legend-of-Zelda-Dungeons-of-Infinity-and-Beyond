// Winter on hedges and on roofs that a vine has overgrown (hedges.h): a soft blanket that hangs over the edge here and there and ends before it elsewhere.
// Where leaves come through it breaks into lumps. It is a body, so every quality has the same one.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/hedges.h"

namespace beyond {

// Of one tile: four corners for each face, from the back to the front and as a Modeller puts them. It goes on in that of the next tile without a seam.
std::vector<Corner> cover_hedge(const HedgeTile& tile, bool fine);

}  // namespace beyond
