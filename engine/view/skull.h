// The skull that lies about in some dungeons, and that one lifts and throws like a pot.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/shape_maker.h"

namespace beyond {

// It lies on the back of its head and looks at the viewer, as the game draws it. All of it has the colours of single pixels of its picture.
void add_skull(ShapeMaker& make);

}  // namespace beyond
