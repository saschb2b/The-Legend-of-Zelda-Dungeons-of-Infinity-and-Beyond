// The logs of a bridge over lava. Each lies by itself on two ropes, and those who cross it have worn its back. What lies below is seen between
// two of them.
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include "view/modeller.h"

namespace beyond {

// One that lies from north to south, or from west to east. Its picture is a tile wide, begins at 0 and is `length` long.
void add_bridge_log(Modeller& to, double length, bool across, int seed);

}  // namespace beyond
