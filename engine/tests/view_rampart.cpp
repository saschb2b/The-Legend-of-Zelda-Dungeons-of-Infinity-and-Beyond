// Tests the castle's outer wall: its stones, where it stands and what its faces show, without a window.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "view/all_around.h"
#include "view/atlas.h"
#include "view/cells.h"
#include "view/props.h"
#include "view/rampart_stones.h"

namespace {
using namespace beyond;

int checks = 0, wrong = 0;

void check(bool right, const std::string& what) {
    checks++;
    if (right) return;
    wrong++;
    std::printf("wrong: %s\n", what.c_str());
}

using Stones = RampartStones;

std::vector<Area> parts() {
    std::vector<Area> parts{Stones::kFront, Stones::kSide, Stones::kTower, Stones::kWalk, Stones::kFloor, Stones::kButtress, Stones::kBreach};
    for (int kind = 0; kind < Stones::kMerlons; kind++) {
        for (Area area : {Stones::kMerlon, Stones::kMerlonTop}) {
            area.x += kind * Stones::kNextMerlon;
            parts.push_back(area);
        }
    }
    return parts;
}

// --- The stones ------------------------------------------------------------------------------------------------------

void test_stones() {
    const Pixels picture = paint_rampart(), again = paint_rampart();
    check(picture.width == Stones::kWidth && picture.height == Stones::kHeight, "the picture has its size");
    check(picture.rgba == again.rgba, "and is always the same");
    check(Stones::kHeight <= WallStones::kHeight && Atlas::kRampart + Stones::kWidth == Atlas::kCanvasWidth, "it has a place on the canvas");

    const std::vector<Area> all = parts();
    bool apart = true, inside = true, filled = true, drawn = true;
    for (size_t i = 0; i < all.size(); i++) {
        const Area& one = all[i];
        inside = inside && one.x >= Stones::kMargin && one.y >= Stones::kMargin && one.x + one.width + Stones::kMargin <= picture.width &&
            one.y + one.height + Stones::kMargin <= picture.height;
        for (size_t k = i + 1; k < all.size(); k++) {
            const Area& other = all[k];
            const int across = std::max(one.x, other.x) - std::min(one.x + one.width, other.x + other.width),
                down = std::max(one.y, other.y) - std::min(one.y + one.height, other.y + other.height);
            apart = apart && std::max(across, down) >= Stones::kMargin;
        }
        std::set<uint32_t> colours;
        for (int y = one.y; y < one.y + one.height; y++) {
            for (int x = one.x; x < one.x + one.width; x++) {
                const uint8_t* const pixel = &picture.rgba[static_cast<size_t>(y * picture.width + x) * 4];
                filled = filled && pixel[3] == 255;
                colours.insert(static_cast<uint32_t>(pixel[0] << 16 | pixel[1] << 8 | pixel[2]));
            }
        }
        drawn = drawn && colours.size() >= 3 && colours.size() <= 10;
    }
    check(inside, "all of its parts lie within it");
    check(apart, "and none of them reaches into another");
    check(filled, "stones have no holes");
    check(drawn, "every part is drawn in a few colours");
}

// Figures::put_gate shows whoever goes in only where the wall is open. Its broken edges are stone, and in the hole are the gap and the floor behind it.
void test_hole() {
    const Pixels picture = paint_rampart();
    const auto colour = [&](int x, int row) {  // from the middle of the hole, and from the foot of the wall up
        const Area& area = Stones::kBreach;
        const uint8_t* const pixel = &picture.rgba[static_cast<size_t>((area.y + area.height - 1 - row) * picture.width + area.x + area.width / 2 + x) * 4];
        return static_cast<uint32_t>(pixel[0] << 16 | pixel[1] << 8 | pixel[2]);
    };
    constexpr int kSlope = 1, kHigh = Stones::kHoleHigh + kSlope;  // two rows of that are only one high
    constexpr int kFallen = 5;                                     // so high lie stones at its foot
    const uint32_t gap = colour(0, kHigh / 2);
    bool open = true, closed = true;
    for (int row = kFallen; row < kHigh - 1; row++) {
        for (int x = -Stones::kHoleHalf + 3; x < Stones::kHoleHalf - 3; x++) open = open && colour(x, row) == gap;
    }
    for (int x = -3; x < 3; x++) closed = closed && colour(x, kHigh) != gap;
    check(open, "the wall is open as far as somebody is seen who goes in");
    check(closed, "and closed above him");
}

void test_threads() {
    const std::vector<Stones::Thread> threads = Stones::threads();
    check(threads.size() >= 6 && threads.size() <= 30, "some water runs down the wall, " + std::to_string(threads.size()) + " threads");
    bool falls = true, square = true, reaches = true;
    for (const Stones::Thread& thread : threads) {
        for (size_t i = 0; i + 1 < thread.size(); i++) {
            falls = falls && thread[i + 1].row >= thread[i].row;
            square = square && (thread[i + 1].row == thread[i].row) != (thread[i + 1].across == thread[i].across);
        }
        reaches = reaches && thread.front().row < Stones::kDeep + Stones::kCoping && thread.back().row == Stones::kFront.height;
        for (const Stones::Place& place : thread) reaches = reaches && place.across >= 0 && place.across < Stones::kFront.width;
    }
    check(falls && square, "it never runs up, and always along the edges of the stones");
    check(reaches, "from the coping to the ground");
}

// --- The wall --------------------------------------------------------------------------------------------------------

// One as in the forest: from the west it runs to the east, then to the north, and to the east again.
constexpr int kWide = 32, kHigh = 32, kCorner = 9, kSouth = 15, kNorth = 9;  // tiles
constexpr double kLeft = 256, kTop = 128;                                    // of the room

Props build(bool leaves = true) {
    Props props;
    props.width = kWide;
    props.height = kHigh;
    props.x = kLeft;
    props.y = kTop;
    props.cells.assign(static_cast<size_t>(kWide * kHigh * Props::kPlanes), {});
    const auto put = [&](int column, int row, Prop::Shape shape, int rows = 3) {
        PropCell& cell = props.cells[static_cast<size_t>((Props::kUpper * kHigh + row) * kWide + column)];
        cell.prop.shape = shape;
        cell.prop.rows = static_cast<uint8_t>(rows);
        cell.rampart = cell.cover = true;
        cell.matter = Matter::kWet;
    };
    for (int column = 0; column < kWide; column++) {
        const bool west = column < kCorner;
        const int foot = west ? kSouth : kNorth;
        const bool turns = column >= kCorner - 4 && west;
        for (int row = turns ? 2 : foot - 7; row < foot - 3; row++) put(column, row, Prop::kTop);
        if (!turns || column < kCorner - 1) for (int row = foot - 3; row < foot; row++) put(column, row, Prop::kFront, foot - row);
    }
    for (int row = 2; row < 6; row++) put(kCorner - 1, row, Prop::kTop);
    for (int row = 6; row < kSouth; row++) put(kCorner - 1, row, Prop::kSlope);
    std::vector<PropCell> cells = std::move(props.cells);
    return build_props(std::move(cells), kWide, kHigh, kLeft, kTop, leaves);
}

void test_wall() {
    const Props props = build();
    const Props::Range range = props.between(Props::kOnUpper, -1e9, 1e9);
    check(range.count > 100 && range.count < 2500, "a wall is built, of " + std::to_string(range.count) + " faces");
    bool shown = true, on_ground = true, dry = true;
    double highest = 0, south_west = 0, south_east = 0;
    size_t water = 0;
    for (size_t i = range.first * 4; i < (range.first + range.count) * 4; i++) {
        const Corner& corner = props.corners[i];
        const int flags = static_cast<int>(corner.colour >> 24), kind = flags & 31;
        highest = std::max(highest, static_cast<double>(corner.z));
        if (kind == Matter::kShade) continue;
        dry = dry && kind == Matter::kWet;
        if (flags & kFlames) {
            water++;
            continue;
        }
        on_ground = on_ground && corner.z >= 0;
        // Every face lies in one of the parts.
        const double u = corner.u - Props::kOnCanvas - Atlas::kRampart, v = corner.v - Atlas::kRoofsTop;
        const std::vector<Area> all = parts();
        const bool found = std::any_of(all.begin(), all.end(), [&](const Area& part) {
            return u >= part.x - Stones::kMargin && u <= part.x + part.width + Stones::kMargin && v >= part.y - 0.01 && v <= part.y + part.height + 0.01;
        });
        shown = shown && found;
        const double x = corner.x - kLeft, y = corner.y - kTop;
        if (corner.z < 1 && x < kCorner * kTile - 40) south_west = std::max(south_west, y);
        if (corner.z < 1 && x > kCorner * kTile + 20) south_east = std::max(south_east, y);
    }
    check(shown, "all of its faces show a part of the picture");
    check(on_ground && dry, "it stands on the ground and is of wet stone");
    check(std::fabs(south_west - kSouth * kTile) < 2 && std::fabs(south_east - kNorth * kTile) < 2, "its feet are where the game has them");
    check(highest > kRampartHigh + 20 && highest < kRampartHigh + 60, "a tower rises over it");
    check(water > 0 && water % 4 == 0, "and water runs down");

    // Whoever walks there is never behind it.
    check(props.between(Props::kOnUpper, kTop + kNorth * kTile - 0.5, 1e9).count == 0, "everything else stands before it");
    int towers = 0;
    for (const Props::Raised& one : props.raised) {
        towers += one.round;
        if (one.round) check(std::fabs(one.x - kLeft - kCorner * kTile) < 24 && std::fabs(one.y - kTop - kSouth * kTile) < 24, "the tower stands at the corner");
    }
    check(towers == 1 && props.raised.size() > 6, "there is one tower, and there are battlements");
    const Props::Raised& hull = props.hull;
    const bool holds = std::all_of(props.raised.begin(), props.raised.end(), [&](const Props::Raised& one) {
        return std::fabs(one.x - hull.x) + one.wide < hull.wide + 0.01 && std::fabs(one.y - hull.y) + one.deep < hull.deep + 0.01 && one.high <= hull.high;
    });
    check(holds && hull.deep < (kSouth - kNorth + 8) * kTile, "one hull is around all of them, and not around the whole room");

    const Props few = build(false);
    const Props::Range fewer = few.between(Props::kOnUpper, -1e9, 1e9);
    check(fewer.count < range.count && fewer.count > range.count / 2, "without water it has the same shape");
}

// The place that gives way is there once more with a hole. That is only drawn when somebody has blown it open.
void test_breach() {
    const Props props = build();
    const Props::Range range = props.between(Props::kBreach, -1e9, 1e9);
    constexpr double kDoor = 168;  // where the middle of the game's door is in its room
    double west = 1e9, east = -1e9, south = -1e9, highest = 0;
    for (size_t i = range.first * 4; i < (range.first + range.count) * 4; i++) {
        const Corner& corner = props.corners[i];
        west = std::min(west, corner.x - kLeft);
        east = std::max(east, corner.x - kLeft);
        south = std::max(south, corner.y - kTop - kNorth * kTile);
        highest = std::max(highest, static_cast<double>(corner.z));
    }
    check(range.count > 20 && range.count < 100, "a hole and some stones, of " + std::to_string(range.count) + " faces");
    check(west > kDoor - 32 && east < kDoor + 32 && south < 16, "they are only where the wall gives way");
    check(highest > kRampartHigh / 2 && highest < kRampartHigh, "and its coping stays");
    const Props::Range whole = props.between(Props::kOnUpper, -1e9, 1e9);
    check(whole.first + whole.count <= range.first || range.first + range.count <= whole.first, "the whole wall does not have them");
}

// Ivy hangs from its edge, but whoever looks for the place that gives way sees that as well as before.
void test_copings() {
    const Props props = build();
    constexpr double kDoor = 168, kHalf = Stones::kBreach.width / 2.0, kFree = 14;
    bool apart = true, on_edge = true;
    for (const Props::Coping& one : props.copings) {
        const double line = one.right < kLeft + kCorner * kTile ? kSouth : kNorth;
        apart = apart && (one.right < kLeft + kDoor - kHalf - kFree || one.left > kLeft + kDoor + kHalf + kFree);
        on_edge = on_edge && one.right > one.left && std::fabs(one.z - kRampartHigh) < 0.01 && std::fabs(one.y - kTop - line * kTile) < 1;
    }
    check(props.copings.size() == 3 && on_edge, "ivy may hang from its edge at both sides of the tower,");
    check(apart, "and not beside the crack");
}

void test_places() {
    const Props props = build();
    Spot spot;
    check(props.find_spot(kLeft + 200, kTop + 40, false, spot) && std::fabs(spot.z - kRampartHigh) < 0.01 && spot.y == kTop + 64, "rain meets its top");
    check(props.find_spot(kLeft + 200, kTop + 61, false, spot) && spot.wall && spot.y == kTop + kNorth * kTile && spot.z == 0, "what hangs on its front is where it was");
    const auto tower = std::find_if(props.raised.begin(), props.raised.end(), [](const Props::Raised& one) { return one.round; });
    check(tower != props.raised.end() && props.find_spot(tower->x, tower->y - 24, false, spot) && spot.z == tower->high, "and the tower is higher");
}

// An eye behind the player sees that corner from below and from outside.
void test_from_around() {
    AllAround::set(true);
    const Props props = build(false);
    AllAround::set(false);
    const auto tower = std::find_if(props.raised.begin(), props.raised.end(), [](const Props::Raised& one) { return one.round; });
    if (tower == props.raised.end()) return check(false, "the tower stands there for an eye behind the player as well");
    const Props::Range range = props.between(Props::kOnUpper, -1e9, 1e9);
    constexpr double kCoping = -0.5 + 0.01, kRight = kLeft + kCorner * kTile;  // so far it stands out over the line of the wall's foot
    bool ends = true, closed = false, covered = true;
    for (size_t i = range.first * 4; i < (range.first + range.count) * 4; i++) {
        const Corner& corner = props.corners[i];
        if (((corner.colour >> 24) & 31) == Matter::kShade) continue;
        if (std::fabs(corner.z - kRampartHigh) < 0.01) covered = covered && corner.y < kTop + (corner.x < kRight ? kSouth : kNorth) * kTile + kCoping && (corner.y < kTop + kNorth * kTile || corner.x < kRight + kCoping);
        const double x = corner.x - tower->x, y = corner.y - tower->y;
        if (x > 0 && y > 0) ends = ends && std::hypot(x, y) < tower->wide + 0.1;
        closed = closed || (y < -tower->wide + 3 && std::fabs(x) < 3 && corner.z > kRampartHigh + 4);
    }
    check(ends, "the wall, its coping and its way end in the round tower");
    check(closed, "which has a back");
    check(covered, "and nothing of the way on the wall stands out over the coping");
    check(!props.wholes.empty() && std::all_of(props.wholes.begin(), props.wholes.end(), [](const Props::Whole& one) { return one.stays; }), "no piece of it goes for such an eye");
    constexpr double kDoor = kLeft + 168, kInWall = kTop + kNorth * kTile - 4, kMerlons = 9 * kPropRise;
    check(std::fabs(props.wall_over(kDoor + 40, kInWall, false) - kRampartHigh - kMerlons) < 0.01 && props.wall_over(kDoor + 40, kInWall + 6, false) < kLowerFloor, "which knows how high it is, and where it ends");
    check(Props().wall_over(kDoor, kInWall, false) < kLowerFloor, "that where none is it is lower than the ground of a village that lies low,");
    check(std::fabs(props.wall_over(tower->x, tower->y, false) - tower->high - kMerlons) < 0.01, "that the tower is higher,");
    check(props.wall_over(kDoor, kInWall, false) > kRampartHigh && props.wall_over(kDoor, kInWall, true) < kLowerFloor && props.wall_over(kDoor + 40, kInWall, true) > kRampartHigh, "and where the hole is");
    check(build(false).walled.empty(), "and from above nobody asks");
}
}  // namespace

int main() {
    test_from_around();
    test_stones();
    test_threads();
    test_wall();
    test_breach();
    test_copings();
    test_hole();
    test_places();
    std::printf("%d checks, %d wrong\n", checks, wrong);
    return wrong ? 1 : 0;
}
