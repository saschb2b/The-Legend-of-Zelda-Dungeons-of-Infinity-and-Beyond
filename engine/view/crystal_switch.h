// The switch that raises and lowers the blocks of a level: a ball of crystal in the colour that it is set to, held by a dark face of polished stone with two
// eyes in the same colour. All of its colours are those of its picture, because they change when one hits it.
#pragma once

#include "view/modeller.h"

namespace beyond {

// Its foot stands around this place of its picture, and it is as wide as this to all sides.
constexpr double kSwitchX = 8, kSwitchY = -7.4, kSwitchWide = 7.5;
constexpr double kSwitchBall = 5.6, kSwitchBallHigh = 7.7;  // half of its ball, and where the middle of that is over this place
void add_crystal_switch(Modeller& to);

}  // namespace beyond
