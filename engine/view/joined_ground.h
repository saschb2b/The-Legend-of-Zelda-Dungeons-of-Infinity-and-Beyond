// The ground of a room without gaps, for an eye that goes around in it.
//
// It lies there in strips of tiles, each as long as what it shows stays the same. So a corner of one often lies on the edge of the next one, which has none there. When the
// eye turns, that edge is rounded another way than the two beside it, and for one picture a pixel between them stays open: the sky flashes up in the street. Where
// both have the same corners nothing can open. From above such edges lie along a row of pixels, and there the strips stay whole.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/relief.h"

namespace beyond {

// Divides every level face at the corners of others that lie on one of its edges. What it shows stays where it is. The parts know their faces afterwards, but nobody else
// who has counted them before.
void join_ground(Relief& relief);
// How many corners lie on edges of level faces that have none there
int count_open_corners(const Relief& relief);

}  // namespace beyond
