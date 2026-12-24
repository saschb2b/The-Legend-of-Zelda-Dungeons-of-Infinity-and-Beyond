// A slow computer draws fewer pictures than the game has steps. What moves, comes or goes by itself in the view counts the steps, so that it is no
// slower there. `HdView` says before each picture how many of them have passed since the last one.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace beyond {

// From the step of the last picture to this one. After a long wait nothing has to catch up.
inline int passed_since(int64_t last, int64_t now) {
    constexpr int64_t kMost = 8;
    return static_cast<int>(std::clamp<int64_t>(now - last, 0, kMost));
}

// Something gets nearer to where it belongs by `part` of the way in each step. So much of the way it is after `passed` of them.
template <class Number>
Number eased(Number part, int passed) {
    return passed == 1 ? part : 1 - std::pow(1 - part, static_cast<Number>(passed));
}

}  // namespace beyond
