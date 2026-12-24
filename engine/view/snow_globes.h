// What stands in the place of pots on the 25th of December: balls of glass with a snowman or a tree in the snow, and the low stand below each, which
// stays when somebody takes the ball away.
//
// The glass is only its light: what lies behind it is seen through it a little darker, and its edge and the gleams on it make brighter (gleams.h).
#pragma once

#include "view/shape_maker.h"
#include "view/thing_shapes.h"

namespace beyond {

constexpr bool is_snow_globe(ThingShape shape) { return shape >= ThingShape::kSnowmanGlobe && shape <= ThingShape::kGlobeStand; }
void add_snow_globe(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to);

// Snow sinks in it. `ShapeFaces::flakes` has so many faces for each step of that, and after the last one it begins anew.
constexpr int kFlakes = 6, kFlakeSteps = 48;

}  // namespace beyond
