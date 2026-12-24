// The larger shapes of thing_shapes.h: carts, a tent, machines and a table.
#pragma once

#include "view/shape_maker.h"

namespace beyond {

void add_cart_along(ShapeMaker& make, bool shaken);
void add_cart_across(ShapeMaker& make, bool shaken);
void add_tent(ShapeMaker& make);
void add_video_cabinet(ShapeMaker& make);
void add_poker_cabinet(ShapeMaker& make);
void add_claw_machine(ShapeMaker& make);
void add_pop_machine(ShapeMaker& make);
void add_pool_table(ShapeMaker& make);

}  // namespace beyond
