// The raised model of a room (view/relief.h), built from small rooms that are drawn as text.
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>

#include "system_checks.h"
#include "view/relief.h"

using namespace beyond;

namespace {

using Rows = std::vector<std::string>;
using Tile = std::pair<int, int>;  // column and row in the room, without the rim

// '#' is a wall with a ceiling, '.' the upper floor and '_' the lower one. The rim around it is all of one kind.
Relief build(const Rows& rows, uint8_t rim = kCellWall | kCellRoof | kCellCover, std::vector<Stairs> stairs = {}) {
    const int width = static_cast<int>(rows[0].size()) + 2 * kRim, height = static_cast<int>(rows.size()) + 2 * kRim;
    std::vector<uint8_t> cells(static_cast<size_t>(width * height), rim);
    for (size_t row = 0; row < rows.size(); row++) {
        for (size_t column = 0; column < rows[row].size(); column++) {
            const char kind = rows[row][column];
            uint8_t& cell = cells[(row + kRim) * static_cast<size_t>(width) + column + kRim];
            cell = kind == '#' ? kCellWall | kCellRoof | kCellAbove | kCellCover | kCellInner : kind == '.' ? kCellCover | kCellInner : kCellInner;
        }
    }
    return build_relief(cells.data(), width, height, 0, 0, std::move(stairs));
}

void add(Rows& rows, int count, const std::string& row) { rows.insert(rows.end(), static_cast<size_t>(count), row); }

// A hall of 20 x 16 tiles with six tiles of wall on each side.
Rows hall() {
    Rows rows;
    add(rows, 6, std::string(32, '#'));
    add(rows, 16, "######....................######");
    add(rows, 6, std::string(32, '#'));
    return rows;
}

// At a point given in tiles of the room.
float height(const Relief& relief, float column, float row, bool deep = false) {
    return relief.height_at((column + kRim) * kTile, (row + kRim) * kTile, deep);
}

struct Quad {
    int left, right, row;
    std::array<Corner, 4> corners;
};
std::vector<Quad> quads(const Relief& relief, Relief::Pass pass) {
    std::vector<Quad> found;
    for (const Relief::Part& part : relief.parts) {
        if (part.pass != pass) continue;
        for (uint32_t i = part.first; i < part.first + part.count; i++) {
            const Corner* at = &relief.corners[i * 4];
            found.push_back({static_cast<int>(at[1].x) / kTile - kRim, static_cast<int>(at[0].x) / kTile - kRim,
                             static_cast<int>(at[0].y) / kTile - kRim, {at[0], at[1], at[2], at[3]}});
        }
    }
    return found;
}

// How often a pass shows each tile.
std::map<Tile, int> tiles(const Relief& relief, Relief::Pass pass) {
    std::map<Tile, int> shown;
    for (const Quad& quad : quads(relief, pass)) {
        for (int column = quad.left; column < quad.right; column++) shown[{column, quad.row}]++;
    }
    return shown;
}

bool is_inside(const Relief& relief, const Tile& tile) {
    return tile.first >= 0 && tile.second >= 0 && tile.first < relief.width - 2 * kRim && tile.second < relief.height - 2 * kRim;
}

uint32_t red(const Corner& corner) { return corner.colour & 0xff; }
uint32_t green(const Corner& corner) { return corner.colour >> 8 & 0xff; }

// --- Heights ---------------------------------------------------------------------------------------------------------

void test_walls() {
    const Relief relief = build(hall());
    check(relief.indoors && !relief.sky, "a hall is indoors");
    check(height(relief, 16, 14) == 0 && height(relief, 16, 6) == 0, "its floor is level up to the wall");
    check(height(relief, 16, 3) == kWallHeight, "which is as high as walls are");
    bool climbs = true;
    for (int row = 6; row > 3; row--) climbs = climbs && height(relief, 16, static_cast<float>(row)) <= height(relief, 16, static_cast<float>(row - 1));
    check(climbs, "and never lower further back");

    float front = 0;
    for (const float row : {22.0f, 23.0f, 24.0f, 25.0f}) front = std::max(front, height(relief, 16, row));
    check(front > 0 && front <= kWallHeight * 0.35f + 0.001f, "the wall in front of the floor is low, so that it hides nothing");
}

// Like the beam beside a door of the lower floor.
void test_step_in_a_wall() {
    Rows rows = hall();
    for (const size_t row : {11u, 12u}) rows[row] = "######...................#######";
    const Relief stepped = build(rows), straight = build(hall());
    bool same = true;
    for (float row = 6; row < 22; row++) same = same && height(stepped, 30, row) == height(straight, 30, row);
    check(same, "a wall with a step in it stays as high as without");
}

void test_stairs() {
    Rows rows;
    add(rows, 6, std::string(32, '#'));
    add(rows, 6, "######....................######");
    add(rows, 10, "######____________________######");
    add(rows, 6, std::string(32, '#'));
    const Relief relief = build(rows, kCellWall | kCellRoof | kCellCover, {{14 * kTile, 12 * kTile, 4 * kTile, true}});
    check(height(relief, 10, 9) == 0 && height(relief, 10, 18, true) == kLowerFloor, "two floors");
    for (const bool deep : {false, true}) {
        bool climbs = true;
        float last = height(relief, 16, 15.9f, deep);
        check(last < kLowerFloor * 0.9f, "stairs begin on the lower floor");
        for (const float row : {15.0f, 14.0f, 13.0f, 12.0f}) {
            climbs = climbs && height(relief, 16, row, deep) >= last;
            last = height(relief, 16, row, deep);
        }
        check(climbs && last > -0.001f, "and lead up to the other, also for what still counts as being up there");
    }
    check(!quads(relief, Relief::kLower).empty(), "the lower floor is shown");
}

// The upper ends of the rails beside a stair are drawn with the upper floor.
void test_rails() {
    Rows rows;
    add(rows, 6, std::string(32, '#'));
    add(rows, 6, "######....................######");
    add(rows, 1, "######________.__.________######");
    add(rows, 9, "######____________________######");
    add(rows, 6, std::string(32, '#'));
    const Relief relief = build(rows, kCellWall | kCellRoof | kCellCover, {{14 * kTile, 12 * kTile, 4 * kTile, true}});
    int found = 0;
    for (const Quad& quad : quads(relief, Relief::kUpper)) {
        if (quad.row != 12 || quad.right != quad.left + 1 || (quad.left != 14 && quad.left != 17)) continue;
        found++;
        for (const Corner& corner : quad.corners) {
            const float step = height(relief, 16, corner.y / kTile - kRim, true);
            check(std::fabs(corner.z - step) < 0.01f, "a rail goes down with the stair");
        }
    }
    check(found == 2, "both rails are drawn once");
}

void test_outside() {
    const Relief relief = build(hall());
    for (const Tile& at : {Tile{-500, 0}, Tile{0, -500}, Tile{500, 500}}) {
        const float column = static_cast<float>(at.first), row = static_cast<float>(at.second);
        check(height(relief, column, row) == 0 && height(relief, column, row, true) == kLowerFloor, "points outside of the model have a height, too");
    }
    const Relief open = build(Rows(28, std::string(32, '.')), 0);
    check(open.sky && !open.indoors, "without a wall at the back there is the sky");
}

// --- Faces -----------------------------------------------------------------------------------------------------------

void test_tiles() {
    const Relief relief = build(hall());
    for (const auto& [tile, count] : tiles(relief, Relief::kUpper)) {
        check(count == 1 && is_inside(relief, tile), "a tile of the room is drawn once");
    }
    const std::map<Tile, int> upper = tiles(relief, Relief::kUpper);
    bool whole = true;
    for (int row = 6; row < 22; row++) {
        for (int column = 6; column < 26; column++) whole = whole && upper.count({column, row});
    }
    check(whole, "all of the floor is there");
    for (const auto& [tile, count] : tiles(relief, Relief::kUpperRim)) check(!is_inside(relief, tile) && count == 1, "and the rim is around it");
}

void test_ceiling() {
    const Relief relief = build(hall());
    bool ends = true, lit = true;
    for (const Relief::Pass pass : {Relief::kUpper, Relief::kUpperRim, Relief::kRoof}) {
        for (const Quad& quad : quads(relief, pass)) {
            for (const Corner& corner : quad.corners) {
                // The nearest floor is a rectangle from (6, 6) to (26, 22).
                const float column = corner.x / kTile - kRim, row = corner.y / kTile - kRim;
                const float away = std::max({6 - column, column - 26, 6 - row, row - 22, 0.0f});
                if (away >= 5 && green(corner) != 0) ends = false;
                if (away <= 3 && green(corner) != 255) lit = false;
            }
        }
    }
    check(ends, "a room is a stage: its ceiling ends behind the walls");
    check(lit, "but the walls themselves are whole");
    // How far a tile reaches from the floor.
    std::map<Tile, int> whole, ending;
    for (int row = 0; row < 28; row++) {
        for (int column = 0; column < 32; column++) {
            (std::max({6 - column, column - 25, 6 - row, row - 21}) < 4 ? whole : ending)[{column, row}] = 1;
        }
    }
    check(tiles(relief, Relief::kBeyond) == ending, "where it ends it still hides what lies below");
    check(tiles(relief, Relief::kUpper) == whole, "and nothing shines through it");

    // A room whose walls are thin: the ceiling goes on a little past both sides.
    Rows rows;
    add(rows, 3, std::string(32, '#'));
    add(rows, 16, "##............................##");
    add(rows, 3, std::string(32, '#'));
    const Relief thin = build(rows);
    std::set<int> beside;
    for (const auto& [tile, count] : tiles(thin, Relief::kRoof)) {
        if (!is_inside(thin, tile)) beside.insert(tile.first);
    }
    check(beside == std::set<int>{-2, -1, 32, 33}, "beside a room its ceiling goes on for two tiles");
    rows.clear();
    add(rows, 6, std::string(32, '#'));
    add(rows, 4, "######..........................");
    add(rows, 6, std::string(32, '#'));
    const Relief open = build(rows, kCellCover);
    const std::map<Tile, int> roof = tiles(open, Relief::kRoof);
    check(std::none_of(roof.begin(), roof.end(), [](const auto& one) { return one.first.first >= 32; }), "if it has one there");
}

void test_lower_rim() {
    // Water reaches the west edge of the room, the upper floor its east edge.
    const Relief relief = build(Rows(28, "________________................"), 0);
    bool found = false;
    for (const Quad& quad : quads(relief, Relief::kLowerRim)) {
        check(!is_inside(relief, {quad.left, quad.row}) && !is_inside(relief, {quad.right - 1, quad.row}), "the rim lies outside of the room");
        if (quad.left > -1 || quad.right < 0 || quad.row != 10) continue;
        found = true;
        for (const Corner& corner : quad.corners) check(corner.z == kLowerFloor, "and goes on as low as the floor beside it");
    }
    check(found, "the lower floor goes on past the room");
    check(quads(build(Rows(28, std::string(32, '.')), kCellCover), Relief::kLowerRim).empty(), "where there is one");
}

void test_seams() {
    const Relief relief = build(hall());
    std::map<std::pair<float, float>, float> heights;
    bool closed = true;
    for (const Relief::Pass pass : {Relief::kUpper, Relief::kUpperRim}) {
        for (const Quad& quad : quads(relief, pass)) {
            for (const Corner& corner : quad.corners) closed = closed && heights.insert({{corner.x, corner.y}, corner.z}).first->second == corner.z;
        }
    }
    check(closed, "where faces meet they are equally high");
}

void test_platform() {
    Rows rows(10, std::string(32, '_'));
    add(rows, 8, "__________............__________");
    add(rows, 10, std::string(32, '_'));
    const Relief relief = build(rows, 0);
    uint32_t front = 0, before = 255, far = 0;
    for (const Quad& quad : quads(relief, Relief::kLower)) {
        const auto [darkest, brightest] = std::minmax_element(quad.corners.begin(), quad.corners.end(), [](const Corner& a, const Corner& b) { return red(a) < red(b); });
        const auto shows = [&](int column, int row) { return quad.row == row && quad.left <= column && column < quad.right; };
        if (shows(16, 18)) front = red(*brightest);
        if (shows(16, 19)) before = red(*darkest);
        if (shows(0, 22)) far = red(*darkest);
    }
    check(front > 0 && front < 255 * 7 / 10, "the side of a platform is dark");
    check(far == 255, "the floor far from it is not");
    check(before > front, "and an edge shows where the one ends and the other begins");
}

}  // namespace

int main() {
    test_walls();
    test_step_in_a_wall();
    test_stairs();
    test_rails();
    test_outside();
    test_tiles();
    test_ceiling();
    test_lower_rim();
    test_seams();
    test_platform();
    return result();
}
