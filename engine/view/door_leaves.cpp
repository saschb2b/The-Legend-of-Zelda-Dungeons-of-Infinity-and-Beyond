#include "view/door_leaves.h"

#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/pilasters.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kHigh = DoorLeaf::kHigh, kMiddle = 16, kLeft = 6.6, kRight = 25.4;
constexpr int kBeam = 8;  // rows of the drawing over the opening

// The colour of a pixel in the opening
Paint colour_of(int along, int down, Matter::Kind matter) { return {static_cast<double>(along), static_cast<double>(kBeam + down), matter}; }

// Seen from the front, the right half is the left one turned around.
Outline on_side(double side, Outline left) {
    if (side < 0) return left;
    for (Dot& dot : left) dot.x = 2 * kMiddle - dot.x;
    std::reverse(left.begin(), left.end());
    return left;
}
void add_block(Modeller& to, double side, const Vector& from, const Vector& until, double round, const Paint& paint, double bulge = 0) {
    if (side < 0) to.block(from, until, round, paint, bulge);
    else to.block({2 * kMiddle - until.x, from.y, from.z}, {2 * kMiddle - from.x, until.y, until.z}, round, paint, bulge);
}

// --- Shutters ----------------------------------------------------------------------------------------------------------------------------

// An angry face. The lower edge of the plate has its teeth.
void add_demon(Modeller& to) {
    const Paint dark = colour_of(9, 4, Matter::kIron), shade = colour_of(10, 1, Matter::kIron), main = colour_of(12, 2, Matter::kIron), light = colour_of(12, 8, Matter::kIron);
    to.block({kLeft, -0.6, -2.6}, {kRight, kHigh, -0.5}, 0.6, shade);
    to.plate(rounded(8.4, 11, 23.6, 22.4, 1), {kMiddle, 17}, -0.6, -0.3, 0.1, dark);
    for (const double x : {9.6, 13.5, 18.5, 22.4}) to.plate({{x - 1.7, 22.4}, {x, 17.4}, {x + 1.7, 22.4}}, {x, 21}, -0.5, 0.8, 0.5, light);
    to.plate({{8.2, 1.6}, {23.8, 1.6}, {23.8, 15.6}, {21, 20.2}, {18.5, 15.8}, {kMiddle, 20.6}, {13.5, 15.8}, {11, 20.2}, {8.2, 15.6}}, {kMiddle, 9}, -0.6, 1.3, 1, main, 0.6);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [side](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.plate(on_side(side, {{10, 5.2}, {12.4, 5.8}, {15.2, 9.4}, {14.6, 10.9}, {12.2, 10.5}, {10.4, 8.6}}), {kMiddle + side * 3.4, 8.4}, 1, 2, 0.15, dark);
        to.rod({{at(5.7, 9.2, 1.8), 0.35}, {at(3.6, 11.1, 2), 0.55}, {at(1, 11.4, 2), 0.35}}, light);
        to.rod({{at(6.9, 4.4, 1.5), 0.7}, {at(3.6, 5.2, 2.1), 1.15}, {at(0.6, 9.2, 2.1), 0.7}}, main);
    }
}

// The skull of a beast
void add_skull(Modeller& to) {
    const Paint dark = colour_of(9, 7, Matter::kIron), shade = colour_of(11, 13, Matter::kIron), main = colour_of(15, 7, Matter::kIron), bright = colour_of(15, 0, Matter::kIron),
        light = colour_of(14, 2, Matter::kIron);
    to.block({kLeft, -0.6, -2.6}, {kRight, kHigh, -0.5}, 0.6, shade);
    to.plate(rounded(8.6, 13, 23.4, 22.2, 1.4), {kMiddle, 17.6}, -0.6, -0.3, 0.1, dark);
    for (int i = 0; i < 5; i++) {
        const double x = 10.4 + i * 2.8, foot = i % 2 ? 20.4 : 21.8;
        to.tapered({x - 1.15, 15, x + 1.15, foot, -0.5}, {x - 0.8, 15, x + 0.8, foot - 0.8, 1.3}, 0.5, main);
    }
    to.plate(mirrored({{11.6, 18}, {9.6, 14.4}, {8.2, 11}, {8, 6.4}, {9.8, 3}, {13, 1.2}, {kMiddle, 1}}, kMiddle), {kMiddle, 9}, -0.6, 1.8, 1.6, main, 0.9);
    to.rod({{{8.8, 8.4, 1.4}, 0.8}, {{11, 5.4, 2.2}, 1.3}, {{13.6, 4.4, 2.6}, 1.4}, {{kMiddle, 5.4, 2.8}, 1.3}, {{18.4, 4.4, 2.6}, 1.4}, {{21, 5.4, 2.2}, 1.3}, {{23.2, 8.4, 1.4}, 0.8}}, light);
    for (const double side : {-1.0, 1.0}) {
        to.plate(on_side(side, {{9.8, 8.4}, {12, 7.8}, {15, 10.8}, {14.8, 13}, {12.4, 13}, {10.4, 11}}), {kMiddle + side * 3.6, 10.4}, 1, 2.75, 0.15, dark);
        to.ball({kMiddle + side * 5, 14.6, 1.2}, {1.5, 1, 1}, bright);
    }
    to.plate({{15.2, 15.6}, {kMiddle, 13.8}, {16.8, 15.6}}, {kMiddle, 15}, 1, 2.75, 0.1, dark);
}

// --- Locked doors ------------------------------------------------------------------------------------------------------------------------

struct Woods {
    Paint back, plank, dark_plank, band, dark_band, lock;
};

// Planks beside each other, held by three bands of iron with bolts
void add_banded(Modeller& to, double side, const Woods& woods) {
    add_block(to, side, {kLeft, 0, -2.8}, {kMiddle - 0.1, kHigh, -1.4}, 0.3, woods.back);
    constexpr double kEnds[] = {kLeft, 9.7, 12.9, kMiddle - 0.1};
    for (int i = 0; i < 3; i++) add_block(to, side, {kEnds[i] + 0.1, 0, -1.8}, {kEnds[i + 1] - 0.1, kHigh - 0.4, -0.2}, 0.7, i % 2 ? woods.plank : woods.dark_plank, 0.2);
    for (const double y : {1.0, 11.6, 19.6}) {
        add_block(to, side, {kLeft, y, -0.8}, {kMiddle - 0.1, y + 2.7, 0.7}, 0.6, woods.band);
        for (const double x : {9.6, 13.6}) to.ball({kMiddle + side * (kMiddle - x), y + 1.35, 0.7}, {0.7, 0.7, 0.6}, woods.dark_band);
    }
}

// Old boards, some of them broken, and one that was nailed across
void add_old(Modeller& to, double side, const Woods& woods) {
    add_block(to, side, {kLeft, 0, -2.8}, {kMiddle - 0.1, kHigh, -1.6}, 0.3, woods.back);
    struct Board { double left, right, top, foot, out, lean; };
    constexpr Board kBoards[] = {{6.8, 10.2, 0.4, 22.6, -0.5, 0.2}, {10.6, 13.2, 0, 20.6, -0.2, -0.3}, {13.4, 15.9, 0.6, 22.2, -0.6, 0.1}};
    for (const Board& board : kBoards) {
        const auto x = [&](double at) { return side < 0 ? at : 2 * kMiddle - at; };
        const double from = std::min(x(board.left), x(board.right)), until = std::max(x(board.left), x(board.right));
        to.plate({{from + board.lean, board.top}, {until + board.lean, board.top}, {until, board.foot - 1.6}, {until - 0.9, board.foot}, {from + (until - from) * 0.45, board.foot - 0.9}, {from, board.foot - 0.2}},
                 {(from + until) / 2, 11}, -1.8, board.out + 0.4, 0.6, board.lean < 0 ? woods.dark_plank : woods.plank, 0.2);
    }
    const double tilt = side * 0.5;
    to.plate(on_side(side, {{kLeft, 12 + tilt}, {kMiddle - 0.1, 12.3}, {kMiddle - 0.1, 15}, {kLeft, 14.8 + tilt}}), {kMiddle + side * 5, 13.5}, -0.4, 1, 0.6, woods.band);
    for (const double x : {3.4, 7.4}) to.ball({kMiddle + side * x, 13.5 + tilt * 0.5, 1}, {0.55, 0.55, 0.5}, woods.dark_band);
}

// A heavy block and a golden plate on it with the hole for the key
void add_lock(Modeller& to, const Paint& iron, const Paint& gold, const Paint& dark_gold, const Paint& hole) {
    const auto key = [&to](double more) {
        Outline outline;
        const int dots = to.is_fine() ? 10 : 6;
        for (int i = 0; i <= dots; i++) {
            const double angle = (-0.5 + 1.3 * (static_cast<double>(i) / dots - 0.5) * 2 * 0.5) * 3.14159265;
            outline.push_back({kMiddle + std::cos(angle) * (2.2 + more), 9 + std::sin(angle) * (2.2 + more)});
        }
        outline.push_back({kMiddle + 1.5 + more, 14.6 + more});
        outline.push_back({kMiddle - 1.5 - more, 14.6 + more});
        return outline;
    };
    to.block({11, 5, -0.4}, {21, 17.8, 2.4}, 1, iron);
    to.plate(key(1.9), {kMiddle, 10.4}, 2.2, 3, 0.4, dark_gold);
    to.plate(key(1.5), {kMiddle, 10.4}, 2.6, 3.9, 0.8, gold);
    to.plate(key(0), {kMiddle, 10.4}, 3.6, 3.95, 0.05, hole);
}

// Two logs across the boards of a door in the caves, and a lock of wood
void add_crossed(Modeller& to, const Paint& wood, const Paint& dark_wood, const Paint& hole) {
    to.rod({{{8.4, 2, 0.6}, 1.4}, {{kMiddle, 11.4, 1}, 1.6}, {{23.6, 20.8, 0.6}, 1.4}}, dark_wood);
    to.rod({{{23.6, 2, 0.8}, 1.4}, {{kMiddle, 11.4, 1.4}, 1.6}, {{8.4, 20.8, 0.8}, 1.4}}, wood);
    to.plate(oval({kMiddle, 11}, 4.4, 5), {kMiddle, 11}, 0.8, 3, 1, wood);
    to.plate(oval({kMiddle, 11}, 2.2, 2.8), {kMiddle, 11}, 2.6, 3.05, 0.1, hole);
}

// Which face their shutters have, and which of them have old boards: catacombs, ruins, mines and Moldorm's rocks
constexpr bool kHasSkull[kFloorKinds] = {false, false, false, true, false, false, false, false, true, true, true, true};
constexpr bool kIsOld[kFloorKinds] = {false, false, false, true, false, false, false, true, false, true, true, false};
constexpr int kCaves = 5;

}  // namespace

ModelSpace leaf_space(const WallFrame& frame) {
    const ModelSpace wall = space_before_wall(frame);
    ModelSpace space;
    switch (frame.side()) {
        case WallFrame::kNorth: space = wall.laid({0, -1.6, kHigh}, {0, 0, -1}, {0, 1, 0}); break;
        case WallFrame::kSouth: space = wall.laid({0, -17, 9}, {0, 16.6 / kHigh, -5.6 / kHigh}, {0, 0.25, 0.8}); break;
        default: space = wall.laid({0, -3.4, kHigh}, {0, 4 / kHigh, -1}, {0, 0.55, 0.1}); break;
    }
    // The lintel keeps the light from its upper end.
    space.light = 0.42;
    space.light_down = 0.025;
    space.light_out = 0.03;
    space.least = 0.35;
    return space;
}

void build_door_leaf(Modeller& to, const DoorLeaf& leaf) {
    const int kind = std::clamp(leaf.kind, 0, kFloorKinds - 1);
    if (leaf.part == DoorLeaf::kShutter) {
        if (kHasSkull[kind]) add_skull(to);
        else add_demon(to);
        return;
    }
    const bool crossed = kind == kCaves && leaf.side == WallFrame::kNorth, old = kIsOld[kind] || crossed;
    const Woods woods = old ? Woods{colour_of(10, 2, Matter::kWood), colour_of(12, 2, Matter::kWood), colour_of(8, 2, Matter::kWood), colour_of(8, 10, Matter::kWood), colour_of(10, 2, Matter::kIron), colour_of(8, 10, Matter::kIron)}
        : Woods{colour_of(4, 4, Matter::kWood), colour_of(8, 6, Matter::kWood), colour_of(7, 6, Matter::kWood), colour_of(8, 1, Matter::kIron), colour_of(8, 2, Matter::kIron), colour_of(8, 11, Matter::kIron)};
    for (const double side : {-1.0, 1.0}) {
        if (leaf.part == (side < 0 ? DoorLeaf::kRightHalf : DoorLeaf::kLeftHalf)) continue;
        if (old) add_old(to, side, woods);
        else add_banded(to, side, woods);
    }
    if (leaf.part != DoorLeaf::kLock) return;
    const Paint hole = colour_of(15, 8, Matter::kIron);
    if (crossed) add_crossed(to, colour_of(12, 8, Matter::kWood), colour_of(11, 8, Matter::kWood), hole);
    else add_lock(to, woods.lock, colour_of(13, 8, Matter::kGold), colour_of(15, 6, Matter::kGold), hole);
}

void cut_leaf(std::vector<Corner>& corners, const ModelSpace& space, double line) {
    const double size = dot(space.down, space.down);
    for (Corner& corner : corners) {
        const Vector at{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)};
        const double over = line - dot(at - space.corner, space.down) / size;
        if (over <= 0) continue;
        const Vector moved = at + space.down * over;
        corner.x = static_cast<float>(moved.x);
        corner.y = static_cast<float>(moved.y);
        corner.z = static_cast<float>(moved.z);
    }
}

}  // namespace beyond
