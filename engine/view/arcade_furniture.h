// What else stands in the hall of the arcade (game/scripts/NovaArcadeHall.gml), made like its machines: the stage, tables and stools, the seats
// before the races, the prizes, and the posts with a fairy.
#pragma once

#include "view/thing_shapes.h"

namespace beyond {

bool is_arcade_furniture(ThingShape shape);
void add_arcade_furniture(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to);

}  // namespace beyond
