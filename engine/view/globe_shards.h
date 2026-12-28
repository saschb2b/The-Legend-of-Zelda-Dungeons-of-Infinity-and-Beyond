// A globe of glass (snow_globes.h) breaks as a clay pot does (pot_shards.h), but into thin glass, and what stood in it falls out: the snowman, whose head comes off, or the
// tree. Its silver foot stays where it is, with the snow on it and a ring of broken glass around that.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/shards.h"
#include "view/shell_cuts.h"

namespace beyond {

// All of these lie as in one that stands there, seen from the middle of its foot. Their colours are those of the paint box.
constexpr double kGlobeRadius = 6.15;
Shell globe_glass();
ShellCut globe_cut(bool fine);        // The first one is what stays around its foot.
Shard globe_foot(const Shard& ring);  // That with all else that stays there
std::vector<Shard> globe_figures(bool is_tree, bool is_upright);  // What stood in the snow. For the eye from above it leans back (snow_globes.h).

}  // namespace beyond
