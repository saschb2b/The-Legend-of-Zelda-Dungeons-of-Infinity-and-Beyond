// A pumpkin (pumpkins.h) breaks as a clay pot does (pot_shards.h), but into thick rind: the lid with its stalk, its face with the holes that somebody has cut into it, its
// back and its foot. The candle falls out of it.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/shards.h"
#include "view/shell_cuts.h"

namespace beyond {

// All of these lie as in one that stands there, seen from the middle of its foot. Their colours are those of the paint box.
Shell pumpkin_rind(int which);                    // with its holes open
ShellCut pumpkin_cut(int which, bool fine);       // what stays where it is comes first
Shard pumpkin_candle(int which);

}  // namespace beyond
