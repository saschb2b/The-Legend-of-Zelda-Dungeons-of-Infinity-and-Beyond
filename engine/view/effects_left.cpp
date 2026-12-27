// What others go on with when an effect is over (happenings.h).
#include "view/effects.h"

namespace beyond {

Happening& Effects::tell(Happening::Kind kind, const Particle& place, float size, float much) {
    Happening& one = happened_.emplace_back();
    one.kind = kind;
    one.low = place.depth.low;
    one.x = place.x;
    one.y = place.y;
    one.z = place.z;
    one.size = size;
    one.much = much;
    return one;
}

}  // namespace beyond
