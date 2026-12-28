// Where rough rock slopes down to the lower floor of a room (Walls::slope_down): the same bank all around it, as wide as the game draws it, but upright beside a door, in
// front of a narrow ledge and around a floor that has only a ring of rock. Lava in such a ring lies in a pit (lava_banks.h). Small rooms that are drawn as text.
#include <algorithm>
#include <cmath>
#include <string>
#include <tuple>
#include <vector>

#include "system_checks.h"
#include "view/lava_banks.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/wall_courses.h"
#include "view/walls.h"

using namespace beyond;

namespace {

using Rows = std::vector<std::string>;

constexpr int kMasonry = 0, kRubble = 3;  // kinds of walls: hewn blocks, and lumps

// '#' is a wall, and a ceiling where nothing else is near, '.' the upper floor, '%' the wall around the lower one, '_' that floor, and 'D' a way through the wall. The rim goes
// on with what the room has at its edge.
CellGrid read(const Rows& rows, int kind) {
    CellGrid grid;
    const int columns = static_cast<int>(rows[0].size()), lines = static_cast<int>(rows.size());
    const auto is_ceiling = [&](int column, int row) {
        for (int i = 0; i < 49; i++) {
            const int x = std::clamp(column + i % 7 - 3, 0, columns - 1), y = std::clamp(row + i / 7 - 3, 0, lines - 1);
            if (rows[static_cast<size_t>(y)][static_cast<size_t>(x)] != '#') return false;
        }
        return true;
    };
    grid.width = columns + 2 * kRim, grid.height = lines + 2 * kRim, grid.wall_kind = kind;
    for (int row = -kRim; row < lines + kRim; row++) {
        for (int column = -kRim; column < columns + kRim; column++) {
            const int across = std::clamp(column, 0, columns - 1), down = std::clamp(row, 0, lines - 1);
            const char what = rows[static_cast<size_t>(down)][static_cast<size_t>(across)];
            unsigned cell = across == column && down == row ? kCellInner : 0;
            if (what == '#') cell |= kCellWall | kCellCover | kCellUnder;
            if (is_ceiling(across, down)) cell |= kCellRoof | kCellAbove;
            if (what == '.') cell |= kCellCover;
            if (what == '_' || what == '%' || what == 'D') cell |= kCellBed;
            if (what == '%') cell |= kCellUnder;
            if (what == 'D') cell |= kCellWay;
            grid.cells.push_back(static_cast<uint16_t>(cell));
        }
    }
    return grid;
}

// An upper floor in the west, and in the east a lower one with a ledge around it that is so many tiles wide
Rows make_room(int ledge, bool with_door = false) {
    Rows rows;
    const std::string wall(6, '#'), upper(6, '.');
    for (int row = 0; row < 28; row++) {
        if (row < 6 || row > 21) {
            rows.push_back(std::string(32, '#'));
        } else {
            const bool in_ledge = row < 6 + ledge || row > 21 - ledge;
            const std::string side(static_cast<size_t>(ledge), '%');
            rows.push_back(wall + upper + (in_ledge ? std::string(14, '%') : side + std::string(static_cast<size_t>(14 - 2 * ledge), '_') + side) + wall);
        }
        if (with_door && (row == 7 || row == 8)) rows.back().replace(18, 2, "DD");
    }
    return rows;
}

double pixels(double tiles) { return (tiles + kRim) * kTile; }

// A face of the relief as one looks straight down on it
struct Face {
    const Corner* at;
    float left, top, right, bottom, low, high;

    explicit Face(const Corner* corners) : at(corners) {
        std::tie(left, right) = std::minmax({at[0].x, at[1].x, at[2].x, at[3].x});
        std::tie(top, bottom) = std::minmax({at[0].y, at[1].y, at[2].y, at[3].y});
        std::tie(low, high) = std::minmax({at[0].z, at[1].z, at[2].z, at[3].z});
    }
    bool covers(double x, double y) const {
        if (x < static_cast<double>(left) || x > static_cast<double>(right) || y < static_cast<double>(top) || y > static_cast<double>(bottom)) return false;
        for (const int half : {1, 2}) {
            int with = 0, against = 0;
            const Corner* const of[3] = {at, at + half, at + half + 1};
            for (int i = 0; i < 3; i++) {
                const Corner &a = *of[i], &b = *of[(i + 1) % 3];
                const double side = static_cast<double>(b.x - a.x) * (y - static_cast<double>(a.y)) - static_cast<double>(b.y - a.y) * (x - static_cast<double>(a.x));
                with += side >= -0.01, against += side <= 0.01;
            }
            if (with == 3 || against == 3) return true;
        }
        return false;
    }
};

int depth_at(const Relief& relief, int column, int row) { return relief.below->slopes(column + kRim, row + kRim) ? relief.below->tile(column + kRim, row + kRim).depth : 0; }
int count_slopes(const Relief& relief) {
    int all = 0;
    for (int i = 0; i < relief.below->width() * relief.below->height(); i++) all += relief.below->slopes(i % relief.below->width(), i / relief.below->width());
    return all;
}

void check_where_it_slopes() {
    const Relief relief = build_relief(read(make_room(3), kRubble), {}, false);
    check(relief.below && !relief.tall, "the room has two floors");
    if (!relief.below) return;
    for (int i = 0; i < 3; i++) {
        check(depth_at(relief, 18, 8 - i) == i + 1 && depth_at(relief, 14 - i, 13) == i + 1 && depth_at(relief, 23 + i, 13) == i + 1, "it slopes over all of the ledge, " + std::to_string(i + 1) + " from the floor");
        check(depth_at(relief, 14 - i, 8 - i) == i + 1 && depth_at(relief, 14, 8 - i) == i + 1 && depth_at(relief, 23 + i, 8) == i + 1, "and in the corners two of these slopes meet");
    }
    check(depth_at(relief, 18, 5) == 0 && depth_at(relief, 11, 13) == 0 && depth_at(relief, 18, 9) == 0, "but neither under the wall nor under a floor");
    check(count_slopes(build_relief(read(make_room(3), kMasonry), {}, false)) == 0, "hewn blocks stand upright");
    check(count_slopes(build_relief(read(make_room(2), kRubble), {}, false)) == 0, "and so does rock with a narrow ledge");
}

void check_beside_a_door() {
    const Relief relief = build_relief(read(make_room(3, true), kRubble), {}, false);
    if (!relief.below) return check(false, "a room with a door has two floors");
    const auto is_door = [&](int column, int row) { return relief.below->tile(column + kRim, row + kRim).door; };
    check(is_door(18, 7) && is_door(19, 7), "a door leads out of the lower floor");
    int upright = 0;
    for (int row = 6; row < 9; row++) {
        for (const int column : {17, 20}) upright += depth_at(relief, column, row) == 0;
    }
    check(upright == 6, "the wall beside it stands upright");
    check(depth_at(relief, 15, 7) == 2 && depth_at(relief, 22, 7) == 2 && depth_at(relief, 24, 13) == 2, "and slopes further away from it");
}

// A ring of rock in the middle of a lower floor, with so much of that inside of it
Rows make_ring(int rock = 3) {
    Rows rows;
    const auto side = static_cast<size_t>(rock);
    for (int row = 0; row < 34; row++) {
        std::string line = row < 6 || row > 27 ? std::string(40, '#') : std::string(6, '#') + "......" + std::string(22, '_') + std::string(6, '#');
        if (row > 9 && row < 24) line.replace(16, 14, "%%%%%%%%%%%%%%");
        if (row > 9 + rock && row < 24 - rock) line.replace(16 + side, 14 - 2 * side, std::string(14 - 2 * side, '_'));
        rows.push_back(line);
    }
    return rows;
}

void check_a_ring() {
    const Relief relief = build_relief(read(make_ring(), kRubble), {}, false);
    if (!relief.below) return check(false, "a room with a ring has two floors");
    int slopes = 0, rock = 0;
    for (int row = 10; row < 24; row++) {
        for (int column = 16; column < 30; column++) slopes += depth_at(relief, column, row) > 0, rock += relief.below->kind(column + kRim, row + kRim) == Walls::kHigh;
    }
    check(rock > 40 && slopes == 0, "a ring of rock with floor on both sides stands upright");
}

// Where the game has lava in a room of such rows
std::vector<LavaPit> pits_of(const Rows& rows, const CellGrid& grid, int left, int top, int right, int bottom) {
    const int columns = static_cast<int>(rows[0].size()), lines = static_cast<int>(rows.size());
    std::vector<uint32_t> lava(static_cast<size_t>(columns * lines));
    for (int row = top; row < bottom; row++) std::fill_n(lava.begin() + row * columns + left, right - left, 1u);
    RoomTiles tiles;
    tiles.columns = columns, tiles.rows = lines;
    tiles.maps[RoomTiles::kLava] = {lava.data(), columns, lines};
    return find_lava_pits(tiles, grid);
}

// The same ring with lava inside of it: rock that falls to that from the floor around both, and that has a hole there.
void check_a_pit() {
    const Rows rows = make_ring();
    CellGrid grid = read(rows, kRubble);
    grid.x = grid.y = -kRim * kTile;
    // Stones take their colours from the drawing, so it has a wall everywhere.
    for (int i = 0; i < grid.width * grid.height; i++) grid.walls[CellGrid::kLower].push_back(static_cast<uint8_t>(WallMark::kStraight + i / grid.width % 3 * 2 + i % grid.width % 2));
    grid.pits = pits_of(rows, grid, 19, 13, 27, 21);
    check(grid.pits.size() == 1, "lava with rock on all of its sides lies in a pit");
    if (grid.pits.size() != 1) return;
    const LavaPit& pit = grid.pits[0];
    check(pit.left == 19 * kTile && pit.top == 13 * kTile && pit.right == 27 * kTile && pit.bottom == 21 * kTile, "which is as large as it is there");
    check(pit.height_at(23 * kTile, 17 * kTile) == static_cast<double>(kLavaFloor) && pit.height_at(16 * kTile, 17 * kTile) == static_cast<double>(kLowerFloor) &&
              std::fabs(pit.height_at(17.5 * kTile, 11.5 * kTile) - static_cast<double>(kLavaFloor + kLowerFloor) / 2) < 0.01, "and from there on its rock rises evenly to the floor");
    const Relief relief = build_relief(grid, {}, false);
    if (!relief.below) return check(false, "a room with a pit has two floors");
    int stands = 0;
    for (int row = 10; row < 24; row++) {
        for (int column = 16; column < 30; column++) stands += relief.below->kind(column + kRim, row + kRim) != Walls::kOpen;
    }
    check(stands == 0, "nothing stands around it");
    check(relief.height_at(23 * kTile, 17 * kTile, true) == static_cast<double>(kLowerFloor), "who flies over it stays as high as over the floor");
    std::vector<Face> rock;
    int floors = 0, outside = 0;
    const auto is_in = [&](double x, double y) { return pit.has(x, y); };
    for (const Relief::Part& part : relief.parts) {
        for (size_t quad = part.first; quad < part.first + part.count && part.pass == Relief::kLower; quad++) {
            const Face face(&relief.corners[quad * 4]);
            const double x = static_cast<double>(face.left + face.right) / 2, y = static_cast<double>(face.top + face.bottom) / 2;
            const bool is_stone = face.at->u >= WallCourses::kPlain;
            if (face.high < kLowerFloor + 0.01f && face.low > kLowerFloor - 0.01f && !is_stone) floors += is_in(x, y);
            if (is_stone) rock.push_back(face);
            if (face.low > kLowerFloor - 0.5f) continue;
            outside += pit.from_lava(x, y) > LavaPit::kBank + 5 || face.high > kLowerFloor + 5 || face.low < kLavaFloor - 8;
        }
    }
    check(floors == 0, "there is no floor over it");
    check(outside == 0, std::to_string(outside) + " stones of its rock lie elsewhere");
    const auto burnt = std::count_if(rock.begin(), rock.end(), [](const Face& face) { return std::fabs(face.at->u - WallCourses::kPlain - WallCourses::kRoof - 9.5f) < 1.5f; });
    check(burnt * 2 > static_cast<long>(rock.size()), std::to_string(burnt) + " of " + std::to_string(rock.size()) + " of its faces have the colours of burnt rock, by which the shaders know them");
    int open = 0, over = 0, places = 0;
    for (double y = pit.top - LavaPit::kBank + 1; y < pit.bottom + LavaPit::kBank - 1; y += 1.7) {
        for (double x = pit.left - LavaPit::kBank + 1; x < pit.right + LavaPit::kBank - 1; x += 1.7) {
            const bool covered = std::any_of(rock.begin(), rock.end(), [&](const Face& face) { return face.covers(x, y); });
            places++, open += !covered && pit.from_lava(x, y) > 0.5, over += covered && pit.from_lava(x, y) == 0 && std::min({x - pit.left, pit.right - x, y - pit.top, pit.bottom - y}) > 12;
        }
    }
    check(places > 2000 && open == 0, std::to_string(open) + " of " + std::to_string(places) + " places of its rock are open");
    check(over == 0, "and " + std::to_string(over) + " places of the lava have a stone over them");
    // It is nature's rock, and nothing that somebody has laid: its edge is no line.
    std::vector<double> reach;
    for (double y = pit.top + 12; y < pit.bottom - 12; y += 1) {
        double x = pit.left - 8;
        while (x < pit.left + 14 && std::any_of(rock.begin(), rock.end(), [&](const Face& face) { return face.covers(x, y); })) x += 0.5;
        reach.push_back(x - pit.left);
    }
    const auto [least, most] = std::minmax_element(reach.begin(), reach.end());
    size_t longest = 0, same = 0;
    for (size_t i = 1; i < reach.size(); i++) longest = std::max(longest, same = std::fabs(reach[i] - reach[i - 1]) < 0.3 ? same + 1 : 0);
    check(*most - *least > 3 && *least > -1 && longest < 14, "its boulders reach unevenly over the lava, some " + std::to_string(*most - *least) + " further than others, and " + std::to_string(longest) + " pixels of that edge are straight");
}

void check_other_lava() {
    const auto count = [](const Rows& rows, int kind, int left, int top, int right, int bottom) { return pits_of(rows, read(rows, kind), left, top, right, bottom).size(); };
    const Rows ring = make_ring();
    check(count(ring, kMasonry, 19, 13, 27, 21) == 0, "hewn stone does not fall away to lava");
    check(count(make_ring(2), kRubble, 18, 12, 28, 22) == 0, "neither does a narrow ring");
    check(count(ring, kRubble, 19, 13, 26, 21) == 0, "nor one that is not full of it");
    Rows open = ring, under = ring;
    open[17].replace(16, 3, "___");
    under[11].replace(20, 3, "...");
    check(count(open, kRubble, 19, 13, 27, 21) == 0 && count(under, kRubble, 19, 13, 27, 21) == 0, "nor one with a gap, nor one with the upper floor over it");
}

void check_its_heights() {
    const Relief relief = build_relief(read(make_room(3), kRubble), {}, false);
    if (!relief.below) return;
    const Walls& walls = *relief.below;
    struct Way {
        const char* name;
        double column, row, across, down;  // from the foot up
    };
    for (const Way& way : {Way{"north", 18.5, 9, 0, -1}, Way{"west", 15, 13.5, -1, 0}, Way{"east", 23, 13.5, 1, 0}}) {
        double last = -1, last_z = walls.base() - 1, moved = 0;
        bool rises = true, stands = true;
        for (double far = 0.1; far < 3; far += 0.2) {
            const double x = pixels(way.column + way.across * far), y = pixels(way.row + way.down * far), high = walls.height_at(x, y);
            rises = rises && high >= last;
            last = high;
            Walls::Place place{};
            if (!walls.find_place(x, y, place)) {
                stands = false;
                continue;
            }
            moved = std::max({moved, std::fabs(place.x - x), std::fabs(place.y - y)});
            stands = stands && place.z > last_z && std::fabs(place.z - (walls.base() + walls.high() * far / 3)) < 1;
            last_z = place.z;
        }
        check(rises && last > walls.high() * 0.7 && walls.height_at(pixels(way.column + way.across * 0.1), pixels(way.row + way.down * 0.1)) < walls.high() * 0.3, std::string(way.name) + ": it rises from the lower floor to the upper one");
        check(stands && moved < 0.01, std::string(way.name) + ": and has everything where the game draws it");
    }
}

// As one looks down on it no place is open, nothing lies over the ledge's edge, and hardly anything over the upper floor.
void check_its_faces() {
    for (const int kind : {3, 9, 10}) {
        const std::string name = "kind " + std::to_string(kind) + ": ";
        const Relief relief = build_relief(read(make_room(3), kind), {}, false);
        if (!relief.below) return check(false, name + "two floors");
        std::vector<Face> faces;
        int over = 0, before = 0;
        for (size_t i = 0; i < relief.corners.size(); i += 4) {
            const Corner* const at = &relief.corners[i];
            const Face face(at);
            const float high = face.high, low = face.low;
            const auto is_between = [](float from, float to, double first, double last) { return static_cast<double>(to) > pixels(first) + 1 && static_cast<double>(from) < pixels(last) - 1; };
            if (high > 10 || low < -30 || !is_between(face.left, face.right, 12, 26) || !is_between(face.top, face.bottom, 6, 19)) continue;
            faces.push_back(face);
            over += high > 3 && static_cast<double>(face.top) > pixels(6) + 2 && static_cast<double>(face.left) > pixels(12) + 2 && static_cast<double>(face.right) < pixels(26) - 2;
            // The upper floor's picture lies over all of the lower one, and shows nothing there.
            const bool is_stone = at[0].u >= WallCourses::kPlain, is_before = is_stone && low > -21 && is_between(face.left, face.right, 15.5, 22.5) && is_between(face.top, face.bottom, 9.5, 18.5);
            if (is_before && before++ < 3) std::printf("%sbefore it, from %.1f, %.1f to %.1f, %.1f tiles, %.1f to %.1f high\n", name.c_str(), static_cast<double>(face.left) / kTile - kRim, static_cast<double>(face.top) / kTile - kRim, static_cast<double>(face.right) / kTile - kRim, static_cast<double>(face.bottom) / kTile - kRim, static_cast<double>(low), static_cast<double>(high));
        }
        int open = 0, places = 0;
        for (double y = pixels(6) + 1; y < pixels(19) - 1; y += 1.7) {
            for (double x = pixels(12) + 1; x < pixels(26) - 1; x += 1.7) {
                const bool is_floor = x > pixels(15) && x < pixels(23) && y > pixels(9);
                if (is_floor) continue;
                places++;
                if (std::none_of(faces.begin(), faces.end(), [&](const Face& face) { return face.covers(x, y); }) && open++ == 0) std::printf("%sopen at %.1f, %.1f tiles\n", name.c_str(), x / kTile - kRim, y / kTile - kRim);
            }
        }
        check(places > 2000 && open == 0, name + std::to_string(open) + " of " + std::to_string(places) + " places of the bank are open");
        check(over == 0, name + "no stone of it stands out of the upper floor");
        check(before == 0, name + "and none lies on the lower one");
    }
}

}  // namespace

int main() {
    check_where_it_slopes();
    check_beside_a_door();
    check_a_ring();
    check_a_pit();
    check_other_lava();
    check_its_heights();
    check_its_faces();
    return result();
}
