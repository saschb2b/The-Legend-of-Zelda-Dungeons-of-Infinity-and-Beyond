// The three looks of the view, from the one for weak graphics processors to the one with everything.
#pragma once

namespace beyond {

enum class Quality {
    kSmallest,  // no real light: a little shade on every slope
    kLight,     // the lamps and the main light, without what costs most
    kFull,
};
constexpr int kQualities = 3;

}  // namespace beyond
