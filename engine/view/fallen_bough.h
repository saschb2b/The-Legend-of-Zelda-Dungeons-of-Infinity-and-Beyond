// The half of the oldest tree that fell behind it. The game stops the player at the edge of its old crown.
#pragma once

#include "view/prop_builder.h"

namespace beyond {

void add_fallen_bough(PropBuilder& builder, const Props::Trunk& trunk, bool leaves);

}  // namespace beyond
