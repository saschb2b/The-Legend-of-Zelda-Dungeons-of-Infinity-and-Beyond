// Somebody has built a snowman above the square (snow.h), on the rocks where nobody can walk: like the one that the game has put into its globes, with a black
// hat, a golden nose and buttons of coal.
#pragma once

#include "view/prop_builder.h"

namespace beyond {

// In the room of the square, which is the one with the weathercock: only when all other pieces of the room stand.
void build_snowman(PropBuilder& builder, const Props& props, bool fine);

}  // namespace beyond
