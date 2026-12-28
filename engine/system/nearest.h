// The nearest place to a wished one where something fits: under a finger that carries it, or for a panel between buttons.
#pragma once

#include <algorithm>
#include <cmath>

namespace beyond {

struct Shift {
    float x = 0, y = 0;  // pixels
};

// `fits(Shift)` says whether it does after going so far. Then `way` stays as it is. Otherwise rings around that are tried, each `step` wider, far away a little more, and on the
// first one with a place the best direction is followed back until it only just fits. False if there is none within `most`.
template <typename Fits>
bool find_nearest(Shift& way, float step, float most, const Fits& fits) {
    if (fits(way)) return true;
    const Shift wish = way;
    const auto at = [&](float angle, float far) { return Shift{wish.x + far * std::cos(angle), wish.y + far * std::sin(angle)}; };
    float best = 0, best_angle = 0;
    bool found = false;
    // It fits at `far` in this direction. How near does it?
    const auto follow = [&](float angle, float far) {
        float near = 0;
        for (int i = 0; i < 9; i++) (fits(at(angle, (near + far) / 2)) ? far : near) = (near + far) / 2;
        if (found && far >= best) return;
        found = true;
        best = far;
        best_angle = angle;
    };
    for (float far = step; far <= most && !found; far += std::max(step, far / 12)) {
        const int count = std::max(8, static_cast<int>(6.2831853f * far / std::max(step, far / 12)));
        const float turn = 6.2831853f / static_cast<float>(count);
        for (int i = 0; i < count; i++) {
            const float angle = turn * static_cast<float>(i);
            if (fits(at(angle, far))) follow(angle, far);
        }
        if (!found) continue;
        for (float part = turn / 2; part > turn / 200; part /= 2) {
            const float middle = best_angle;
            for (const float angle : {middle - part, middle + part}) {
                if (fits(at(angle, best))) follow(angle, best);
            }
        }
    }
    if (found) way = at(best_angle, best);
    return found;
}

}  // namespace beyond
