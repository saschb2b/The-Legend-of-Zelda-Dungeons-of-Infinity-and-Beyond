// What stands in the back room of the pub: machines for those who sit, each let into a table of oak with a roll of leather around it and a stool before it
// (arcade_machines.h), and the pool table.
#pragma once

#include "view/arcade_joinery.h"

namespace beyond {

void add_card_game(Joinery& make);
void add_pool_table(const SolidPlace& place, bool fine, ShapeFaces& to);
// The same as long as somebody plays there. The picture goes down to it then, so it is the same in all qualities. Nothing lies on it, its cushions end beside the holes, and its cloth, the holes
// themselves and all that rolls there are drawn by pool_drawing.h.
void add_played_table(const SolidPlace& place, ShapeFaces& to);

}  // namespace beyond
