// An empty hall with a wall on every side, for all that belongs to walls. Only for this folder.
#pragma once

#include "catalogue/bodies.h"
#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

constexpr double kDeep = Walls::kDeep * kTile;  // of the drawing of its walls

const Walls& walls_of_hall();
// Where the drawing of something `wide` begins that hangs in the middle of a wall
Dot middle_of(WallFrame::Side side, double wide);
// Moves what hangs in the hall so that its drawing begins at 0, and says where the wall is. What stands before it has the floor below it instead.
void bring_home(const WallFrame& frame, Built& to, bool stands = false);

}  // namespace beyond
