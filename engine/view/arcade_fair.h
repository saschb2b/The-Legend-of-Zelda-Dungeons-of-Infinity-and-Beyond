// The two attractions in the hall of the arcade (game/scripts/NovaArcadeFair.gml), from the same workshop as its machines (arcade_machines.h): a tower that a
// puck climbs when somebody strikes the plate at its foot, up to a bell, and a cucco that rocks whoever rides it.
//
// What moves is a thing of its own, so that it comes in the right order with the hero: he sits between the cucco and its wing. Its shapes say in their corners
// how they move (Modeller::moving), and the shader of bodies does that (kBodyCorner). So each of them is built once.
#pragma once

#include "view/thing_shapes.h"

namespace beyond {

bool is_fair(ThingShape shape);
void add_fair(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to);

// How far one of them has moved. It rocks around a line that goes from north to south, whose place and height are those here, from the lower left corner of its
// picture: by so much, in radians, with its upper end to the east. Or it has risen.
struct Motion {
    enum Part { kRocks = 3, kRises };  // after those of the weathercock
    float x = 0, z = 0, turned = 0, risen = 0;
};
// `moved` is what the game says (Stand::moved): for the puck its way to the bell from 0 to 1, for the others from -1 in the west to 1.
Motion motion_of(ThingShape shape, float moved);

}  // namespace beyond
