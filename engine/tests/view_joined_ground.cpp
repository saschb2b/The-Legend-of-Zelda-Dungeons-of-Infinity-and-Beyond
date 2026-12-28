// The ground of a room has no gaps for an eye that goes around in it (view/joined_ground.h): no corner of a level face lies on the edge of another one that has none there.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/all_around.h"
#include "view/joined_ground.h"
#include "view/relief_builder.h"
#include "view/room_builder.h"

using namespace beyond;

namespace {

struct Vector3 {
    double x, y, z;
};
Vector3 way(const Corner& from, const Corner& to) { return {static_cast<double>(to.x) - static_cast<double>(from.x), static_cast<double>(to.y) - static_cast<double>(from.y), static_cast<double>(to.z) - static_cast<double>(from.z)}; }
// Twice its area, as a way that stands on it
Vector3 area(const Corner& a, const Corner& b, const Corner& c) {
    const Vector3 one = way(a, b), other = way(a, c);
    return {one.y * other.z - one.z * other.y, one.z * other.x - one.x * other.z, one.x * other.y - one.y * other.x};
}
double length(const Vector3& of) { return std::sqrt(of.x * of.x + of.y * of.y + of.z * of.z); }
double inner(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Relief build(const CellGrid& grid, GroundForm form, bool meadow) {
    ReliefBuilder builder(grid, {}, meadow);
    if (!form.empty()) builder.set_ground(true, {}, std::move(form), true);
    while (builder.step()) {}
    return builder.take();
}

// Each face is there once more as its pieces: they cover it, look where it looks, and show what it shows there.
void check_pieces(const Relief& before, const Relief& after, const std::string& name) {
    bool same_parts = before.parts.size() == after.parts.size(), whole = true, turned = false, shows = true, steep = true;
    uint32_t next = 0;
    for (size_t i = 0; i < before.parts.size() && same_parts; i++) {
        const Relief::Part &old = before.parts[i], &part = after.parts[i];
        same_parts = old.pass == part.pass && old.layer == part.layer && old.top == part.top && old.bottom == part.bottom && part.first == next && part.count >= old.count;
        next = part.first + part.count;
        size_t piece = part.first;
        for (size_t face = old.first; face < old.first + old.count; face++) {
            const Corner* const quad = &before.corners[face * 4];
            const Vector3 halves[] = {area(quad[0], quad[1], quad[2]), area(quad[2], quad[3], quad[0])};
            if (old.layer != Relief::kLevel) {
                const Corner* const own = &after.corners[piece++ * 4];
                for (int corner = 0; corner < 4; corner++) steep = steep && length(way(quad[corner], own[corner])) == 0 && quad[corner].colour == own[corner].colour && quad[corner].u == own[corner].u;
                continue;
            }
            const double all = length(halves[0]) + length(halves[1]);
            double covered = 0;
            do {
                const Corner* const own = &after.corners[piece++ * 4];
                for (const Vector3& half : {area(own[0], own[1], own[2]), area(own[2], own[3], own[0])}) {
                    covered += length(half);
                    turned = turned || (inner(half, halves[0]) < -0.001 && inner(half, halves[1]) < -0.001);
                }
                for (int corner = 0; corner < 4; corner++) {
                    // Its picture lies flat on it: from each corner on that goes as far as the place.
                    const auto [left, right] = std::minmax({quad[0].u, quad[1].u, quad[2].u, quad[3].u});
                    const auto [top, bottom] = std::minmax({quad[0].v, quad[1].v, quad[2].v, quad[3].v});
                    shows = shows && own[corner].u >= left && own[corner].u <= right && own[corner].v >= top && own[corner].v <= bottom;
                    if (quad[0].u - quad[1].u == quad[0].x - quad[1].x && quad[1].x == quad[2].x && quad[0].x == quad[3].x) shows = shows && std::fabs(own[corner].u - quad[1].u - (own[corner].x - quad[1].x)) < 0.04f;
                }
            } while (covered < all - 0.01 && piece < part.first + part.count);
            whole = whole && std::fabs(covered - all) < 0.01;
        }
        same_parts = same_parts && piece == part.first + part.count;
    }
    check(same_parts && next * size_t{4} == after.corners.size(), name + ": every part has its own faces, one after the other");
    check(whole, name + ": the pieces of a face cover all of it and nothing else");
    check(!turned, name + ": and look to the same side");
    check(shows, name + ": and show what it shows there");
    check(steep, name + ": what stands on the ground is as it was");
}

// A picture leaves out what it does not show, and finds that by the number of a face (model_pieces.h): also those that were added lie in their piece.
void check_measured(const CellGrid& grid, const GroundForm& form, bool meadow, const std::string& name) {
    for (const bool around : {false, true}) {
        AllAround::set(around);
        RoomModel room;
        room.relief = build(grid, form, meadow);
        room.finish_relief();
        AllAround::set(false);
        const std::vector<ModelPieces::Box>& boxes = room.ground_and_walls.boxes();
        const std::vector<Corner>& corners = room.relief.corners;
        constexpr size_t kCorners = ModelPieces::kFaces * 4;
        size_t lost = 0;
        for (size_t i = 0; i < corners.size(); i++) {
            const float at[3] = {corners[i].x, corners[i].y, corners[i].z};
            bool is_in = i / kCorners < boxes.size();
            for (int way = 0; way < 3 && is_in; way++) is_in = at[way] >= boxes[i / kCorners].low[way] && at[way] <= boxes[i / kCorners].high[way];
            lost += !is_in;
        }
        check(lost == 0, name + (around ? ", for an eye that goes around: " : ": ") + std::to_string(lost) + " of " + std::to_string(corners.size()) + " corners do not lie in their piece");
    }
}

void check_ground(const CellGrid& grid, const GroundForm& form, bool meadow, const std::string& name) {
    AllAround::set(true);
    const Relief before = build(grid, form, meadow);
    Relief after = build(grid, form, meadow);
    join_ground(after);
    AllAround::set(false);
    const int were_open = count_open_corners(before), are_open = count_open_corners(after);
    check(were_open > 8, name + ": its ground lies in strips that do not meet, or this is no test (" + std::to_string(were_open) + ")");
    check(are_open == 0, name + ": no corner lies on an edge that has none there (" + std::to_string(are_open) + ")");
    check(after.corners.size() < before.corners.size() + 2 * static_cast<size_t>(were_open) + 4 * before.corners.size() / 10, name + ": that takes hardly more faces than there are such corners (" +
        std::to_string(before.corners.size() / 4) + ", now " + std::to_string(after.corners.size() / 4) + ")");
    check_pieces(before, after, name);
    Relief again = build(grid, form, meadow);
    join_ground(again);
    const size_t once = again.corners.size();
    join_ground(again);
    check(again.corners.size() == once, name + ": whoever does it twice does nothing the second time");
    check_measured(grid, form, meadow, name);
}

// Patches of what the pictures show, as they lie in a room with rubble, puddles and grass
void lay_matters(CellGrid& grid) {
    grid.matters.assign(grid.cells.size() * CellGrid::kStoreys, 3);
    for (int row = 0; row < grid.height; row++) {
        for (int column = 0; column < grid.width; column++) {
            if ((column * 7 + row * 11) % 13 < 4) grid.matters[grid.cells.size() * CellGrid::kUpper + grid.at(column, row)] = 7;
            if ((column * 5 + row * 3) % 11 < 3) grid.matters[grid.at(column, row)] = 5;
        }
    }
}

Room walled(int columns, int rows, bool has_ceiling) {
    Room room(columns, rows);
    for (uint16_t& cell : room.cells.grid.cells) {
        if (has_ceiling && cell & kCellWall) cell |= kCellRoof | kCellAbove;
    }
    return room;
}

void test_rooms() {
    Room plain = walled(24, 18, true);
    lay_matters(plain.cells.grid);
    check_ground(plain.cells.grid, {}, false, "a room with patches on its floor");

    // A lower floor in its middle, with walls around it: only that one lies in strips, and only as far from its walls as their shade ends
    Room deep = walled(44, 34, true);
    for (int row = 7; row < 27; row++) {
        for (int column = 8; column < 36; column++) deep.cells.grid.cell(column + kRim, row + kRim) = static_cast<uint16_t>(kCellInner | kCellBed | (row == 7 || row == 26 || column == 8 || column == 35 ? kCellUnder : 0));
    }
    lay_matters(deep.cells.grid);
    check_ground(deep.cells.grid, {}, false, "one with a lower floor");

    Room open = walled(24, 18, true);
    lay_matters(open.cells.grid);
    check_ground(open.cells.grid, {}, true, "a meadow between cliffs");
}

void test_forms() {
    Room room = walled(20, 16, true);
    lay_matters(room.cells.grid);
    GroundForm cloth;
    cloth.columns = 20;
    cloth.rows = 16;
    cloth.cloth.resize(20 * 16);
    for (int i = 0; i < 6 * 4; i++) cloth.cloth[static_cast<size_t>((6 + i / 6) * 20 + 7 + i % 6)] = 1;
    check_ground(room.cells.grid, cloth, false, "one with a carpet");

    GroundForm sand;
    sand.columns = 20;
    sand.rows = 16;
    sand.heights.resize(21 * 17);
    for (int row = 1; row < 7; row++) {
        for (int column = 1; column < 12; column++) sand.heights[static_cast<size_t>(row * 21 + column)] = static_cast<float>(std::max(6 - row, 0)) * 1.3f + static_cast<float>(column % 3) * 0.4f;
    }
    check_ground(room.cells.grid, sand, false, "one with sand against its wall");

    // The ground of a forest: small pieces where it is not level, and tiles beside them
    GroundForm land;
    land.columns = 20;
    land.rows = 16;
    land.land.columns = 20 * kTile / GroundForm::Land::kStep + 1;
    land.land.rows = 16 * kTile / GroundForm::Land::kStep + 1;
    land.land.points.resize(static_cast<size_t>(land.land.columns * land.land.rows));
    land.land.edges.resize(20 * 16);
    for (int row = 9; row < 20; row++) {
        for (int column = 11; column < 27; column++) land.land.points[static_cast<size_t>(row * land.land.columns + column)].high = 0.3f * static_cast<float>((column * row) % 4);
    }
    check_ground(room.cells.grid, land, false, "one with a path through a wood");
}

}  // namespace

int main() {
    test_rooms();
    test_forms();
    return result();
}
