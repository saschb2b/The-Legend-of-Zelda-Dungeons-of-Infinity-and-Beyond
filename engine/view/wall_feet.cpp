#include "view/wall_feet.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/door.h"
#include "view/pilasters.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/walls.h"

namespace beyond {

namespace {

struct Way {
    int across, down;
};
Way to_wall(WallFrame::Side side) { return side == WallFrame::kNorth ? Way{0, -1} : Way{side == WallFrame::kWest ? -1 : 1, 0}; }

}  // namespace

void WallFeet::keep_away(const RoomTiles& tiles, const std::vector<Stairs>& stairs, const std::vector<Pilaster>& pilasters) {
    constexpr double kFromDoors = 14, kFromStairs = 8, kFromPilasters = 4;
    const auto keep = [&](double left, double top, double wide, double high, double far) {
        kept.push_back({static_cast<float>(left - far), static_cast<float>(top - far), static_cast<float>(left + wide + far), static_cast<float>(top + high + far)});
    };
    for (const Door& door : tiles.doors) keep(door.x, door.y, Door::kWide, Door::kWide, kFromDoors);
    for (const Stairs& flight : stairs) keep(tiles.x + flight.x, tiles.y + flight.y, 4 * kTile, flight.height, kFromStairs);
    for (const Pilaster& pilaster : pilasters) keep(tiles.x + pilaster.column * kTile, tiles.y + pilaster.row * kTile, pilaster.columns() * kTile, pilaster.rows() * kTile, kFromPilasters);
    kept.insert(kept.end(), tiles.hung.begin(), tiles.hung.end());
    const double right = tiles.x + tiles.columns * kTile, bottom = tiles.y + tiles.rows * kTile;
    has_lamps = std::any_of(tiles.hung.begin(), tiles.hung.end(), [&](const Rectangle& one) { return one.right > tiles.x && one.left < right && one.bottom > tiles.y && one.top < bottom; });
    kept.insert(kept.end(), tiles.chests.begin(), tiles.chests.end());
}

std::vector<WallFeet::Place> WallFeet::find_free(double beside) const {
    std::vector<Place> found;
    for (const Walls* const walls : {relief.walls.get(), relief.below.get()}) {
        for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kWest, WallFrame::kEast}) {
            if (walls) find_at(*walls, side, beside, found);
        }
    }
    return found;
}

void WallFeet::find_at(const Walls& walls, WallFrame::Side side, double beside, std::vector<Place>& found) const {
    constexpr double kNorthern = 3, kAside = 2;  // so far before the tiles of a wall its rock ends
    const Way way = to_wall(side);
    const int far = static_cast<int>(std::ceil(beside / kTile));
    for (int row = 0; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            bool all = true;
            for (int i = -far; i <= far && all; i++) all = is_free(walls, side, column + (way.down ? i : 0), row + (way.across ? i : 0));
            if (!all) continue;
            Place place;
            place.side = side;
            place.lower = walls.is_lower();
            const double middle_x = walls.x() + (column + 0.5) * kTile, middle_y = walls.y() + (row + 0.5) * kTile, before = kTile / 2.0 - (way.down ? kNorthern : kAside);
            place.foot = {middle_x + way.across * before, middle_y + way.down * before, walls.base()};
            place.facing = {static_cast<double>(-way.across), static_cast<double>(-way.down), 0};
            place.along = way.down ? Vector{1, 0, 0} : Vector{0, static_cast<double>(way.across), 0};
            found.push_back(place);
        }
    }
}

// A wall that rises there with nothing on it, and before it a floor that has nothing on it either.
bool WallFeet::is_free(const Walls& walls, WallFrame::Side side, int column, int row) const {
    constexpr int kBefore = 2;  // tiles
    const Way way = to_wall(side);
    const auto is_kept = [&](int x, int y) {
        const float middle_x = static_cast<float>(walls.x() + (x + 0.5) * kTile), middle_y = static_cast<float>(walls.y() + (y + 0.5) * kTile);
        return std::any_of(kept.begin(), kept.end(), [&](const Rectangle& one) { return middle_x > one.left && middle_x < one.right && middle_y > one.top && middle_y < one.bottom; });
    };
    for (int back = 1; back <= std::max(walls.depth(), Walls::kDeep); back++) {
        const int x = column + way.across * back, y = row + way.down * back;
        const Walls::Tile& behind = walls.tile(x, y);
        if (back <= Walls::kDeep && (behind.kind != Walls::kHigh || !behind.firm || behind.door || behind.deep_door)) return false;
        if (is_kept(x, y)) return false;
    }
    const int plane = walls.is_lower() ? Props::kLower : Props::kUpper;
    for (int out = 0; out < kBefore; out++) {
        const int x = column - way.across * out, y = row - way.down * out;
        const Walls::Tile& here = walls.tile(x, y);
        if (here.kind != Walls::kOpen || !here.inner || here.way != Walls::kNoWay || here.pit || here.steps || here.beneath != Walls::kNotBeneath || is_kept(x, y)) return false;
        if (!grid.has(x, y) || !(grid.cell(x, y) & (kCellCover | kCellBed)) || grid.cell(x, y) & (kCellWater | kCellRagged | kCellAbove)) return false;
        const PropCell& cell = props.cell(plane, x - kRim, y - kRim);
        if (cell.prop.shape != Prop::kFlat || cell.whole || cell.upon) return false;
    }
    return true;
}

}  // namespace beyond
