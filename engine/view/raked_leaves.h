// In autumn (season.h) somebody has raked leaves together above the square, on the rocks where nobody can walk. They smoulder, and a thread of smoke goes up from there: the houses of the
// village have no chimneys.
#pragma once

#include "view/prop_builder.h"

namespace beyond {

struct RakedLeaves {
    static constexpr double kX = 469, kY = 458, kHigh = 8;  // in the room of the square, where the snowman stands in winter (snowman.h)
    // Whether they are there in this room, which is the one with the weathercock
    static bool are_in(const Props& props) { return props.season.is(Season::kAutumn) && props.pole.there; }
    // No grass grows through them.
    static bool lie_at(const Props& props, double x, double y) {
        const double across = (x - props.x - kX) / 17, down = (y - props.y - kY) / 14;
        return are_in(props) && across * across + down * down < 1;
    }
};
// Only when all other pieces of the room stand
void build_raked_leaves(PropBuilder& builder, const Props& props, bool fine);

}  // namespace beyond
