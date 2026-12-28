// The walls of the arcade show the game's drawing of a house: every piece of a face is the one that belongs there, also where a wall is too short to have it
// (wall_drawing.h), and the top of a wall between two floors is a timber (wall_beams.h). Those of all other houses are built (view_house_rooms.cpp).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/height_map.h"
#include "view/wall_beams.h"
#include "view/wall_faces.h"
#include "view/wall_stones.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr double kHigh = static_cast<double>(kWallHeight);

// A wall between two floors, with one free end or two
struct Case { InnerWall wall; const char* name; };
constexpr Case kCases[] = {{{14, 6, InnerWall::kWest}, "a wall with a free end"}, {{12, 6, InnerWall::kNowhere}, "a wall that stands alone"}};

// The middle of a quad: of its picture and in the room, and where it looks
struct Seen {
    double u = 0, v = 0, x = 0, y = 0, z = 0, across = 0, down = 0;
    explicit Seen(const Corner* quad) {
        for (int i = 0; i < 4; i++) {
            u += static_cast<double>(quad[i].u) / 4;
            v += static_cast<double>(std::fmod(quad[i].v, Relief::kMatter)) / 4;
            x += static_cast<double>(quad[i].x) / 4;
            y += static_cast<double>(quad[i].y) / 4;
            z += static_cast<double>(quad[i].z) / 4;
        }
        across = (static_cast<double>(quad[0].colour & 0xff) - 128) / 127;
        down = (static_cast<double>(quad[0].colour >> 8 & 0xff) - 128) / 127;
    }
};

template <typename Each>
void each_quad(const Relief& relief, Relief::Pass pass, const Each& each) {
    for (const Relief::Part& part : relief.parts) {
        if (part.pass != pass || part.layer != Relief::kSteep) continue;
        for (uint32_t quad = part.first; quad < part.first + part.count; quad++) each(&relief.corners[quad * 4]);
    }
}

bool is_inside(const Corner* quad, double x, double y) {
    // Upper right, upper left, lower left, lower right
    for (int i = 0; i < 4; i++) {
        const Corner &from = quad[i], &to = quad[(i + 1) % 4];
        const double side = static_cast<double>(to.x - from.x) * (y - static_cast<double>(from.y)) - static_cast<double>(to.y - from.y) * (x - static_cast<double>(from.x));
        if (side > 1e-6) return false;
    }
    return true;
}

// The timber is a little higher along its middle.
bool is_beam(const Seen& seen) {
    constexpr double kMostRise = 1.5;
    const bool on_top = seen.z > kHigh - 0.1 && seen.z < kHigh + kMostRise;
    return on_top && seen.u >= static_cast<double>(WallFaces::kRoof) && seen.u < static_cast<double>(WallCourses::kPlain) && seen.v >= WallStones::kLedge;
}

// Whether the last thing that lies on a wall's top there is a piece of a beam
bool has_beam(const Relief& relief, double x, double y) {
    bool has = false;
    each_quad(relief, Relief::kRoof, [&](const Corner* quad) {
        const Seen seen(quad);
        if (seen.u >= static_cast<double>(WallFaces::kRoof) && seen.z > kHigh - 0.1 && is_inside(quad, x, y)) has = is_beam(seen);
    });
    return has;
}

// Which piece of a wall a face should show there, as the first of its two marks
int wanted(const Walls& walls, const Seen& seen) {
    int deep = 0;
    while (deep + 1 < Walls::kDeep && seen.z > kHigh * walls.part_of(deep + 1)) deep++;
    const int side = std::fabs(seen.across) < 0.5 ? WallMark::kNorth : seen.across > 0 ? WallMark::kWest : WallMark::kEast;
    return WallMark::kStraight + side * 6 + (Walls::kDeep - 1 - deep) * 2;
}

// The corner of a wall at its foot, as the sheet has it from this column of a block on. It is three tiles wide, and more than that of the model.
void draw_corner(Room& room, int kind, int column, int foot, int first) {
    for (int i = 0; i < 9; i++) room.at(Map::kWalls, column + i % 3, foot - 2 + i / 3) = sheet_tile(left_of(kind) + first + i % 3, top_of(kind) + i / 3);
}

void test_faces() {
    for (int kind = kWallKinds; kind < kWallKinds + kHouseKinds; kind++) {
        for (const Case& one : kCases) {
            Room room = make_hall(kind, false);
            room.arcade = true;
            add_wall(room, kind, one.wall);
            const std::string name = "house " + std::to_string(kind - kWallKinds) + ", " + one.name;
            // Something stands before it, near its end.
            const int covered = one.wall.left() + one.wall.wide - 4, foot = one.wall.top() + one.wall.tall - 1;
            room.at(Map::kDecor, covered, foot) = sheet_tile(62, 82);
            if (one.wall.from != InnerWall::kWest) draw_corner(room, kind, one.wall.left(), foot, 14);
            draw_corner(room, kind, one.wall.left() + one.wall.wide - 3, foot, 11);
            constexpr int kInside = kHallRoof + kHallWall;
            draw_corner(room, kind, kHallRoof, kInside - 1, 0);
            const BuiltHall built(room);
            check(built.cells.grid.wall_kind == -1 && built.cells.grid.beam == sheet_tile(left_of(kind) + 9, top_of(kind) + 4), name + ": its walls are those of a house");
            int faces = 0, wrong = 0, borrowed = 0, cut = 0, corners = 0;
            each_quad(built.relief, Relief::kUpper, [&](const Corner* quad) {
                const Seen seen(quad);
                const double highest = static_cast<double>(std::max({quad[0].z, quad[1].z, quad[2].z, quad[3].z}));
                if (seen.u >= static_cast<double>(WallFaces::kRoof) || highest <= Walls::kLowRise + 1 || std::max(std::fabs(seen.across), seen.down) < 0.5) return;
                if (seen.x < one.wall.left() * kTile && seen.down > 0.5 && seen.y > one.wall.top() * kTile) return;  // this hall has no joints of walls
                const int column = static_cast<int>(seen.u / kTile), row = static_cast<int>(seen.v / kTile);
                const int mark = Sheet::wall_mark(room.at(Map::kWalls, column, row), false), should_be = wanted(*built.relief.walls, seen);
                faces++;
                corners += column < kInside && row < kInside;
                wrong += (mark < should_be || mark >= should_be + 2) && (column >= kInside || row >= kInside);
                borrowed += column == covered && row == foot && std::fabs(seen.x - seen.u) > 1;
                // Where the next piece is from somewhere else the edge of one is left out, and that is a small step in the drawing.
                const auto [low, high] = std::minmax_element(quad, quad + 4, [&](const Corner& a, const Corner& b) { return std::fabs(seen.across) < 0.5 ? a.v < b.v : a.u < b.u; });
                const double deep = std::fabs(static_cast<double>(std::fabs(seen.across) < 0.5 ? high->v - low->v : high->u - low->u));
                const bool inner = seen.x > one.wall.left() * kTile && seen.x < (one.wall.left() + one.wall.wide) * kTile && seen.y > one.wall.top() * kTile && seen.y < (foot + 1) * kTile;
                cut += inner && highest < kHigh - 0.1 && deep < kTile - 0.01 && !(column == covered && row >= foot - 1);
            });
            check(faces > 200 && wrong == 0, name + ": every piece of its faces is the one that belongs there, but for " + std::to_string(wrong) + " of " + std::to_string(faces));
            check(borrowed == 0, name + ": what stands before a wall is seen in its own place only");
            check(corners == 4, name + ": a corner of the room keeps its own drawing, in " + std::to_string(corners) + " pieces");
            check(cut == 0, name + ": the wall between the floors goes on from its foot to its top without a step, but for " + std::to_string(cut) + " pieces");
        }
    }
}

// South of a floor one looks down on the wall. What is as low as the floor there counts as one for the shadows (room_shade.h), so no joint is.
void test_low_walls() {
    constexpr int kFoot = (kHallSize - kHallRoof - kHallWall) * kTile, kBeside = (kHallRoof + 2 * kHallWall) * kTile;
    constexpr float kLow = 1;
    for (int kind = kWallKinds; kind < kWallKinds + kHouseKinds; kind++) {
        const BuiltHall built(make_hall(kind, false));
        RoomHeights heights;
        heights.begin(built.relief, built.cells.grid, {0, 0, kHallSize * kTile, kHallSize * kTile});
        int places = 0, low = 0;
        for (int y = kFoot + 1; y < kFoot + kHallWall * kTile; y++) {
            for (int x = kBeside; x < kHallSize * kTile - kBeside; x++, places++) low += heights.upper.at(x + 0.5, y + 0.5) <= kLow;
        }
        check(low == 0, "house " + std::to_string(kind - kWallKinds) + ": no joint south of a floor is as low as that, but for " + std::to_string(low) + " places of " + std::to_string(places));
    }
}

// From one end to the other, and to the crown of the wall that it meets, whose pale edge goes on there
void test_beams() {
    constexpr double kFace = Walls::kAside, kStep = 0.93;
    for (int kind = kWallKinds; kind < kWallKinds + kHouseKinds; kind++) {
        for (const Case& one : kCases) {
            Room room = make_hall(kind, false);
            room.arcade = true;
            add_wall(room, kind, one.wall);
            const BuiltHall built(room);
            const std::string name = "house " + std::to_string(kind - kWallKinds) + ", " + one.name;
            const bool meets = one.wall.from == InnerWall::kWest;
            const double west = one.wall.left() * kTile + (meets ? -kFace : kFace), east = (one.wall.left() + one.wall.wide) * kTile - kFace;
            const double north = (one.wall.top() + Walls::kDeep) * kTile, south = (one.wall.top() + one.wall.tall - 1) * kTile;
            int bare = 0;
            for (double y = north + 0.11; y < south; y += kStep) {
                for (double x = west + 0.13; x < east; x += kStep) bare += !has_beam(built.relief, x, y);
            }
            check(bare == 0, name + ": its top is a timber, but for " + std::to_string(bare) + " places");
            // One pixel of its picture is one of the room, along the wall or around its end, but for the edge of the other wall.
            int stretched = 0, joints = 0;
            each_quad(built.relief, Relief::kRoof, [&](const Corner* quad) {
                if (!is_beam(Seen(quad))) return;
                const auto far = [&](int corner, float Corner::* way) { return std::fabs(static_cast<double>(quad[corner].*way - quad[0].*way)); };
                bool as_drawn = true, turned = true, flat = true;
                for (int i = 1; i < 4; i++) {
                    const double x = far(i, &Corner::x), y = far(i, &Corner::y), u = far(i, &Corner::u), v = far(i, &Corner::v);
                    as_drawn = as_drawn && std::fabs(x - u) < 0.01 && std::fabs(y - v) < 0.01;
                    turned = turned && std::fabs(x - v) < 0.01 && std::fabs(y - u) < 0.01;
                    flat = flat && v < 0.01;
                }
                stretched += !as_drawn && !turned && !flat;
                joints += !as_drawn && !turned && flat;
            });
            check(stretched == 0 && joints == (meets ? 2 : 0), name + ": it lies there as it is drawn, but for " + std::to_string(stretched) + " pieces, and the other wall goes on over it with " + std::to_string(joints));
            const double middle = (north + south) / 2 + 0.2;
            check(!has_beam(built.relief, west - 1, middle) && !has_beam(built.relief, east + 1, middle) && !has_beam(built.relief, (west + east) / 2, kHallRoof * kTile + 1), name + ": and nothing else is");
        }
    }
    Room room = make_hall(0, false);
    add_wall(room, 0, kCases[0].wall);
    const BuiltHall built(room);
    check(built.cells.grid.beam == 0 && !has_beam(built.relief, (kCases[0].wall.left() + 6) * kTile, (kCases[0].wall.top() + 4) * kTile), "the walls of a castle have none");
}

// The picture is that of two tiles, again and again. Its margins go on with it, and what lies around it stays.
void test_picture() {
    constexpr int kColumn = 110, kRow = 80, kMargin = WallStones::kMargin, kWidth = Sheet::kColumns * kTile, kHeight = Sheet::kRows * kTile;
    constexpr uint8_t kBefore = 7;
    Pixels sheet{kWidth, kHeight, std::vector<uint8_t>(static_cast<size_t>(kWidth * kHeight * 4), 255)};
    for (int at = 0; at < kWidth * kHeight; at++) {
        sheet.rgba[static_cast<size_t>(at * 4)] = static_cast<uint8_t>(100 + at % kWidth % (4 * kTile));
        sheet.rgba[static_cast<size_t>(at * 4 + 1)] = static_cast<uint8_t>(100 + at / kWidth % (4 * kTile));
    }
    TilePictures pictures;
    pictures.read(sheet, Sheet::kColumns);
    Pixels stones{WallStones::kWidth, WallStones::kHeight, std::vector<uint8_t>(static_cast<size_t>(WallStones::kWidth * WallStones::kHeight * 4), kBefore)};
    paint_beam(pictures, sheet_tile(kColumn, kRow), stones);
    const auto at = [&](int x, int y) { return &stones.rgba[static_cast<size_t>(((WallStones::kLedge + y + kMargin) * stones.width + x + kMargin) * 4)]; };
    int wrong = 0;
    for (int y = -kMargin; y < kTile + kMargin - 1; y++) {
        for (int x = -kMargin; x < WallStones::kSide + kMargin; x++) {
            const int from = (kRow * kTile + std::clamp(y, 0, kTile - 1)) * kWidth + kColumn * kTile + (x + 2 * kTile) % (2 * kTile);
            wrong += !std::equal(at(x, y), at(x, y) + 4, &sheet.rgba[static_cast<size_t>(from * 4)]);
        }
    }
    check(wrong == 0, "the picture of a beam has " + std::to_string(wrong) + " wrong pixels");
    check(at(0, -kMargin - 1)[0] == kBefore && at(0, WallStones::colour(WallStones::kOfEdges).y - WallStones::kLedge)[0] == kBefore, "what lies above and below it stays");
}

}  // namespace

int main() {
    test_faces();
    test_low_walls();
    test_beams();
    test_picture();
    return result();
}
