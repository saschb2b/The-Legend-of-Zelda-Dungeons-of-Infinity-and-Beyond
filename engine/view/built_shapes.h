// The larger shapes of thing_shapes.h: carts, a tent and a table.
#pragma once

#include "view/shape_maker.h"

namespace beyond {

void add_cart_along(ShapeMaker& make, bool shaken);
void add_cart_across(ShapeMaker& make, bool shaken);
void add_tent(ShapeMaker& make);
void add_pool_table(ShapeMaker& make);

}  // namespace beyond
