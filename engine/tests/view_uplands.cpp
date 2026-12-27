// The land around the village (view/uplands.h), which only a window sees that shows more than the game's picture.
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/uplands.h"

using namespace beyond;

namespace {

constexpr double kSide = 512, kCell = 16;
constexpr int kTiles = static_cast<int>(kSide) / kTile;
constexpr TiltedCamera::Sides kWindows[] = {{42, 0, 42, 0}, {101, 0, 101, 0}, {214, 0, 214, 0}, {0, 56, 0, 56}, {0, 40, 0, 400}};

// Three rooms beside each other and three south of them, as in the game
std::vector<Level::Room> village() {
    std::vector<Level::Room> rooms;
    for (int i = 0; i < 6; i++) {
        Level::Room room;
        room.x = 256 + i % 3 * kSide;
        room.y = 512 + i / 3 * kSide;
        room.columns = room.rows = kTiles;
        room.is_outdoors = true;
        rooms.push_back(room);
    }
    return rooms;
}

// Cliffs all around, and in the middle a meadow. At its western edge the day ends.
Relief relief_of(const Level::Room& room) {
    constexpr int kWall = 12, kDusk = 3;
    CellGrid grid;
    grid.width = grid.height = kTiles + 2 * kRim;
    grid.x = room.x - kRim * kTile;
    grid.y = room.y - kRim * kTile;
    for (int row = -kRim; row < kTiles + kRim; row++) {
        for (int column = -kRim; column < kTiles + kRim; column++) {
            const bool inner = column >= 0 && row >= 0 && column < kTiles && row < kTiles, low = column >= kWall && row >= kWall && column < kTiles - kWall && row < kTiles - kWall;
            unsigned cell = inner ? kCellInner : 0;
            if (low) cell |= kCellBed;
            else cell |= kCellWall | kCellCover | kCellUnder | kCellRoof | kCellAbove;
            if (column < kDusk) cell |= kCellDusk;
            grid.cells.push_back(static_cast<uint16_t>(cell));
        }
    }
    return build_relief(grid, {}, true);
}

struct Land {
    std::map<std::pair<int, int>, int> cells;  // how often each is there, counted in cells
    std::vector<Vector> trees;                 // where they stand
    std::vector<Corner> crowns;
    double high = 0;
    bool is_level = true, covers_rooms = false, covers_next = false, has_rim = false;
};

std::pair<int, int> cell_of(double x, double y) { return {static_cast<int>(std::floor(x / kCell)), static_cast<int>(std::floor(y / kCell))}; }

bool is_in_room(const std::vector<Level::Room>& rooms, double x, double y) {
    for (const Level::Room& room : rooms) {
        if (x >= room.x && x < room.right() && y >= room.y && y < room.bottom()) return true;
    }
    return false;
}

// All of it, as the rooms have it one after the other
Land land_around(const std::vector<Level::Room>& rooms, const std::vector<Rectangle>& falls, const TiltedCamera::Sides& seen, bool leaves = false) {
    Land land;
    for (const Level::Room& room : rooms) {
        Uplands uplands(rooms, room, falls, seen);
        Relief relief = relief_of(room);
        land.high = relief.walls->base() + relief.walls->high();
        uplands.add_land(relief);
        for (const Relief::Part& part : relief.parts) {
            for (uint32_t quad = part.first; part.pass == Relief::kRoof && quad < part.first + part.count; quad++) {
                const double x = (relief.corners[quad * 4].x + relief.corners[quad * 4 + 2].x) / 2, y = (relief.corners[quad * 4].y + relief.corners[quad * 4 + 2].y) / 2;
                if (x > room.x && x < room.right() && y > room.y && y < room.bottom()) continue;
                (is_in_room(rooms, x, y) ? land.covers_next : land.has_rim) = true;
            }
            if (part.pass != Relief::kWays || part.side != Relief::kAround) continue;
            for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
                const Corner* const at = &relief.corners[quad * 4];
                const double left = at[1].x, top = at[1].y, right = at[3].x, bottom = at[3].y;
                for (int i = 0; i < 4; i++) land.is_level = land.is_level && std::fabs(at[i].z - land.high) < 0.01;
                const bool inside = left >= room.x && right <= room.right() && top >= room.y && bottom <= room.bottom();
                if (inside) land.covers_rooms = land.covers_rooms || left >= room.x + 3 * kTile;
                else land.cells[cell_of((left + right) / 2, (top + bottom) / 2)]++;
            }
        }
        Props props;
        props.width = props.height = kTiles;
        props.x = room.x;
        props.y = room.y;
        props.cells.resize(static_cast<size_t>(Props::kPlanes * kTiles * kTiles));
        PropBuilder builder(props, leaves);
        while (uplands.step(builder)) {}
        builder.finish();
        size_t trees = 0;
        for (const Props::Kind kind : {Props::kPlants, Props::kWood}) {
            const Props::Range range = props.between(Props::kBeyond, -1e9, 1e9, kind);
            land.crowns.insert(land.crowns.end(), props.corners.begin() + 4 * static_cast<ptrdiff_t>(range.first), props.corners.begin() + 4 * static_cast<ptrdiff_t>(range.first + range.count));
            trees += 4 * static_cast<size_t>(range.count);
        }
        check(trees == props.corners.size(), "nothing else stands there, and no tree has a shade on the ground below the cliffs");
    }
    return land;
}

// The game's camera never leaves a room, so it only has to be asked at the corners of all of them.
template <typename Visit>
void each_camera(const std::vector<Level::Room>& rooms, const TiltedCamera::Sides& seen, Visit&& visit) {
    for (const Level::Room& room : rooms) {
        for (int corner = 0; corner < 4; corner++) {
            for (const double rim : {0.0, 1.0}) {
                TiltedCamera camera;
                camera.show_beside(seen);
                camera.aim(rim);
                camera.look_at(corner % 2 ? room.right() - TiltedCamera::kWidth : room.x, corner / 2 ? room.bottom() - TiltedCamera::kHeight : room.y);
                visit(camera);
            }
        }
    }
}

void test_ground() {
    const std::vector<Level::Room> rooms = village();
    for (const TiltedCamera::Sides& seen : kWindows) {
        const Land land = land_around(rooms, {}, seen);
        bool once = true, has_holes = false;
        for (const auto& [cell, count] : land.cells) once = once && count == 1 && !is_in_room(rooms, (cell.first + 0.5) * kCell, (cell.second + 0.5) * kCell);
        check(once && !land.cells.empty(), "every piece of the land belongs to one room");
        check(land.is_level && !land.covers_rooms, "it is as high as the cliffs, and in a room it only takes the dusk away");
        check(land.has_rim && !land.covers_next, "the rim of a room leaves the next ones free, which have cliffs of their own");
        each_camera(rooms, seen, [&](const TiltedCamera& camera) {
            constexpr int kSteps = 24;
            for (int i = 0; i <= kSteps; i++) {
                const double part = static_cast<double>(i) / kSteps;
                const std::array<std::array<double, 2>, 4> edges = {{{part, 0}, {part, 1}, {0, part}, {1, part}}};
                for (const auto& [across, down] : edges) {
                    const TiltedCamera::Place at = camera.place_at(across * camera.width(), down * camera.height(), land.high);
                    has_holes = has_holes || (!is_in_room(rooms, at.x, at.y) && !land.cells.count(cell_of(at.x, at.y)));
                }
            }
        });
        check(!has_holes, "and it goes on to every edge of the window");
    }
}

void test_trees() {
    const std::vector<Level::Room> rooms = village();
    for (const bool leaves : {false, true}) {
        const TiltedCamera::Sides& seen = kWindows[leaves ? 3 : 4];
        const Land land = land_around(rooms, {}, seen, leaves);
        check(land.crowns.size() > 1000, "there are trees");
        int inside = 0;
        each_camera(rooms, seen, [&](const TiltedCamera& camera) {
            const TiltedCamera::Way lean = camera.lean();
            const TiltedCamera::Sides& more = camera.sides();
            for (const Corner& corner : land.crowns) {
                const double high = high_of(corner), x = corner.x + lean.x * high, y = corner.y + lean.y * high, z = corner.z + lean.z * high;
                const TiltedCamera::Point at = camera.project(x, y, z);
                constexpr double kLittle = 1;
                inside += at.x > more.left + kLittle && at.x < camera.width() - more.right - kLittle && at.y > more.top + kLittle && at.y < camera.height() - more.bottom - kLittle;
            }
        });
        check_same(inside, 0, "corners of crowns in the game's own picture");
    }
}

// The same forest, whichever room comes first and however much of it a window shows. Only the way of a stream is free.
void test_same() {
    const std::vector<Level::Room> rooms = village();
    const auto feet = [&](const std::vector<Rectangle>& falls, const TiltedCamera::Sides& seen) {
        std::set<std::array<int, 3>> places;
        int twice = 0;
        const Land land = land_around(rooms, falls, seen);
        for (size_t i = 0; i < land.crowns.size(); i += 4) {
            const Corner& at = land.crowns[i];
            if (part_of(at) == PlantPart::kCrown) twice += !places.insert({static_cast<int>(std::lround(at.x * 8)), static_cast<int>(std::lround(at.y * 8)), static_cast<int>(at.u)}).second;
        }
        check_same(twice, 0, "trees that stand there twice");
        return places;
    };
    const auto small = feet({}, kWindows[0]), large = feet({}, kWindows[2]);
    bool same = true;
    for (const auto& place : small) same = same && large.count(place);
    check(same && large.size() > small.size(), "a wider window shows the same trees, and more of them");
    const Rectangle fall{1000, 600, 1064, 616};
    const auto free = feet({fall}, kWindows[3]);
    bool in_the_way = false;
    for (const auto& at : free) in_the_way = in_the_way || (at[0] > 8 * 1000 && at[0] < 8 * 1064 && at[1] < 8 * 512);
    check(!in_the_way && free.size() < feet({}, kWindows[3]).size(), "no tree stands in a stream");
}

}  // namespace

int main() {
    test_ground();
    test_trees();
    test_same();
    return result();
}
