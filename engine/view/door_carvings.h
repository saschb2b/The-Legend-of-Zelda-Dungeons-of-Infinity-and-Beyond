// What stands beside the door to a boss, built from shapes (modeller.h): two pillars with an eye each, or the two halves of a head whose mouth is the
// door. The game draws them one tile deeper than their wall, because they stand before it and are as high.
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include "view/models.h"

namespace beyond {

// The pillars are 2 tiles wide, in the stone of one of three kinds of dungeon, and half of a head has 3 tiles.
enum class GuardLook : uint8_t { kPrisonPillar, kLanmolaPillar, kMoldormPillar, kHead };
Model find_guard_model(GuardLook look, bool right);

}  // namespace beyond
