// Rain that has come in through a window: a thin film on the floor below it, which mirrors better than the stone and in which drops leave rings
// (polish_shaders.h). It lies as it has run, so it ends softly and nowhere in a line.
#pragma once

#include "view/ground.h"
#include "view/ground_paint.h"

namespace beyond {

// Of a window whose middle is there, in pixels of the room, `half` as wide as it is and looking that way. Its `wide` is 0 if there is no floor before it.
GroundPlan::Drip drip_below(const GroundPlan& ground, float x, float y, float out_x, float out_y, float half);
// How much of it lies at a place, from 0 to 1
float rain_at(const GroundPlace& here, const std::vector<GroundPlan::Drip>& drips);
// It fills the joints and makes the stones darker. A carpet has soaked it up.
void lay_rain(float much, bool is_cloth, GroundTexel& texel);

}  // namespace beyond
