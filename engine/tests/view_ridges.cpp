// The tops of walls that stand between two floors (wall_ridges.h), in a hall of every kind of dungeon: they are closed, and what closes them lies in
// the middle, or plain stone where stones are laid smoothly. And the crowns of low ones.
#include <algorithm>
#include <cmath>
#include <string>

#include "system_checks.h"
#include "view/height_map.h"
#include "view/room_shade.h"
#include "view/wall_courses.h"
#include "view/wall_ridges.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr double kHigh = static_cast<double>(kWallHeight);

// Whether the walls of a kind have such tops: caves and mines are of rock.
bool has_ridges(int kind) { return wall_style(kind, WallPart::kUpper).count > 0 && !is_crag(kind); }
// Whether nothing rises over the crowns. No floor of the castle has a bar between two of them, and in the middle of a thick wall lies nothing where no line goes around the room.
bool is_level(int kind, bool thick) { return has_plain_tops(kind) || (thick ? !has_outer_line(kind) : kind == 0 || kind == 11 || kind == kLastWalls); }

// How high the highest thing is that stands on the upper floor there
double highest_at(const Relief& relief, double x, double y) {
    double highest = -100;
    for (const Relief::Part& part : relief.parts) {
        if (part.layer < Relief::kFoot) continue;
        for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
            const Corner* const corners = &relief.corners[quad * 4];
            for (int half = 0; half < 2; half++) {
                const Corner &a = corners[0], &b = corners[half ? 2 : 1], &c = corners[half ? 3 : 2];
                const auto side = [](const Corner& from, const Corner& to, double at_x, double at_y) {
                    return static_cast<double>(to.x - from.x) * (at_y - static_cast<double>(from.y)) - static_cast<double>(to.y - from.y) * (at_x - static_cast<double>(from.x));
                };
                const double all = side(a, b, static_cast<double>(c.x), static_cast<double>(c.y));
                if (std::abs(all) < 1e-6) continue;
                const double of_a = side(b, c, x, y) / all, of_b = side(c, a, x, y) / all, of_c = 1 - of_a - of_b;
                if (std::min({of_a, of_b, of_c}) < 0) continue;
                highest = std::max(highest, of_a * static_cast<double>(a.z) + of_b * static_cast<double>(b.z) + of_c * static_cast<double>(c.z));
            }
        }
    }
    return highest;
}

struct Profile { double lowest = 1000, middle = 0, highest = -1000; };

// Straight across the top of a wall, from the crown of its western side to that of its eastern one
Profile across(const Relief& relief, const InnerWall& wall, double y) {
    constexpr double kFace = Walls::kAside + 2, kStep = 0.7;
    const double left = wall.left() * kTile, right = left + wall.wide * kTile;
    Profile found;
    for (double x = left + kFace; x < right - kFace; x += kStep) {
        const double here = highest_at(relief, x, y);
        found.lowest = std::min(found.lowest, here);
        found.highest = std::max(found.highest, here);
    }
    found.middle = highest_at(relief, (left + right) / 2 + 0.3, y);
    return found;
}

void test_tops() {
    constexpr double kRises = 2.5, kMost = 6.5, kEven = 0.1, kCrown = 1.2, kHeads = 1.8;  // the last: so much a crown may stand out, and the heads of rocks
    struct Wall { InnerWall wall; const char* name; bool is_thick; };
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!has_ridges(kind)) continue;
        for (const Wall& one : {Wall{{6, 12, InnerWall::kNorth}, "a wall between two floors", false}, Wall{{9, 12, InnerWall::kNorth}, "a thick one", true}, Wall{{12, 12, InnerWall::kNowhere}, "a block in the middle of a hall", true}}) {
            Room room = make_hall(kind, false);
            add_wall(room, kind, one.wall);
            const BuiltHall built(room);
            const std::string name = "kind " + std::to_string(kind) + ", " + one.name;
            for (const double part : {0.45, 0.55, 0.65}) {
                const Profile top = across(built.relief, one.wall, (one.wall.top() + one.wall.tall * part) * kTile + 0.4);
                check(top.lowest > kHigh - kEven, name + ": it is closed, its lowest place is " + std::to_string(top.lowest) + " high");
                if (is_level(kind, one.is_thick)) {
                    check(top.middle > kHigh && top.highest < kHigh + (kind == 10 ? kHeads : kCrown), name + ": its middle is level with its crowns, at " + std::to_string(top.middle) + ", and nothing rises over " + std::to_string(top.highest));
                    continue;
                }
                check(top.middle > kHigh + kRises && top.highest < kHigh + kMost, name + ": its middle rises over its crowns, to " + std::to_string(top.middle) + " and at most " + std::to_string(top.highest));
            }
        }
    }
}

// Behind the top of a wall from west to east nobody sees what looks to the north. Its edge is as high from one corner to the other, and it goes no
// further than those.
void test_rims() {
    constexpr double kAlong = 3, kOnIt = 0.8, kLedge = 1, kEven = 0.05, kOutside = 4;
    constexpr InnerWall kWall{14, 6, InnerWall::kWest};
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!has_ridges(kind)) continue;
        Room room = make_hall(kind, false);
        add_wall(room, kind, kWall);
        const BuiltHall built(room);
        const WallLedge ledge = wall_ledge(kind, Walls::kAside);
        const double y = (kWall.top() + kHallWall) * kTile + kOnIt, west = kWall.left() * kTile - ledge.from, east = (kWall.left() + kWall.wide) * kTile - ledge.from;
        double lowest = 1000, highest = 0;
        for (double x = west + kAlong; x < east - kAlong; x += kAlong) {
            const double here = highest_at(built.relief, x, y);
            lowest = std::min(lowest, here);
            highest = std::max(highest, here);
        }
        const std::string found = "kind " + std::to_string(kind) + ": the northern edge of a top is " + std::to_string(lowest) + " to " + std::to_string(highest) + " high";
        check(lowest > kHigh + kLedge - kEven && highest < kHigh + kLedge + kEven, found);
        check(highest_at(built.relief, east + kOutside, y) < kHigh, "kind " + std::to_string(kind) + ": and ends with it");
    }
}

// So it is where a wall comes out of the corner of a wider one, whose level row reaches further to the south. There it goes on up to the outer side of that.
void test_long_rims() {
    constexpr double kAlong = 1, kOnIt = 0.8, kLedge = 1, kEven = 0.05, kOutside = 4, kBroken = 1.5;
    constexpr InnerWall kCorner{12, kHallSize - InnerWall::kInside, InnerWall::kWest}, kWall{20, 2 * kHallWall, InnerWall::kWest};
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!has_ridges(kind)) continue;
        Room room = make_hall(kind, false);
        add_wall(room, kind, kWall);
        add_wall(room, kind, kCorner);
        const BuiltHall built(room);
        const WallLedge ledge = wall_ledge(kind, Walls::kAside);
        const int row = kWall.top() + kHallWall, first = kCorner.left() + kCorner.wide - kHallWall, last = kWall.left() + kWall.wide - kHallWall;
        const double west = first * kTile + Walls::kCut + kBroken, east = (kWall.left() + kWall.wide) * kTile - ledge.from, y = row * kTile + kOnIt;
        double lowest = 1000, highest = 0;
        for (double x = west + 0.1; x < east - 3 * kAlong; x += kAlong) {
            const double here = highest_at(built.relief, x, y);
            lowest = std::min(lowest, here);
            highest = std::max(highest, here);
        }
        const std::string name = "kind " + std::to_string(kind) + ": ";
        check(lowest > kHigh + kLedge - kEven && highest < kHigh + kLedge + kEven, name + "the edge that goes on over a corner is " + std::to_string(lowest) + " to " + std::to_string(highest) + " high");
        check(highest_at(built.relief, first * kTile - kOutside, y) < kHigh / 2, name + "and what lies beside that is low");
        // What closes the top behind it lies a little lower, and one looks at it from the south.
        if (ledge.course || (has_outer_line(kind) && !has_plain_tops(kind))) continue;
        const Walls& walls = *built.relief.walls;
        const int beside = static_cast<int>(-walls.x() / kTile), above = static_cast<int>(-walls.y() / kTile);  // They have some tiles more around the room.
        WallRidges ridges;
        ridges.find(walls, kind);
        double under = 1000;
        for (int column = first; column < last; column++) {
            double edge = 0, begins = 1000, ends = 0;
            for (const WallRidges::Face& face : ridges.faces(column + beside, row + above)) {
                if (face.sort == WallRidges::kFilling) begins = std::min(begins, face.at[0].y), ends = std::max(ends, face.at[3].y);
                else edge = std::max(edge, face.at[3].y);
            }
            under = std::min({under, edge - begins, ends - Walls::kCut});
        }
        check(under > 0.5, name + "nowhere one sees into the wall between that edge and the crown, what closes it reaches " + std::to_string(under) + " under both");
    }
}

// All the light from above lies on the tops of walls, on those of a room as well: for it none of them is a box without a lid (HeightMap::add_tops). Only right beside an
// edge that stands out a little is some of it missing.
void test_light() {
    constexpr InnerWall kWall{6, 12, InnerWall::kNorth};
    constexpr Slant kFromAbove{0, 0, 0.75f};
    constexpr int kSize = kHallSize * kTile, kFace = static_cast<int>(Walls::kAside) + 1, kEdge = 6, kMost = 200;
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!has_ridges(kind)) continue;
        Room room = make_hall(kind, false);
        add_wall(room, kind, kWall);
        const BuiltHall built(room);
        RoomHeights heights;
        heights.begin(built.relief, built.cells.grid, {0, 0, static_cast<float>(kSize), static_cast<float>(kSize)});
        RoomShadeBuilder builder(heights.upper, kFromAbove);
        while (builder.step()) {}
        const RoomShade shade = builder.take();
        const auto light_at = [&](int x, int y) { return static_cast<int>(shade.points[static_cast<size_t>(y * kSize + x) * 4 + 2]); };
        const int left = kWall.left() * kTile, right = left + kWall.wide * kTile, row = (kWall.top() + kWall.tall / 2) * kTile;
        int darkest = 255;
        for (int x = left + kFace; x < right - kFace; x++) darkest = std::min(darkest, light_at(x, row));
        for (int x = kHallRoof * kTile + kEdge; x < (kHallRoof + kHallWall) * kTile - kFace; x++) darkest = std::min(darkest, light_at(x, row));
        check(darkest > kMost, "kind " + std::to_string(kind) + ": the darkest place on the top of a wall has " + std::to_string(darkest) + " of 255");
        check(light_at(left - 2, row) < kMost, "kind " + std::to_string(kind) + ": and at the foot of one it is darker");
    }
}

// Where a high wall goes on to the south from the corner of a low one, the crown of that does not turn, or its end would stand out beside the high one:
// it goes on to the outer side of that.
void test_low_corners() {
    constexpr int kLong = kHallSize - InnerWall::kInside;
    // The floor goes on in the east of the corner, or in the west.
    constexpr InnerWall kCorners[] = {{12, kLong, InnerWall::kWest}, {kLong, kLong, InnerWall::kNowhere}};
    constexpr double kSouth = (InnerWall::kInside + Walls::kLowRows) * kTile - Walls::kCut, kTop = Walls::kLowRise, kNear = 8, kDeep = 2.7;  // the last: more than its pale edge is
    for (int kind = 0; kind < kWallKinds; kind++) {
        for (const InnerWall& wall : kCorners) {
            const bool west = wall.from == InnerWall::kWest;
            Room room = make_hall(kind, false);
            add_wall(room, kind, wall);
            const BuiltHall built(room);
            const double side = west ? (wall.left() + wall.wide - kHallWall) * kTile + Walls::kCut : (wall.left() + kHallWall) * kTile - Walls::kCut;
            int turns = 0;
            double missing = kNear;  // between its end and that side
            for (size_t quad = 0; quad < built.relief.corners.size(); quad += 4) {
                const Corner* const at = &built.relief.corners[quad];
                double top = 0, bottom = HUGE_VAL, first = HUGE_VAL, last = 0, out = kNear;
                for (int i = 0; i < 4; i++) {
                    const double x = static_cast<double>(at[i].x), y = static_cast<double>(at[i].y), z = static_cast<double>(at[i].z);
                    top = std::max(top, z);
                    bottom = std::min(bottom, z);
                    first = std::min(first, y);
                    last = std::max(last, y);
                    if (z > kTop + 0.05 && std::abs(y - kSouth) < kNear) out = std::min(out, west ? side - x : x - side);
                }
                if (std::abs(last - kSouth) > kNear || top > kTop + 2 || bottom < kTop - 2) continue;
                turns += std::abs(static_cast<double>(at[0].colour >> 24) / 255 - WallCourses::kOnEdge) < 0.01 && last - first > kDeep;
                if (last < kSouth + 1 && out > -kNear) missing = std::min(missing, out);
            }
            check(turns == 0 && missing < 1, "kind " + std::to_string(kind) + ": the crown of a low wall has " + std::to_string(turns) + " pieces that turn before the high one, and ends " +
                std::to_string(missing) + " before it");
        }
    }
}

// The walls around the room itself have only their crowns.
void test_outer_walls() {
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!has_ridges(kind)) continue;
        const BuiltHall built(make_hall(kind, false));
        double highest = 0;
        for (int at = 0; at < kHallWall * kTile; at++) highest = std::max(highest, highest_at(built.relief, kHallRoof * kTile + at + 0.5, kHallSize * kTile / 2.0));
        check(highest < kHigh + 2.5, "kind " + std::to_string(kind) + ": nothing lies on the walls around it, " + std::to_string(highest));
    }
}

// Pieces of tiles that end where the crowns do
void test_pieces() {
    bool right = true;
    for (int piece = -9; piece < 9; piece++) {
        const double from = WallRidges::line_of(piece), to = WallRidges::line_of(piece + 1);
        right = right && to > from && WallRidges::piece_at(from) == piece && WallRidges::piece_at(to - 0.01) == piece;
    }
    check(right && WallRidges::line_of(WallRidges::kPieces) == kTile, "every place lies in one piece, also beside the room");
}

}  // namespace

int main() {
    test_pieces();
    test_tops();
    test_rims();
    test_long_rims();
    test_light();
    test_low_corners();
    test_outer_walls();
    return result();
}
