// Where two walls meet at a corner that stands out, the one at the side goes on behind the other. There is nothing but the order of the faces that says so, so all of it comes
// before that, wherever in the room the corner is.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/wall_courses.h"

using namespace beyond;

namespace {

constexpr int kWide = 40, kHigh = 36, kWall = 6, kBlock = 20;  // tiles: the room, what lies around it, and how far a block in its upper left corner reaches

// A room with such a block, which ends in the south with this row of the grid
CellGrid make_room(int kind, int last) {
    CellGrid grid;
    const auto is_wall = [&](int column, int row) { return column < kWall || column >= kWide - kWall || row < kWall || row >= kHigh - kWall || (column < kBlock && row <= last - kRim); };
    grid.width = kWide + 2 * kRim, grid.height = kHigh + 2 * kRim, grid.wall_kind = kind;
    for (int row = -kRim; row < kHigh + kRim; row++) {
        for (int column = -kRim; column < kWide + kRim; column++) {
            bool is_solid = true;
            for (int i = 0; i < 49; i++) is_solid = is_solid && is_wall(column + i % 7 - 3, row + i / 7 - 3);
            unsigned cell = column >= 0 && column < kWide && row >= 0 && row < kHigh ? kCellInner : 0;
            cell |= is_wall(column, row) ? kCellWall | kCellCover : kCellCover;
            if (is_solid) cell |= kCellRoof | kCellAbove;
            grid.cells.push_back(static_cast<uint16_t>(cell));
            // Stones take their colours from the drawing, so it has a wall everywhere.
            grid.walls[CellGrid::kUpper].push_back(static_cast<uint8_t>(WallMark::kStraight + (row + kRim) % 3 * 2 + (column + kRim) % 2));
        }
    }
    return grid;
}

void check_order(int kind, int last) {
    constexpr double kNear = 26, kPast = 6;  // pixels around the corner
    const CellGrid grid = make_room(kind, last);
    const Relief relief = build_relief(grid, {}, false);
    const double x = static_cast<double>(relief.x) + (kBlock + kRim) * kTile, y = static_cast<double>(relief.y) + (last + 1) * kTile;
    size_t aside = 0, before = 0, late = 0;
    for (const Relief::Part& part : relief.parts) {
        for (size_t quad = part.first; quad < part.first + part.count && part.pass == Relief::kUpper; quad++) {
            const Corner* const at = &relief.corners[quad * 4];
            double across = 0, down = 0, high = 0, along = 0, back = 0;
            for (int i = 0; i < 4; i++) {
                across += ((at[i].colour & 255) - 128.0) / 508, down += ((at[i].colour >> 8 & 255) - 128.0) / 508;
                along += static_cast<double>(at[i].x) / 4, back += static_cast<double>(at[i].y) / 4, high += static_cast<double>(at[i].z) / 4;
            }
            if (at->u < WallCourses::kPlain || high < 1 || along < x - kNear || along > x + kPast || back < y - kNear || back > y + kPast) continue;
            // Stones have ends that look the other way. So of the wall in front only that counts which is not close to the one at the side, and of this what lies behind the line
            // where both meet.
            const double part_of_height = kTile * high / relief.walls->high(), meets = y - relief.walls->lean() * part_of_height, side = x - relief.walls->lean_aside() * part_of_height;
            if (down > 0.5 && down > across && back > meets - 2.5 && along < side - 3) before++;
            if (across > 0.5 && across > down && back < meets - 1 && along > side - 3) aside++, late += before > 0;
        }
    }
    check(aside > 8 && before > 8 && late == 0, "kind " + std::to_string(kind) + ", a corner in row " + std::to_string(last) + ": of " + std::to_string(aside) + " faces of the wall at the side " + std::to_string(late) + " come after the " +
                                                    std::to_string(before) + " of the one before it");
}

}  // namespace

int main() {
    for (const int kind : {0, 1, 3, 9, 10, 11}) {
        for (int last = 14; last < 19; last++) check_order(kind, last);  // A part of the relief begins with row 16.
    }
    return result();
}
