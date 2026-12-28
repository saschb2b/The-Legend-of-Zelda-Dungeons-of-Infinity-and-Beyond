#include "catalogue/hall.h"

#include <algorithm>

#include "view/all_around.h"
#include "view/cells.h"
#include "view/props.h"
#include "view/relief.h"

namespace beyond {

namespace {

constexpr int kAcross = 32, kDown = 28, kWall = 7;  // tiles, and how thick its walls are

Vector vector_of(const WallFrame::Place& place) { return {place.x, place.y, place.z}; }

}  // namespace

// The drawings show a room from above. So its walls are always those of that eye, also if what hangs there is built with all its sides (all_around.h), and whoever
// comes first.
const Walls& walls_of_hall() {
    static const Relief relief = [] {
        const bool around = AllAround::is_on();
        AllAround::set(false);
        CellGrid grid;
        grid.width = kAcross + 2 * kRim;
        grid.height = kDown + 2 * kRim;
        for (int row = -kRim; row < kDown + kRim; row++) {
            for (int column = -kRim; column < kAcross + kRim; column++) {
                const int from_edge = std::min({column, row, kAcross - 1 - column, kDown - 1 - row});
                int cell = kCellCover;
                if (from_edge < kWall) cell |= kCellWall | kCellUnder;
                if (from_edge < kWall - Walls::kDeep) cell |= kCellRoof | kCellAbove;
                if (from_edge >= 0) cell |= kCellInner;
                grid.cells.push_back(static_cast<uint16_t>(cell));
            }
        }
        Relief built = build_relief(grid, {}, false);
        AllAround::set(around);
        return built;
    }();
    return *relief.walls_of(false);
}

Dot middle_of(WallFrame::Side side, double wide) {
    constexpr double kFirst = (kRim + kWall - Walls::kDeep) * kTile;
    const double across = (kRim + kAcross / 2) * kTile - wide / 2, down = (kRim + kDown / 2) * kTile - wide / 2;
    switch (side) {
        case WallFrame::kNorth: return {across, kFirst};
        case WallFrame::kSouth: return {across, (kRim + kDown - kWall) * kTile};
        case WallFrame::kWest: return {kFirst, down};
        default: return {(kRim + kAcross - kWall) * kTile, down};
    }
}

void bring_home(const WallFrame& frame, Built& to, bool stands) {
    const Vector corner = vector_of(frame.at(0, 0, 0));
    for (Corner& each : to.seen) {
        each.x -= static_cast<float>(corner.x), each.y -= static_cast<float>(corner.y);
        if (each.u < Props::kOnCanvas) each.u -= static_cast<float>(frame.left()), each.v -= static_cast<float>(frame.top());
    }
    if (stands) to.ground.up = unit(corner - vector_of(frame.at(0, 1, 0)));
    else to.ground = {{0, 0, corner.z}, vector_of(frame.at(1, 0, 0)) - corner, vector_of(frame.at(0, 1, 0)) - corner};
}

}  // namespace beyond
