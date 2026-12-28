// The golden skull breaks as a clay pot does (pot_shards.h), but it comes apart as bone does: its face with the eyes and the nose, its crown in two plates, its jaw with the
// teeth, its back in two shells, and splinters from between those. There are three ways to cut it (shell_cuts.h), and in two of them a crack goes through one of the eyes.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/shell_cuts.h"

namespace beyond {

// The middle around which it turns in the air (SolidThings::corner_of), from the left end of its picture, the row of its foot and the floor
constexpr double kSkullX = 8, kSkullY = -4.9, kSkullMiddle = 3.9;

// Its wall, from the place on the floor below its middle, and how that is cut (body_cuts.h). What stays where it is comes first.
Shell skull_wall();
ShellCut skull_cut(int way, bool fine);

}  // namespace beyond
