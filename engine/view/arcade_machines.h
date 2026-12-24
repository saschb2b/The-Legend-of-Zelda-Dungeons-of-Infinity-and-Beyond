// The machines of the arcade, those of the author and those of its hall, as a joiner would build them: boards with round edges, brass at the corners,
// thick glass that bulges, buttons, levers and rails (modeller.h). Their colours, and everything on them that moves or shines, are pixels of the
// flat picture. A screen of the author's shows a finer picture of its game (arcade_scenes.h).
#pragma once

#include "view/thing_shapes.h"

namespace beyond {

bool is_arcade_machine(ThingShape shape);
bool has_glass(ThingShape shape);    // that somebody has painted, like the author's machines
constexpr int kMostPrizes = 5;       // behind the glass of the claw
// What `place.scene` says (Things::inside_of): which game runs on its screen and, from the fifth bit on, which look of sArcadeFront it has. For
// the claw it is how many prizes are left.
void add_arcade_machine(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to);

}  // namespace beyond
