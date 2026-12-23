// What the functions that draw have in common.
#pragma once

#include "library/engine.h"

namespace beyond {

inline Drawing& drawing(Call& call) { return call.engine().drawing; }
inline Graphics& graphics(Call& call) { return call.engine().drawing.graphics; }

// An argument that is a colour. Scripts also have some with an alpha above it, too large for a whole number of 32 bits.
inline int colour(Call& call, int i) { return static_cast<int>(call.int64(i) & 0xffffff); }

}  // namespace beyond
