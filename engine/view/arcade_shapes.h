// What shines in glass at the arcade (game/scripts/NovaArcadeHall.gml): the posts with a fairy that stand in its hall, and the tubes around the
// door of its house. Everything else there is joined from boards (arcade_machines.h, arcade_furniture.h).
#pragma once

#include "view/shape_maker.h"

namespace beyond {

void add_fairy_post(ShapeMaker& make);  // one sees through its glass, so it is made from rings that show their picture
void add_arcade_porch(const SolidPlace& place, bool fine, ShapeFaces& to);

}  // namespace beyond
