// The parts of Look::put_sunlight that the short shaders replace with constants. A lantern can use an opening even at night.
#pragma once

#include <algorithm>

#include "view/rounds.h"
#include "view/sunlight.h"

namespace beyond {

struct WindowUniforms {
    RoomWindow::Style style;
    int count, below;
    float passing;

    WindowUniforms(const Sunlight& light, const Sunlight& lower, const Rounds& rounds)
        : style(light.has_sun() || !rounds.is_there() ? light.style : rounds.style),
          count(rounds.is_there() ? std::max(light.count, 1) : light.count), below(lower.count), passing(rounds.is_there() ? 1 / rounds.behind : 0) {}

    bool empty() const { return style == RoomWindow::kNone && count == 0 && below == 0 && passing == 0; }
};

}  // namespace beyond
