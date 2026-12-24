// What stands in a room is drawn row by row, from north to south, because what is further south covers it. This divides a stretch of the floor.
#pragma once

#include <algorithm>
#include <cmath>

namespace beyond {

// Calls `draw(from, to)` for every row between two places. One ends at each multiple of `high`, or all is one row if that is 0. What lies before
// `first` belongs to the first one. `high` is a whole number: multiples of any other are rounded, and once such a row ended where it had begun, so
// that the game stood still for ever.
template <typename Draw>
void each_row(double from, double to, int high, double first, const Draw& draw) {
    while (from < to) {
        const double end = high > 0 ? std::min((std::floor(std::max(from, first) / high) + 1) * high, to) : to;
        draw(from, end);
        from = end;
    }
}

template <typename Draw>
void each_row(double from, double to, int high, const Draw& draw) {
    each_row(from, to, high, from, draw);
}

}  // namespace beyond
