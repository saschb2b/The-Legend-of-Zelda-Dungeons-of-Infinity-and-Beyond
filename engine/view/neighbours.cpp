#include "view/neighbours.h"

#include <algorithm>
#include <cstddef>
#include <numeric>

namespace beyond {

namespace {

constexpr double kFar = 10;  // So far away nothing in a house leans over something else,
constexpr double kSame = 1;  // and what shares no more than this stands before or behind it, which the rows know already.

// How far from the eye it begins
double away(const Neighbour& one, double eye) { return std::max({one.left - eye, eye - one.right, 0.0}); }

// Whether one of them hides the side of the other, which is further away
bool hides(const Neighbour& near, const Neighbour& far, double eye) {
    if (std::min(near.front, far.front) - std::max(near.back, far.back) <= kSame) return false;
    if (far.left >= eye) return near.right > eye && far.left >= near.right - kSame && far.left < near.right + kFar;
    if (far.right <= eye) return near.left < eye && far.right <= near.left + kSame && far.right > near.left - kFar;
    return false;
}

}  // namespace

void order_neighbours(std::vector<Neighbour>& all, double eye) {
    std::vector<size_t> nearest(all.size());
    std::iota(nearest.begin(), nearest.end(), size_t{0});
    std::stable_sort(nearest.begin(), nearest.end(), [&](size_t a, size_t b) { return away(all[a], eye) < away(all[b], eye); });
    // From the eye outwards, so that whatever hides something has its own place already.
    for (size_t i = 0; i < nearest.size(); i++) {
        const Neighbour& near = all[nearest[i]];
        for (size_t k = i + 1; k < nearest.size(); k++) {
            Neighbour& far = all[nearest[k]];
            if (far.row < near.row || !hides(near, far, eye)) continue;
            far.before = far.row > near.row ? near.before + 1 : std::max(far.before, near.before + 1);
            far.row = near.row;
        }
    }
}

}  // namespace beyond
