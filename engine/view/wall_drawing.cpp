#include "view/wall_drawing.h"

#include <cstdlib>

namespace beyond {

bool WallDrawing::find(WallMark::Side side, int deep, Place& at) const {
    if (deep >= kDeep) return false;
    const bool upright = side == WallMark::kNorth || side == WallMark::kSouth;
    const int most = grid_.width + grid_.height;
    const Place own = at;
    int nearest = 2 * most;
    for (int row = 0; row < grid_.height; row++) {
        for (int column = 0; column < grid_.width; column++) {
            const int across = std::abs(column - own.column), down = std::abs(row - own.row);
            if ((upright ? across : down) % kPeriod || !has(side, deep, {column, row})) continue;
            const int far = across + down + (is_whole(side, deep, {column, row}) ? 0 : most);
            if (far >= nearest) continue;
            nearest = far;
            at = {column, row};
        }
    }
    return nearest < 2 * most;
}

bool WallDrawing::is_whole(WallMark::Side side, int deep, const Place& at) const {
    const int across = side == WallMark::kWest ? 1 : side == WallMark::kEast ? -1 : 0, down = side == WallMark::kNorth ? 1 : side == WallMark::kSouth ? -1 : 0;
    for (int i = 0; i < kDeep; i++) {
        if (!has(side, i, {at.column + across * (deep - i), at.row + down * (deep - i)})) return false;
    }
    return true;
}

bool WallDrawing::has(WallMark::Side side, int deep, const Place& at) const {
    if (deep < 0 || deep >= kDeep) return true;
    const std::vector<uint8_t>& marks = grid_.walls[CellGrid::kUpper];
    if (marks.empty() || !grid_.has(at.column, at.row)) return false;
    const int mark = marks[grid_.at(at.column, at.row)] - first_mark(side, deep);
    return mark >= 0 && mark < kPeriod;
}

bool WallDrawing::is_corner(const Place& at) const {
    const std::vector<uint8_t>& marks = grid_.walls[CellGrid::kUpper];
    return !marks.empty() && grid_.has(at.column, at.row) && marks[grid_.at(at.column, at.row)] == WallMark::kWall;
}

}  // namespace beyond
