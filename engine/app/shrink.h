// Makes pictures smaller, for a place where OpenGL's filter is not enough.
#pragma once

#include "core/png.h"

namespace beyond {

// Multiplies the colours with their opacity. Only then may pixels be mixed, or what is transparent would give its colour to the edges.
void multiply_opacity(Pixels& picture);

// The picture in another size, which must not be larger than its own. Every pixel is the mean of all that it covers.
Pixels shrink(const Pixels& picture, int width, int height);

}  // namespace beyond
