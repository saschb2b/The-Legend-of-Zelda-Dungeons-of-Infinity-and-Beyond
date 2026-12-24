// Rows of pointed stakes, which close the village where nobody shall go. In the game's picture one of them is a column of tiles: its point
// lies with those over the player, and its foot on the ground.
#pragma once

#include "view/prop_builder.h"
#include "view/props.h"

namespace beyond {

// Builds all of them, and says in `props` which tiles are theirs.
void build_palisades(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
