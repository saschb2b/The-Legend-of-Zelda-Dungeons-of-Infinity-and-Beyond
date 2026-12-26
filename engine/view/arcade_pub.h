// What stands in the back room of the pub: machines for those who sit, each let into a table of oak with a roll of leather around it and a stool before it
// (arcade_machines.h), and the pool table.
#pragma once

#include "view/arcade_joinery.h"

namespace beyond {

void add_card_game(Joinery& make);
void add_pool_table(const SolidPlace& place, bool fine, ShapeFaces& to);

}  // namespace beyond
