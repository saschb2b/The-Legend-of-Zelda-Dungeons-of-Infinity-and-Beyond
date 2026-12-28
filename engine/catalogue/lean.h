// Whether a body stands upright (docs/BODIES.md): its fronts vertical and its tops level. What hangs on a wall or stands in one may lean as far as that does.
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include <vector>

#include "catalogue/bodies.h"
#include "catalogue/triangles.h"

namespace beyond {

// The way that its front looks: away from the wall on which it hangs or in which it stands, or where somebody has said (Body::front)
Vector front_of(const Body& body, const Built& built);

// So many degrees most of what leans is turned back, away from who looks at its front, or below 0 forward. 0 if it stands. Only the parts that hold a body count:
// the plate of a lamp and not the bowl before it, no trim and no relief. What gets narrower to both sides or is round has as many faces that look up as down, or
// that look to many sides, and does not lean.
int lean_of(const Body& body, const Built& built, const std::vector<Triangle>& triangles);

}  // namespace beyond
