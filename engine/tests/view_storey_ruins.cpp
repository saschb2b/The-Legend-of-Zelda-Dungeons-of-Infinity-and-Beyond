// The upper storey of the ancient ruins (view/storey_ruins.h) and what the forest has left of it: the breach keeps away from all that is at the wall below, every stone
// lies on others, every curtain of roots has its tree, and nothing hides a floor or tells of a crack. The ground of the wood around it (view/wood_floor.h) meets the
// crowns of the walls and goes on in green haze as far as any window looks. Nothing in that wood gets before the room, and what grows there stands on it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
#include "view/corner_light.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/openings.h"
#include "view/paint_box.h"
#include "view/planter.h"
#include "view/storey_ruins.h"
#include "view/sunlight.h"
#include "view/wall_mass.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

using Run = UpperStorey::Run;
using Taken = Ruins::Taken;

// `taken` says where along its wall something is, and that is the first one on its side.
Ruins ruins_of(const Walls& walls, std::vector<Taken> taken = {}, bool has_roof = false) {
    Ruins ruins;
    ruins.plan = RoomPlan::of(walls);
    ruins.runs = find_upper_runs(walls);
    for (Taken& one : taken) {
        const auto run = std::find_if(ruins.runs.begin(), ruins.runs.end(), [&](const Run& wall) { return wall.side == one.side; });
        // So far before the storey is the middle of what hangs there: walls at the sides lean out less than their pictures are wide.
        const double before = one.side == WallFrame::kNorth ? 3 : one.side == WallFrame::kWest ? 7 : -7;
        if (run != ruins.runs.end()) one.across = run->at + before;
    }
    ruins.taken = std::move(taken);
    ruins.base = walls.base();
    ruins.crown = walls.base() + walls.high();
    ruins.low = walls.base() + Walls::kLowRise;
    ruins.has_roof = has_roof;
    ruins.find_breach();
    if (!has_roof) ruins.plant_trees(walls, 5);
    ruins.find_bare();
    return ruins;
}

// In Low the roots and the stones share a palette. Only the roots may hang below the crown.
bool is_stone(const Corner& corner) { return (corner.colour >> 24 & 31) == Matter::kStone; }
bool is_shade(const Corner& corner) { return (corner.colour >> 24 & 31) == Matter::kShade; }
int light_of(const Corner& corner) { return static_cast<int>(corner.colour >> 16 & 255); }
double there_of(const Corner& corner) { return FadingRoot::is(corner) ? FadingRoot::there_in(corner.colour >> 16 & 255) : 1; }
bool has_paint(const Corner& corner, PaintBox::Colour colour) {
    const ShadePaint paint = haze_of(colour);
    return std::fabs(corner.u - paint.u) < 1 && std::fabs(corner.v - paint.v) < 1;
}

// A hall without its corner in the south east: there the floor ends further in.
Room make_corner_hall() {
    constexpr int kFrom = 18;
    Room room = make_hall(7, false);
    const int first = left_of(7), line = top_of(7);
    for (int row = kFrom; row < kHallSize; row++) {
        for (int column = kFrom; column < kHallSize; column++) {
            const int west = column - kFrom, other = row - kFrom, near = std::min(west, other), deep = kHallWall - 1 - near;
            uint32_t &wall = room.at(Map::kWalls, column, row), &ceiling = room.at(Map::kCeiling, column, row);
            wall = ceiling = 0;
            if (near >= kHallWall) ceiling = sheet_tile(first + 8, line + 2);
            else if (near == west) wall = sheet_tile(10 + first - deep, line + row % 2);
            else wall = sheet_tile(9 + first + column % 2, line + 4 - deep);
        }
    }
    return room;
}

void check_the_breach() {
    const BuiltHall hall(make_hall(7, false));
    const Walls& walls = *hall.relief.walls;
    const double half = kHallSize * kTile / 2.0;
    const Ruins alone = ruins_of(walls);
    check(alone.breach.is_there() && std::fabs(alone.breach.middle() - half) < 3 && std::fabs(alone.breach.to - alone.breach.from - Ruins::kBreach) < 0.01, "with nothing at the wall it is in the middle");
    constexpr int kTimes = 200;
    int close = 0, over_light = 0, found = 0, moved = 0;
    for (int time = 0; time < kTimes; time++) {
        std::vector<Taken> taken;
        for (int i = 0; i < 3; i++) {
            const double middle = 40 + 176 * chance(time, i, 1), wide = 8 + 8 * chance(time, i, 2);
            taken.push_back({WallFrame::kNorth, middle - wide, middle + wide, i == 0 ? Taken::kLight : i == 1 ? Taken::kFirm : Taken::kTree});
        }
        const Ruins ruins = ruins_of(walls, taken);
        // Behind some of the cracks there is a way, and a bomb makes a hole of them.
        std::vector<Taken> cracked = taken;
        for (int i = 0; i < 9; i++) {
            const double middle = 30 + 196 * chance(time, i, 3);
            cracked.push_back({i % 3 ? WallFrame::kNorth : WallFrame::kWest, middle - 8, middle + 8, Taken::kCrack});
        }
        const Ruins other = ruins_of(walls, cracked);
        moved += other.breach.from != ruins.breach.from || other.trees.size() != ruins.trees.size() || !std::equal(other.trees.begin(), other.trees.end(), ruins.trees.begin(), [](const Ruins::Tree& a, const Ruins::Tree& b) { return a.trunk == b.trunk; });
        if (!ruins.breach.is_there()) continue;
        found++;
        for (const Taken& one : taken) {
            const double way = std::max(one.from - ruins.breach.to, ruins.breach.from - one.to);
            if (one.what == Taken::kLight) over_light += way < 0;
            else close += way < Ruins::kKeepsAway;
        }
    }
    check(found > kTimes / 2, "there is a place for one in most rooms");
    check(close == 0, "it keeps away from doors and roots");
    check(moved == 0, "cracks move neither it nor a tree, so nobody is told of them");
    check(over_light < found / 2, "and lies over a torch only where nothing else is free");
    const std::vector<Taken> full = {{WallFrame::kNorth, 40, 80, Taken::kFirm}, {WallFrame::kNorth, 110, 150, Taken::kTree}, {WallFrame::kNorth, 180, 220, Taken::kFirm}};
    check(!ruins_of(walls, full).breach.is_there(), "where everything is taken there is none");
    check(!ruins_of(walls, {}, true).breach.is_there(), "and none below a roof");
}

// Each curtain of roots hangs from a tree, and no tree stands where something else is looked for.
void check_the_trees() {
    const BuiltHall hall(make_hall(7, false));
    const Walls& walls = *hall.relief.walls;
    constexpr int kTimes = 300;
    int curtains = 0, bare = 0, over = 0, in_curtain = 0, close = 0, in_breach = 0, shared = 0, turned_away = 0, with_breach = 0;
    for (int time = 0; time < kTimes; time++) {
        std::vector<Taken> taken;
        const auto place = [&](WallFrame::Side side, double half, Taken::What what, int which) {
            const double middle = (side == WallFrame::kNorth ? 44 : 52) + (side == WallFrame::kNorth ? 168 : 150) * chance(time, which, 4);
            const bool is_free = std::none_of(taken.begin(), taken.end(), [&](const Taken& one) { return one.side == side && one.from < middle + half && one.to > middle - half; });
            if (is_free) taken.push_back({side, middle - half, middle + half, what});
        };
        for (int i = 0; i < 3; i++) place(WallFrame::kNorth, 16, Taken::kTree, i);
        place(WallFrame::kNorth, 20, Taken::kFirm, 3);
        for (int i = 4; i < 6; i++) place(WallFrame::kWest, 16, Taken::kTree, i);
        place(WallFrame::kEast, 16, Taken::kTree, 6);
        place(WallFrame::kEast, 20, Taken::kFirm, 7);
        const Ruins ruins = ruins_of(walls, taken);
        for (const Taken& one : ruins.taken) {
            const double middle = one.middle();
            for (const Ruins::Tree& tree : ruins.trees) {
                if (tree.side != one.side) continue;
                const double way = std::max(one.from - tree.trunk, tree.trunk - one.to);
                over += one.what == Taken::kFirm && way < 8;
                in_curtain += one.what == Taken::kTree && way < 6.9;
            }
            if (one.what != Taken::kTree) continue;
            curtains++;
            const auto holds = std::count_if(ruins.trees.begin(), ruins.trees.end(), [&](const Ruins::Tree& tree) { return tree.side == one.side && middle > tree.from && middle < tree.to; });
            bare += holds == 0, shared += holds > 1;
        }
        for (const Ruins::Tree& tree : ruins.trees) {
            over += tree.body.curtains.empty() || tree.body.curtains.size() > 2;
            if (ruins.breach.is_there() && tree.side == ruins.breach.side) in_breach += tree.from < ruins.breach.to - 3 && tree.to > ruins.breach.from + 3;  // but the ends of its shortest roots
            close += std::any_of(ruins.trees.begin(), ruins.trees.end(), [&](const Ruins::Tree& other) { return &other != &tree && other.side == tree.side && std::fabs(other.trunk - tree.trunk) < 24; });
        }
        if (!ruins.breach.is_there()) continue;
        with_breach++;
        const int side = ruins.side_of_crown();
        const bool has_tree = std::any_of(ruins.trees.begin(), ruins.trees.end(), [&](const Ruins::Tree& tree) { return tree.side == ruins.breach.side; });
        const bool is_there = std::any_of(ruins.trees.begin(), ruins.trees.end(), [&](const Ruins::Tree& tree) { return tree.side == ruins.breach.side && (tree.trunk > ruins.breach.middle()) == (side > 0); });
        turned_away += (side != 1 && side != -1) || (has_tree && !is_there) || ruins.sunlight().boughs != side;
    }
    std::printf("%d curtains, %d without a tree, %d breaches\n", curtains, bare, with_breach);
    check(curtains > 3 * kTimes && bare * 15 < curtains, "nearly every curtain has one");
    check(shared == 0, "and none has two");
    check(over == 0, "none stands over a door, and none holds more than two");
    check(in_curtain == 0, "each stands beside its curtains, so that one sees where the roots go");
    check(close == 0, "and none right beside another");
    check(in_breach == 0, "nothing of them is before the breach");
    check(with_breach > kTimes / 6 && turned_away == 0, "the crown that ends the light of the sun is that of the nearest one");
}

// Its light lies before the wall, as wide as the gap, and never where there is no floor.
void check_the_sun() {
    const BuiltHall hall(make_hall(7, false));
    const Walls& walls = *hall.relief.walls;
    const Ruins ruins = ruins_of(walls);
    const RoomWindow sun = ruins.sunlight();
    const RoomWindow::Shape& shape = shape_of(sun.style);
    check(sun.style == RoomWindow::kBreach && sun.sunny && std::fabs(shape.half * 2 - Ruins::kBreach) < 0.01, "the sun falls in through the breach");
    const double steep = opening_of(sun.style)->steep();
    const auto lands = [&](double down) {
        const RoomWindow::Way from = sun.at(0, down * shape.tall, 0);
        return from.y + steep * (from.z - ruins.base) - ruins.breach.at;
    };
    const Ruins::Field field = ruins.field();
    check(std::fabs(lands(1) - field.from) < 0.1 && std::fabs(lands(-1) - field.to - 16) < 0.1, "its light ends 16 pixels below the crown of a tree");
    check(field.from > 12 && field.from < 16 && std::fabs(field.to - field.from - 64) < 2, "its field begins behind the shade of the wall and is as long as four tiles of the game");
    for (double at : {92, 104, 116}) {
        const Ruins beside = ruins_of(walls, {{WallFrame::kNorth, at, at + 48, Taken::kPit}});
        check(beside.breach.is_there() && (beside.breach.from >= at + 49.5 || beside.breach.to + 5.8 <= at), "even the last spot misses a pit at " + std::to_string(at));
    }
    check(ruins_of(walls, {}, true).sunlight().style == RoomWindow::kNone, "there is none below a roof");
    RoomWindows windows;
    windows.all.push_back({});
    windows.all.back().sunny = true;
    StoreySite site(walls, {}, 7);
    const Hall* const of_floor = Hall::of(8, false, false);
    if (!of_floor || !of_floor->open) return check(false, "the floor opens its walls");
    of_floor->open(site, windows);
    check(windows.all.size() == 2 && !windows.all[0].sunny && windows.all[1].sunny && std::fabs(static_cast<double>(windows.down) - steep) < 0.001, "a room has one sun");
    const Sunlight light = sunlight_of(windows, {0, 0, 256, 224}, 1, 128, 112);
    const auto& pane = light.panes[0];
    const RoomWindow& gap = pane.window;
    const auto top = gap.at(0, -shape.tall, 0), sill = gap.at(0, shape.tall, 0);
    const double from = sill.z * light.down, until = top.z * light.down - 16;
    check(from > 26 && from < 31 && until - from > 88 && until - from < 96 && top.x - sill.x > 14,
          "in a long clearing the sun misses the foot of the wall and falls further into the room, a little to the east");
    Room broken = make_hall(7, false);
    add_wall(broken, 7, {16, 8, InnerWall::kNowhere});
    const BuiltHall with_wall(broken);
    RoomWindows shorter;
    of_floor->open(StoreySite(*with_wall.relief.walls, {}, 7), shorter);
    check(shorter.all.size() == 1 && shorter.all.back().down.z == -1, "where another wall stands the crowns still meet above it");
    check(std::fabs(light.across - 0.02f) < 0.001f && std::fabs(light.down - 0.39f) < 0.001f, "late morning, nearly due north");
    for (float up : {0.0f, 7.0f, 14.0f}) {
        const float x = pane.x - light.across * up, y = pane.y - light.down * up;
        check(light.through(x, y, up) > 0.8f && light.through(x + 28, y, up) == 0 && light.through(x, y + 34, up) > 0.5f && light.through(x, y + 47, up) == 0,
              "the same sun falls on the stones, his chest and his shoulders, and the same crown shades them");
    }
}

// What the game has at the walls of a room gets to the ruins.
void check_the_site() {
    using Mark = UpperStorey::Mark;
    const BuiltHall hall(make_hall(7, false));
    StoreySite site(*hall.relief.walls, {{WallFrame::kNorth, 80, 32, Mark::kRoots}, {WallFrame::kNorth, 128, 34, Mark::kLamp}, {WallFrame::kNorth, 140, 34, Mark::kCrack}, {WallFrame::kNorth, 186, 34, Mark::kKept}, {WallFrame::kWest, 100, 30, Mark::kPillar},
                                         {WallFrame::kEast, 120, 226, Mark::kOpening}, {WallFrame::kSouth, 100, 220, Mark::kOpening}}, 7);
    const Ruins lit = Ruins::of(site);
    const auto count = [&](Taken::What what) { return std::count_if(lit.taken.begin(), lit.taken.end(), [what](const Taken& one) { return one.what == what; }); };
    check(static_cast<int>(lit.taken.size()) == 6 + count(Taken::kWall) && count(Taken::kTree) == 1 && count(Taken::kLight) == 1 && count(Taken::kPillar) == 1 && count(Taken::kCrack) == 1 && count(Taken::kFirm) == 2, "all of it but what is in the south, where nothing rises");
    check(lit.breach.is_there() && lit.breach.middle() > 108 && lit.breach.middle() < 154, "between roots and a mask there is nothing but the place over the torch");
    check(lit.trees.size() == 1 && lit.has_crack(WallFrame::kNorth, 30, 140, 150) && !lit.has_crack(WallFrame::kNorth, 30, 100, 130) && !lit.has_crack(WallFrame::kEast, 226, 140, 150), "the curtain has its tree, and a crack is where it is");
    site.fine = false;
    site.marks.push_back({WallFrame::kWest, 100, 120, Mark::kRoots});
    site.marks.push_back({WallFrame::kWest, 100, 1100, Mark::kRoots});
    site.marks.push_back({WallFrame::kNorth, 100, 1200, Mark::kRoots});
    const Ruins near = Ruins::of(site);
    check(near.bare.size() == 1 && near.bare.front().across == 120, "grass over an inner curtain but none over those in distant rooms");
    site.fine = true;
    check(Ruins::of(site).bare.size() == 3, "the fine mesh keeps all three curtains");
    site.is_dark = true;
    const Ruins dark = Ruins::of(site);
    check(dark.has_roof && !dark.breach.is_there() && dark.trees.empty(), "a dark room has its roof, and no tree has grown through it");
    const Hall* const of_floor = Hall::of(8, false, false);
    check(of_floor && of_floor->raise && of_floor->surround && of_floor->grow, "the floor has its line in the table");
}

struct Extent {
    float left, right, top, bottom, low, high;
};
Extent extent_of(const Corner* around) {
    const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
    const auto [top, bottom] = std::minmax({around[0].y, around[1].y, around[2].y, around[3].y});
    const auto [low, high] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
    return {left, right, top, bottom, low, high};
}

void build_all(const Ruins& ruins, bool fine, std::vector<Corner>& to) {
    for (const Ruins::Piece& piece : ruins.pieces()) ruins.build(piece, fine, to);
}

void lay_around(const StoreySite& site, std::vector<Corner>& to) {
    const Hall& hall = *Hall::of(8, false, false);
    for (int part = 0; hall.surround(site, part, to); part++) {}
}

// It is built while the game goes on. So it comes in small pieces, and each stone is in one of them.
void check_the_pieces(const char* what, const Ruins& ruins) {
    constexpr size_t kMost = 700;  // faces
    constexpr double kFar = std::numeric_limits<double>::infinity();
    std::vector<Corner> pieces, whole;
    size_t largest = 0;
    for (const Ruins::Piece& piece : ruins.pieces()) {
        const size_t before = pieces.size();
        ruins.build(piece, true, pieces);
        largest = std::max(largest, (pieces.size() - before) / 4);
    }
    for (const Run& run : ruins.runs) ruins.build({&run, -kFar, kFar, nullptr}, true, whole);
    for (const Ruins::Tree& tree : ruins.trees) ruins.add_tree(tree, true, whole);
    // A joint can span several stones. The cushions of moss and their shadows grow on the stretch of stone left in each piece.
    const float joint = static_cast<float>(wall_paint(ruins.kind, 0).column);
    const auto masonry_and_trees = [&](const std::vector<Corner>& corners) {
        std::vector<std::tuple<float, float, float, float, float, uint32_t>> kept;
        for (const Corner& corner : corners) {
            if (std::fabs(corner.u - joint) < 0.4f || has_paint(corner, PaintBox::kWoodMoss) || (is_shade(corner) && has_paint(corner, PaintBox::kGreenDusk))) continue;
            kept.emplace_back(corner.x, corner.y, corner.z, corner.u, corner.v, corner.colour);
        }
        std::sort(kept.begin(), kept.end());
        return kept;
    };
    const auto stones = masonry_and_trees(whole);
    check(!stones.empty() && stones.size() < whole.size() && masonry_and_trees(pieces) == stones, std::string(what) + ": every stone and every tree is in one piece of it, and only there");
    check(largest > 0 && largest <= kMost, std::string(what) + ": and none of these is large: " + std::to_string(largest) + " faces");
}

void check_the_stones(const char* what, const Room& room, const std::vector<Taken>& taken) {
    const BuiltHall hall(room);
    const Walls& walls = *hall.relief.walls;
    const Ruins ruins = ruins_of(walls, taken);
    std::vector<Corner> fine, coarse, again;
    build_all(ruins, true, fine);
    build_all(ruins, false, coarse);
    build_all(ruins, true, again);
    check_the_pieces(what, ruins);
    check(!coarse.empty() && coarse.size() * 2 < fine.size(), "the lighter qualities have less than half of the faces: " + std::to_string(coarse.size() / 4) + " of " + std::to_string(fine.size() / 4));
    check(fine.size() == again.size() && std::equal(fine.begin(), fine.end(), again.begin(), [](const Corner& a, const Corner& b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.colour == b.colour; }), "it is always the same");
    TiltedCamera camera;
    camera.aim(1);
    const float crown = static_cast<float>(ruins.crown);
    for (const std::vector<Corner>* const corners : {&fine, &coarse}) {
        int stones = 0, hidden = 0, sunk = 0, free = 0, in_breach = 0;
        std::vector<Extent> faces;
        Extent last{};
        for (size_t i = 0; i < corners->size(); i += 4) faces.push_back(extent_of(&(*corners)[i]));
        for (size_t face = 0; face < faces.size(); face++) {
            const Extent& one = faces[face];
            const bool of_stone = is_stone((*corners)[face * 4]);
            stones += of_stone;
            sunk += of_stone && one.low < crown - 2.5f;  // What has fallen down lies a little in the ground.
            // What one sees of a stone from the front has the front of another one right below it, and not only beside it. A pillar goes on over its head.
            constexpr float kTouches = 1.6f, kStep = 3, kFront = 4, kWide = 3, kHead = 3;
            const bool is_front = std::any_of(ruins.runs.begin(), ruins.runs.end(), [&](const Run& run) {
                const float at = static_cast<float>(run.at);
                return run.side == WallFrame::kNorth ? std::fabs(one.bottom - at) < 3 && one.right - one.left > kWide : std::fabs((run.side == WallFrame::kWest ? one.right : one.left) - at) < 3 && one.bottom - one.top > kWide;
            });
            if (of_stone && is_front && one.low > crown + kHead && one.high - one.low > kFront) {
                const bool is_free = std::none_of(faces.begin(), faces.end(), [&](const Extent& other) {
                    return other.high - other.low > kFront && other.low < one.low - kFront && other.high > one.low - kTouches && other.left < one.right + kTouches && other.right > one.left - kTouches &&
                        other.top < one.bottom + kStep && other.bottom > one.top - kStep;
                });
                if (is_free) free++, last = one;
            }
            const float middle = (one.left + one.right) / 2;
            in_breach += static_cast<double>(one.bottom) < ruins.breach.at + 8 && static_cast<double>(middle) > ruins.breach.from + 6 && static_cast<double>(middle) < ruins.breach.to - 6 && one.high > crown + 9;
            constexpr int kSteps = 6;  // over each face
            constexpr double kLeast = 0.1;  // of a pixel, no eye sees it
            const Corner* const around = &(*corners)[face * 4];
            for (int step = 0; step < (kSteps + 1) * (kSteps + 1); step++) {
                const float a = static_cast<float>(step % (kSteps + 1)) / kSteps, b = static_cast<float>(step / (kSteps + 1)) / kSteps;
                const auto mixed = [&](float Corner::*of) { return static_cast<double>((around[0].*of * (1 - a) + around[1].*of * a) * (1 - b) + (around[2].*of * (1 - a) + around[3].*of * a) * b); };
                const TiltedCamera::Point point = camera.project(mixed(&Corner::x), mixed(&Corner::y), mixed(&Corner::z));
                const TiltedCamera::Place place = camera.place_at(point.x, point.y, 0);
                const auto is_floor = [&](double off) {
                    return walls.kind(static_cast<int>(std::floor((place.x + off - walls.x()) / kTile)), static_cast<int>(std::floor((place.y - walls.y()) / kTile))) == Walls::kOpen;
                };
                hidden += is_floor(-kLeast) && is_floor(kLeast);
            }
        }
        if (hidden || sunk || free || in_breach) std::printf("%s: %d places before a floor, %d faces below the crown, %d in the air, %d in the breach\n", what, hidden, sunk, free, in_breach);
        if (free) std::printf("    in the air: %g to %g, %g to %g, %g to %g high\n", last.left, last.right, last.top, last.bottom, last.low - crown, last.high - crown);
        check(hidden == 0, "the stones hide no floor");
        check(stones > 0 && sunk == 0, "they stand on the crown of the wall");
        check(free == 0, "every one lies on others");
        check(in_breach == 0, "none stands in the breach");
    }
}

// There it all goes up into the dark.
void check_a_roof() {
    const BuiltHall hall(make_hall(7, false));
    const Ruins ruins = ruins_of(*hall.relief.walls, {}, true);
    std::vector<Corner> corners;
    build_all(ruins, true, corners);
    int lost = 0, light = 0;
    for (const Corner& corner : corners) {
        if (static_cast<double>(corner.z) < ruins.crown + 31) continue;
        light += !is_shade(corner) && light_of(corner) > 2;
        lost += is_shade(corner) && light_of(corner) > 240;
    }
    for (bool fine : {true, false}) {
        std::vector<Corner> stones;
        build_all(ruins, fine, stones);
        int open = 0;
        for (double x = 40; x < kHallSize * kTile - 40; x += 5) {
            for (double z = ruins.crown + 4; z < ruins.crown + 20; z += 8) {
                bool is_there = false;
                for (size_t i = 0; i < stones.size() && !is_there; i += 4) {
                    const Extent one = extent_of(&stones[i]);
                    is_there = static_cast<double>(one.bottom) < 32 && static_cast<double>(one.left) <= x && static_cast<double>(one.right) >= x && static_cast<double>(one.low) <= z && static_cast<double>(one.high) >= z;
                }
                open += !is_there;
            }
        }
        check(open == 0, "below a roof the wall is whole");
        const auto north = std::find_if(ruins.runs.begin(), ruins.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
        int covered = 0;
        for (const double x : {north->from - 3, north->to + 3}) {
            for (size_t i = 0; i < stones.size(); i += 4) {
                const Extent one = extent_of(&stones[i]);
                if (!is_shade(stones[i]) && one.left <= x && x <= one.right && std::fabs(one.bottom - north->at) < 1 && one.low < ruins.crown - 4 && one.high > ruins.crown) {
                    covered++;
                    break;
                }
            }
        }
        check(covered == 2, "the first course hides both bright ends of the ledge");
    }
    // Where a wall goes around a bend, the dark must still cover the bright lip behind it, even high above the crown.
    for (Run run : ruins.runs) {
        if (run.side == WallFrame::kNorth) run.ends = -1;
        std::vector<Corner> bend;
        ruins.build({&run, run.from, run.to, nullptr}, false, bend);
        check(std::any_of(bend.begin(), bend.end(), [&](const Corner& corner) {
            return is_shade(corner) && corner.z > ruins.crown + 31 && light_of(corner) > 240;
        }), "the roof hides the wall behind a bend and at the sides");
    }
    check(light == 0 && lost > 60, "there is no light on what is high up, and the dark hides it");
    Planter planter(ruins.plan.y, ruins.plan.height * kTile);
    ruins.grow(WoodFloor(ruins.plan, ruins.crown, ruins.low), {}, true, planter);
    check(planter.take().corners.empty(), "nothing grows through a whole roof");
    const Ruins split = ruins_of(*hall.relief.walls, {{WallFrame::kNorth, 60, 92, Taken::kTree}, {WallFrame::kNorth, 160, 192, Taken::kTree}}, true);
    const Ruins::Breach gap = split.roof_gap();
    Planter ivy(split.plan.y, split.plan.height * kTile);
    split.grow(WoodFloor(split.plan, split.crown, split.low), {}, true, ivy);
    const Meadow leaves = ivy.take();
    check(gap.is_there() && !leaves.corners.empty() && std::all_of(leaves.corners.begin(), leaves.corners.end(), [&](const Corner& corner) {
        return std::fabs(corner.x - gap.middle()) < 18 && corner.z > split.crown;
    }), "ivy hangs only above the wall, from one joint the roots have opened");
    check(split.sunlight().style == RoomWindow::kNone, "no sun reaches the floor below that joint");
    // And around it there is solid stone, which ends in the dark.
    StoreySite site(*hall.relief.walls, {}, 7);
    site.is_dark = true;
    std::vector<Corner> around;
    lay_around(site, around);
    const auto greens = std::count_if(around.begin(), around.end(), [](const Corner& corner) { return has_paint(corner, PaintBox::kWoodMoss) || has_paint(corner, PaintBox::kWoodEarth) || has_paint(corner, PaintBox::kGreenHaze); });
    check(!around.empty() && greens == 0, "no wood is around it");

    // A little moss light through a joint, even in the lighter qualities where only the four corners are lit.
    site.marks.push_back({WallFrame::kNorth, 80, 32, UpperStorey::Mark::kRoots});
    std::vector<Corner> fine, coarse;
    hall_of_the_ruins().before(site, 0, fine);
    site.fine = false;
    hall_of_the_ruins().before(site, 0, coarse);
    const auto same_light = [](const Corner& a, const Corner& b) { return a.u == b.u && a.v == b.v && light_of(a) == light_of(b); };
    check(fine.size() >= 4 && coarse.size() > fine.size() && coarse.front().x == fine.front().x && coarse[coarse.size() - fine.size() + 1].x == fine[1].x &&
              std::all_of(coarse.begin(), coarse.end() - static_cast<ptrdiff_t>(fine.size()) + 4, [&](const Corner& c) { return same_light(c, fine.front()); }),
          "the roof light samples the middle too, without changing its extent, colour or strength");
}

// Between doors a curtain of roots has no tree. There the stones have given way, and one sees green where it comes from. Below a roof the first course goes on above it.
void check_without_a_tree() {
    constexpr double kMiddle = 128, kHalf = 16, kApart = 18;
    const BuiltHall hall(make_hall(7, false));
    std::vector<Taken> taken{{WallFrame::kNorth, kMiddle - kHalf, kMiddle + kHalf, Taken::kTree}};
    for (double place = kApart; place < kHallSize * kTile; place += kApart) taken.push_back({WallFrame::kNorth, place - 5, place + 5, Taken::kFirm});
    const auto grown_at = [&](const Ruins& ruins, double edge) {
        Planter planter(ruins.plan.y, ruins.plan.height * kTile);
        ruins.grow(WoodFloor(ruins.plan, ruins.crown, ruins.low), {}, true, planter);
        const std::vector<Corner> corners = planter.take().corners;
        return std::count_if(corners.begin(), corners.end(), [&](const Corner& corner) { return std::fabs(static_cast<double>(corner.x) - kMiddle) < kHalf && std::fabs(static_cast<double>(corner.y) - edge + 6) < 7 && static_cast<double>(corner.z) < ruins.crown + 5; });
    };
    std::vector<Taken> covered = taken;
    covered.front().what = Taken::kPillar;
    const Ruins open = ruins_of(*hall.relief.walls, taken), without = ruins_of(*hall.relief.walls, covered);
    const auto north = std::find_if(open.runs.begin(), open.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
    check(open.trees.empty() && open.bare.size() == 1 && open.left_of(*north, kMiddle) < 0.5, "a curtain without a tree has no stones over it");
    const double edge = open.bare.empty() ? 0 : open.bare.front().across;
    const long there = grown_at(open, edge), before = grown_at(without, edge);
    check(there > before + 200, "but grass and ferns: " + std::to_string(there) + " and " + std::to_string(before));
    const Ruins closed = ruins_of(*hall.relief.walls, taken, true);
    std::vector<Corner> corners;
    build_all(closed, true, corners);
    const auto is_there = [&](double x, double z) {
        for (size_t i = 0; i < corners.size(); i += 4) {
            const Extent one = extent_of(&corners[i]);
            if (!is_shade(corners[i]) && static_cast<double>(one.bottom) < 32 && static_cast<double>(one.left) <= x && static_cast<double>(one.right) >= x && static_cast<double>(one.low) <= z && static_cast<double>(one.high) >= z) return true;
        }
        return false;
    };
    check(is_there(kMiddle, closed.crown + 4) && is_there(kMiddle, closed.crown + 12) && is_there(kMiddle - 40, closed.crown + 4) && is_there(kMiddle + 40, closed.crown + 4), "below a roof both courses go on over the roots");
}

// Whoever looks for a crack finds it under the ivy as easily as without any.
void check_ivy_over_a_crack() {
    const BuiltHall hall(make_hall(7, false));
    const Ruins bare = ruins_of(*hall.relief.walls, {});
    const auto longest = [&](const Ruins& ruins, double at) {
        Planter planter(ruins.plan.y, ruins.plan.height * kTile);
        ruins.grow(WoodFloor(ruins.plan, ruins.crown, ruins.low), {}, true, planter);
        double most = 0;
        const Meadow meadow = planter.take();
        for (const Corner& corner : meadow.corners) {
            if ((corner.colour >> 24 & 7) != MeadowCard::kFrond || std::fabs(static_cast<double>(corner.x) - at) > 6 || std::fabs(static_cast<double>(corner.y) - ruins.breach.at - UpperStorey::kBehind) > 2) continue;
            most = std::max(most, (static_cast<uint32_t>(corner.u) >> 6 & 127) / 8.0);
        }
        return most;
    };
    const double at = bare.breach.from + 2;
    const Ruins cracked = ruins_of(*hall.relief.walls, {{WallFrame::kNorth, at - 8, at + 8, Taken::kCrack}});
    Ruins lit = bare;
    lit.taken.push_back({WallFrame::kNorth, at - 12, at + 12, Taken::kLight, bare.breach.at - 29});
    check(longest(lit, at) > 0 && longest(lit, at) <= 4 && longest(lit, bare.breach.to - 2) > 9, "the ivy stops above a high lamp only where its flames reach");
    lit.taken.back().across = bare.breach.at - 5;
    check(longest(lit, at) == longest(bare, at), "a lamp low on the wall leaves the ivy alone");
    check(bare.breach.from == cracked.breach.from && longest(bare, at) > 11 && longest(cracked, at) <= 9 && longest(cracked, at) > 0, "ivy hangs down at the ends of the breach, and over a crack it ends before that begins");
}

// A trunk goes out of sight on its way up, evenly, and whoever takes light from it leaves as much of it as there was.
void check_the_trunks() {
    const BuiltHall hall(make_hall(7, false));
    const Ruins ruins = ruins_of(*hall.relief.walls, {{WallFrame::kNorth, 60, 92, Taken::kTree}, {WallFrame::kWest, 90, 122, Taken::kTree}, {WallFrame::kEast, 90, 122, Taken::kTree}});
    int ends = 0, seen = 0, uneven = 0, most = 0, other = 0;
    for (const Ruins::Tree& tree : ruins.trees) {
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            ruins.add_tree(tree, fine, corners);
            for (const Corner& corner : corners) {
                if (is_shade(corner)) continue;
                const double up = (static_cast<double>(corner.z) - ruins.crown) / tree.body.high, there = there_of(corner);
                ends += up > 0.6, seen += up > 0.98 && there > 0;
                uneven += up < 0.4 ? there < 1 : std::fabs(there - (1 - eased((up - 0.4) / 0.57))) > 0.05;
            }
            if (fine) most = std::max(most, static_cast<int>(corners.size() / 4));
            else check(std::all_of(corners.begin(), corners.end(), [](const Corner& corner) {
                return is_shade(corner) || has_paint(corner, PaintBox::kVioletBark);
            }), "the lighter storey can find the bark without the picture of the curtain");
            std::vector<Corner> dim = corners;
            darken(dim, 0, [](const Corner&) { return 0.5; });
            for (size_t i = 0; i < corners.size(); i++) {
                const auto light = [](const Corner& corner) {
                    if (FadingRoot::is(corner)) return FadingRoot::light_in(corner.colour >> 16 & 255);
                    // A shade carries how much light it stops, a root how much reaches it.
                    return (is_shade(corner) ? 255 - light_of(corner) : light_of(corner)) / 255.0;
                };
                other += there_of(dim[i]) != there_of(corners[i]) || std::fabs(light(dim[i]) - light(corners[i]) / 2) > 0.04;
            }
        }
    }
    check(ruins.trees.size() == 3 && ends > 30 && seen == 0 && uneven == 0, "a trunk goes out of sight on its way up: " + std::to_string(seen) + " of its ends are seen, " + std::to_string(uneven) + " places are wrong");
    check(other == 0, "in less light as much of it is there");
    check(most < 520, "a tree has " + std::to_string(most) + " faces at most, with all of its shades");
}

// Whether one of these faces has this place of the floor plan in it
bool lies_over(const std::vector<Corner>& corners, double x, double y) {
    for (size_t i = 0; i + 3 < corners.size(); i += 4) {
        // They go around in the order of a strip.
        const Corner* const all[] = {&corners[i], &corners[i + 1], &corners[i + 3], &corners[i + 2]};
        int right = 0, left = 0;
        for (size_t k = 0; k < 4; k++) {
            const Corner &from = *all[k], &to = *all[(k + 1) % 4];
            const double turn = static_cast<double>(to.x - from.x) * (y - static_cast<double>(from.y)) - static_cast<double>(to.y - from.y) * (x - static_cast<double>(from.x));
            right += turn >= 0, left += turn <= 0;
        }
        if (right == 4 || left == 4) return true;
    }
    return false;
}
// The light of the last face that has it in it, or -1
double light_over(const std::vector<Corner>& corners, double x, double y) {
    for (size_t i = corners.size(); i >= 4; i -= 4) {
        for (const auto& [a, b, c] : {std::array{i - 4, i - 3, i - 2}, {i - 1, i - 3, i - 2}}) {
            const auto from = [&](size_t one) { return std::pair{static_cast<double>(corners[one].x) - x, static_cast<double>(corners[one].y) - y}; };
            const auto turn = [](const std::pair<double, double>& one, const std::pair<double, double>& two) { return one.first * two.second - one.second * two.first; };
            const auto at_a = from(a), at_b = from(b), at_c = from(c);
            const double of_a = turn(at_b, at_c), of_b = turn(at_c, at_a), of_c = turn(at_a, at_b), all = of_a + of_b + of_c;
            if (std::fabs(all) < 1e-9 || std::min({of_a / all, of_b / all, of_c / all}) < -1e-6) continue;
            return (of_a * light_of(corners[a]) + of_b * light_of(corners[b]) + of_c * light_of(corners[c])) / all;
        }
    }
    return -1;
}

// Behind the low walls it is a hollow, as wide as those, and beside that as high as the crown.
void check_the_hollow(const Room& room, const char* what) {
    const BuiltHall hall(room);
    const Ruins ruins = ruins_of(*hall.relief.walls, {});
    const RoomPlan& plan = ruins.plan;
    const WoodFloor wood(plan, ruins.crown, ruins.low);
    int low = 0, high = 0, wrong = 0;
    double steepest = 0;
    for (int row = 1; row < plan.height; row++) {
        for (int column = 1; column + 1 < plan.width; column++) {
            if (plan.tile(column, row) != RoomPlan::kNothing) continue;
            const double x = plan.x + (column + 0.5) * kTile, y = plan.y + row * kTile;
            const auto are_all = [&](RoomPlan::Tile tile) { return plan.tile(column - 1, row - 1) == tile && plan.tile(column, row - 1) == tile && plan.tile(column + 1, row - 1) == tile; };
            if (are_all(RoomPlan::kLow)) low++, wrong += std::fabs(wood.high_at(x, y) - ruins.low) > 1;
            if (are_all(RoomPlan::kBuilt)) high++, wrong += std::fabs(wood.high_at(x, y) - ruins.crown) > 1;
            if (row + 1 < plan.height) steepest = std::max(steepest, (wood.high_at(x, y + kTile) - wood.high_at(x, y)) / kTile);
        }
    }
    check(low > 8 && high > 1 && wrong == 0, std::string(what) + "a hollow is as wide as the low wall before it, and beside that the ground is as high as the crown");
    check(steepest < 0.9, std::string(what) + "it rises so slowly that nothing of it stands before the rest: " + std::to_string(steepest));
}

// A high wall ends beside a low one part way down a long room, as in the two bends on floor 8.
void check_the_bank() {
    constexpr int kSize = 24, kEnd = 10;
    for (const int side : {-1, 1}) {
        RoomPlan plan{kSize, kSize, 0, 0, std::vector<uint8_t>(kSize * kSize, RoomPlan::kNothing)};
        for (int row = 0; row < kEnd; row++) {
            for (int x = -1; x <= 1; x++) plan.tiles[row * kSize + kSize / 2 + x] = RoomPlan::kBuilt;
            for (int x = 2; x < 8; x++) plan.tiles[row * kSize + kSize / 2 + side * x] = RoomPlan::kLow;
        }
        check(!plan.is_at_end(kSize / 2, kEnd + 3), "the southern bank leaves the fourth row for trees");
        for (int x = -1; x <= 1; x++) plan.tiles[(kSize - kRim - 1) * kSize + kSize / 2 + x] = RoomPlan::kBuilt;
        const WoodFloor wood(plan, kWallHeight, Walls::kLowRise);
        for (const bool fine : {true, false}) {
            std::vector<Corner> ends;
            wood.add_at_ends(fine, ends);
            check(lies_over(ends, (kSize / 2 + 0.5 - side) * kTile, (kEnd + 3.5) * kTile), "the bank hides the outer foot of the high wall in the fourth row");
        }
    }
}

// Beside a corner that is missing a wall has its back to the outside. Its stones would lie on the ground there, which is as high as its crown.
void check_the_backs() {
    const BuiltHall hall(make_corner_hall());
    StoreySite site(*hall.relief.walls, {}, 7);
    const Hall* const of_floor = Hall::of(8, false, false);
    if (!of_floor || !of_floor->outside) return check(false, "the floor says what the outer sides of its walls are");
    std::vector<Corner> stones, lit, dark;
    back_walls(site, stones);
    of_floor->outside(site, lit);
    site.is_dark = true;
    of_floor->outside(site, dark);
    check(!stones.empty() && lit.empty() && dark.size() == stones.size(), "a wall has stones at its back only below a roof");
}

// A way out at a side has a top like a wall, and one goes on behind a door in the north. The ground lies over both.
void check_the_ways() {
    constexpr int kAt = 15;
    for (int way = 0; way < 4; way++) {
        const int side = way % 2 ? 1 : -1;
        const bool is_wide = way >= 2;
        Room room = make_hall(7, false);
        room.doors.push_back(Door{static_cast<double>((side < 0 ? kHallRoof : kHallSize - kHallRoof - kHallWall) * kTile), static_cast<double>(kAt * kTile), side, 0});
        const BuiltHall hall(room, {}, CellGrid::kDark, is_wide);
        const StoreySite site(*hall.relief.walls, {}, 7);
        const RoomPlan plan = RoomPlan::of(*hall.relief.walls);
        const Hall* const of_floor = Hall::of(8, false, false);
        if (!of_floor || !of_floor->bury || !of_floor->close) return check(false, "the floor buries its ways");
        std::vector<Corner> over, ends;
        of_floor->bury(site, over);
        of_floor->close(site, ends);
        int at_ends = 0, bare = 0, elsewhere = 0;
        for (int i = 0; i < plan.width * plan.height; i++) {
            const int column = i % plan.width, row = i / plan.width;
            const bool lies = lies_over(ends, plan.x + (column + 0.5) * kTile, plan.y + (row + 0.5) * kTile);
            at_ends += plan.is_at_end(column, row), bare += plan.is_at_end(column, row) && !lies, elsewhere += lies && !plan.is_at_end(column, row);
        }
        check(at_ends > 0 && bare == 0 && elsewhere == 0, "the ground lies over the ends of the high walls, and nothing else is hidden by it");
        const long ways = std::count(plan.tiles.begin(), plan.tiles.end(), RoomPlan::kWay);
        int open = 0, beside = 0;
        for (int row = 0; row < plan.height; row++) {
            for (int column = kRim; column < plan.width - kRim; column++) {
                if (plan.tile(column, row) == RoomPlan::kWay) open += !lies_over(over, plan.x + (column + 0.5) * kTile, plan.y + (row + 0.5) * kTile);
            }
        }
        for (const Corner& corner : over) beside += (static_cast<double>(corner.x) - kHallSize * kTile / 2.0) * side < 0;
        check(ways > 6 && !over.empty() && open == 0 && beside == 0, std::string("the ground lies over the way out ") + (side < 0 ? "in the west" : "in the east") + (is_wide ? " of a wide window" : "") + " as far as one sees it");
    }
    Room room = make_hall(7, false);
    room.doors.push_back(Door{static_cast<double>(kAt * kTile), static_cast<double>(kHallRoof * kTile), 0, -1});
    const BuiltHall hall(room);
    const RoomPlan plan = RoomPlan::of(*hall.relief.walls);
    std::vector<Corner> over;
    Hall::of(8, false, false)->bury(StoreySite(*hall.relief.walls, {}, 7), over);
    int behind = 0, bare = 0, elsewhere = 0;
    for (int i = 0; i < plan.width * plan.height; i++) {
        const int column = i % plan.width, row = i / plan.width;
        const RoomPlan::Tile tile = plan.tile(column, row);
        const bool lies = lies_over(over, plan.x + (column + 0.5) * kTile, plan.y + (row + 0.5) * kTile);
        behind += tile == RoomPlan::kBehind, bare += tile == RoomPlan::kBehind && !lies, elsewhere += lies && !plan.is_ground(column, row);
    }
    check(std::count(plan.tiles.begin(), plan.tiles.end(), RoomPlan::kWay) == 0 && behind > 3 && bare == 0 && elsewhere == 0,
          "and over one that goes on behind a door in the north, up to the wall: " + std::to_string(behind) + " tiles");
}

void check_the_ground(const Room& room) {
    const BuiltHall hall(room);
    const Walls& walls = *hall.relief.walls;
    const Ruins ruins = ruins_of(walls, {{WallFrame::kNorth, 40, 72, Taken::kFirm}});
    const WoodFloor wood(ruins.plan, ruins.crown, ruins.low);
    const double middle = kHallSize * kTile / 2.0, south = (kHallSize - kHallRoof) * kTile;
    check(std::fabs(wood.high_at(middle, 14) - ruins.crown) < 1, "in the north the ground lies as high as the crown of the wall");
    check(std::fabs(wood.high_at(60, south) - ruins.low) < 1, "in the south as low as the wall that one looks over");
    check(wood.light_at(middle, 4) > 0.5 && wood.light_at(middle, -120) > 0.5 && wood.haze_at(middle, 6) < 0.3 && wood.haze_at(60, south + kTile + 30) > 0.5 && wood.haze_at(60, south + 160) > 0.95, "it never ends in the dark: the haze over it gets thicker");
    std::vector<Corner> fine, coarse;
    wood.add_to(true, fine);
    wood.add_to(false, coarse);
    int high = 0;
    for (const Corner& corner : fine) high += static_cast<double>(corner.z) > ruins.crown + 1.5;
    check(!fine.empty() && high == 0, "it nowhere rises over the crown");
    // Band by band it is the same, face by face.
    const auto faces_of = [](const std::vector<Corner>& corners) {
        std::vector<std::string> faces;
        for (size_t i = 0; i < corners.size(); i += 4) faces.emplace_back(reinterpret_cast<const char*>(&corners[i]), 4 * sizeof(Corner));
        std::sort(faces.begin(), faces.end());
        return faces;
    };
    for (const bool is_fine : {true, false}) {
        std::vector<Corner> bands;
        for (int band = 0; band < wood.bands(); band++) wood.add_to(is_fine, bands, band);
        check(wood.bands() > 1 && faces_of(bands) == faces_of(is_fine ? fine : coarse), "in bands it is the same ground");
    }
    // All around the room one sees it, and further out nothing but the haze, as far as the widest window looks.
    constexpr int kFar = 23, kStep = 3;  // tiles
    constexpr double kThick = 100, kHaze = 225, kDark = 126;
    int places = 0, open = 0, black = 0, thin = 0;
    for (const std::vector<Corner>* const corners : {&fine, &coarse}) {
        std::vector<Corner> haze;
        for (size_t i = 0; i < corners->size(); i += 4) {
            const Corner* const face = &(*corners)[i];
            black += is_shade(face[0]) && !has_paint(face[0], PaintBox::kGreenHaze);
            if (is_shade(face[0]) || corners == &coarse) haze.insert(haze.end(), face, face + 4);
        }
        for (int row = -kFar; row < ruins.plan.height + kFar; row += row >= 0 && row < ruins.plan.height ? 1 : kStep) {
            for (int column = -kFar; column < ruins.plan.width + kFar; column += column >= 0 && column < ruins.plan.width ? 1 : kStep) {
                const double x = ruins.plan.x + (column + 0.5) * kTile, y = ruins.plan.y + (row + 0.5) * kTile;
                if (ruins.plan.tile(column, row) != RoomPlan::kNothing) continue;
                places++, open += !lies_over(*corners, x, y);
                if (wood.way_out(x, y) <= kThick) continue;
                // In the lighter qualities the ground itself is as green and as dark as that.
                const double light = light_over(haze, x, y);
                thin += corners == &fine ? light < kHaze : light < 0 || (light > kDark && light < kHaze);
            }
        }
    }
    check(places > 800 && open == 0, "and it has no holes, as far as any window looks");
    check(black == 0 && thin == 0, "nowhere is it black, and far out one sees nothing but the haze: " + std::to_string(thin));
    check(!coarse.empty() && coarse.size() * 3 < fine.size() * 2, "in the lighter qualities it has fewer faces: " + std::to_string(coarse.size() / 4) + " of " + std::to_string(fine.size() / 4));
    size_t cards = 0;
    for (const bool is_fine : {true, false}) {
        Planter planter(ruins.plan.y, ruins.plan.height * kTile);
        ruins.grow(wood, WoodPlaces::of(wood, 5), is_fine, planter);
        const Meadow meadow = planter.take();
        const std::vector<Ruins::Top> tops = ruins.tops();
        int inside = 0, below = 0, on_top = 0, in_air = 0;
        for (size_t i = 0; i < meadow.corners.size(); i += 4) {
            const Corner& root = meadow.corners[i];
            const double x = static_cast<double>(root.x), y = static_cast<double>(root.y), z = static_cast<double>(root.z);
            const bool in_breach = x > ruins.breach.from - 5 && x < ruins.breach.to + 5 && y < ruins.breach.at + UpperStorey::kBehind + 1.5;
            if (z > ruins.crown + 5) {
                constexpr double kLoose = 0.5;
                on_top++, in_air += std::none_of(tops.begin(), tops.end(), [&](const Ruins::Top& top) {
                    const bool is_north = top.run->side == WallFrame::kNorth;
                    const double along = is_north ? x : y, out = std::fabs((is_north ? y : x) - top.run->at) - top.back;
                    return std::fabs(ruins.crown + top.high - z) < kLoose && along > top.from - kLoose && along < top.to + 3 && out > 0 && out < Ruins::kDeep;
                });
                continue;
            }
            // Where the lowest course of a wall at a side breaks off some stands on that, behind its edge.
            const bool at_end = std::any_of(ruins.runs.begin(), ruins.runs.end(), [&](const Run& run) {
                const double out = run.side == WallFrame::kWest ? run.at - x : x - run.at;
                return run.side != WallFrame::kNorth && std::fabs(z - ruins.crown) < 0.1 && out > 0 && out < Ruins::kDeep + 4 && ruins.left_of(run, y - 9) > 0.4 && ruins.left_of(run, y + 6) < 0.6;
            });
            // What stands on the edge of the low wall hides where that ends.
            inside += !in_breach && !at_end && ruins.plan.tile_at(x, y) != RoomPlan::kNothing && ruins.plan.tile_at(x, y + Walls::kCut) != RoomPlan::kNothing;
            below += in_breach && z < ruins.crown - 3;
        }
        check(meadow.corners.size() > 400, "something grows there");
        check(on_top > 10 && in_air == 0, "some of it on what is left of the courses");
        check(inside == 0, "but for the breach all the rest stands on the ground outside");
        check(below == 0, "and nothing has its root in the wall below");
        if (is_fine) cards = meadow.corners.size();
        else check(meadow.corners.size() * 4 < cards * 3, "in the lighter qualities there is less of it");
    }
}

// What stands in it: a trunk goes up the picture, and must be gone before the ground right behind the wall, which is drawn after it.
void check_the_wood(const Room& room) {
    const BuiltHall hall(room);
    const Walls& walls = *hall.relief.walls;
    TiltedCamera camera;
    camera.aim(1);
    int before = 0, seen = 0, trunks = 0, rooms = 0;
    size_t most = 0;
    for (uint32_t dice = 0; dice < 60; dice++) {
        for (const bool fine : {true, false}) {
            StoreySite site(walls, {}, 7);
            site.dice = dice * 137, site.fine = fine;
            std::vector<Corner> corners;
            const RoomPlan plan = RoomPlan::of(walls);
            const WoodFloor wood(plan, walls.base() + walls.high(), walls.base() + Walls::kLowRise);
            lay_around(site, corners);
            const auto [least, last] = std::minmax_element(corners.begin(), corners.end(), [](const Corner& a, const Corner& b) { return a.y < b.y; });
            check(static_cast<double>(least->y) < plan.y - 150 && static_cast<double>(last->y) > plan.y + plan.height * kTile + 150, "it goes on to both sides");
            rooms++, trunks += std::any_of(corners.begin(), corners.end(), [](const Corner& corner) { return (corner.colour >> 24 & 31) == Matter::kRoots; });
            most = std::max(most, fine ? corners.size() / 4 : 0);
            for (size_t i = 0; i < corners.size(); i += 4) {
                const auto [low, high] = std::minmax({corners[i].z, corners[i + 1].z, corners[i + 2].z, corners[i + 3].z});
                if (high - low < 3 || (is_shade(corners[i]) && !std::any_of(&corners[i], &corners[i] + 4, [](const Corner& corner) { return light_of(corner) > 6; }))) continue;
                for (size_t k = i; k < i + 4; k++) {
                    const double x = static_cast<double>(corners[k].x), y = static_cast<double>(corners[k].y), edge = plan.south_of(x);
                    if (static_cast<double>(corners[k].z) < wood.crown() + 4 || edge > y || (is_shade(corners[k]) && light_of(corners[k]) <= 6) || there_of(corners[k]) < 0.07) continue;
                    seen++, before += camera.project(x, y, static_cast<double>(corners[k].z)).y < camera.project(x, edge + kTile, wood.high_at(x, edge + kTile)).y;
                }
            }
        }
    }
    check(trunks == rooms, "every room has trunks behind its wall in the south: " + std::to_string(trunks) + " of " + std::to_string(rooms));
    check(seen > 1000 && before == 0, "and none of them comes before that wall: " + std::to_string(before) + " of " + std::to_string(seen));
    check(most < 3600, "all of the wood has " + std::to_string(most) + " faces at most");
}

}  // namespace

// The walls of the room are drawn after what lies around it. So a curtain that a tree holds has to come after them, at the sides as well.
void check_what_hangs() {
    using Mark = UpperStorey::Mark;
    const BuiltHall hall(make_hall(7, false));
    // The last row of the wall is 24 pixels into the 32-pixel drawing of a curtain.
    constexpr double kMiddle = (kHallRoof + kHallWall - Walls::kDeep) * kTile + 16;
    const StoreySite site(*hall.relief.walls, {{WallFrame::kWest, 120, kMiddle, Mark::kRoots}, {WallFrame::kEast, 150, kHallSize * kTile - kMiddle, Mark::kRoots}}, 7);
    const Ruins ruins = Ruins::of(site);
    check(ruins.trees.size() == 2, "both curtains hang on a tree");
    const UpperStorey storey = build_upper_storey(site, *Hall::of(8, false, false));
    // Each curtain has three thick stems. Count those that the tree reaches, independently of how many faces its bark takes.
    int before = 0, joined = 0;
    for (const Ruins::Tree& tree : ruins.trees) {
        for (const RootTree::Curtain& curtain : tree.body.curtains) {
            const bool forward = (curtain.along + 16 > tree.body.trunk) != curtain.turned;
            for (const double at : {3.9, 12.2, 24.05}) {
                const double along = forward ? at : 32 - at;
                const WallFrame::Place stem = tree.frame.at(curtain.along + (curtain.turned ? 32 - along : along), 3.6, 1);
                bool reached = false;
                for (int i = 0; i < storey.quads * 4; i++) {
                    const Corner& corner = storey.corners[static_cast<size_t>(i)];
                    if ((corner.colour >> 24 & 31) != Matter::kRoots || std::hypot(stem.x - corner.x, stem.y - corner.y, stem.z - corner.z) > 1.9) continue;
                    before += i < storey.mass * 4;
                    reached = reached || i >= storey.mass * 4;
                }
                joined += reached;
            }
        }
    }
    check(joined == 6 && before == 0, "roots reach all six stems at the sides: " + std::to_string(joined) + " joined, " + std::to_string(before) + " corners behind the walls");
}

int main() {
    check_the_breach();
    check_the_trees();
    check_the_sun();
    check_the_site();
    check_what_hangs();
    const std::vector<Taken> taken = {{WallFrame::kNorth, 66, 96, Taken::kTree}, {WallFrame::kNorth, 178, 208, Taken::kTree}, {WallFrame::kNorth, 116, 140, Taken::kLight},
                                      {WallFrame::kWest, 84, 146, Taken::kTree}, {WallFrame::kEast, 90, 106, Taken::kPillar}, {WallFrame::kNorth, 150, 166, Taken::kPillar}};
    check_the_stones("hall", make_hall(7, false), {});
    check_the_stones("hall with roots and pillars", make_hall(7, false), taken);
    check_the_stones("without its corner in the south", make_corner_hall(), taken);
    check_the_trunks();
    check_a_roof();
    check_without_a_tree();
    check_ivy_over_a_crack();
    check_the_ground(make_hall(7, false));
    check_the_ground(make_corner_hall());
    check_the_wood(make_hall(7, false));
    check_the_wood(make_corner_hall());
    check_the_hollow(make_hall(7, false), "hall: ");
    check_the_hollow(make_corner_hall(), "without its corner: ");
    check_the_bank();
    check_the_backs();
    check_the_ways();
    return result();
}
