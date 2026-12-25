// On the evening on which the year ends (Props::evening) lanterns of paper hang around the square of the village: on cords from pole to pole over its
// streets, higher than anybody reaches. Every one has a round glow and some light on the snow below it, and the one in the middle of a cord is a lamp.
// The village has only so many of those that two bursts of the fireworks find a place beside them (Lamps::kMost).
#pragma once

#include "view/prop_builder.h"

namespace beyond {

// In the room of the square, when all other pieces of it stand. The lamps go to `props.fires`.
void hang_lanterns(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
