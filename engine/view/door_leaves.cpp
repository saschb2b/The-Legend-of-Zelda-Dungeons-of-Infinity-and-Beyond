#include "view/door_leaves.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/all_around.h"
#include "view/carvings.h"
#include "view/paint_box.h"
#include "view/pilasters.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kHigh = DoorLeaf::kHigh, kMiddle = 16, kLeft = 6.6, kRight = 25.4;
constexpr int kBeam = 8;  // rows of the drawing over the opening

// The colour of a pixel in the opening
Paint colour_of(int along, int down, Matter::Kind matter) { return {static_cast<double>(along), static_cast<double>(kBeam + down), matter}; }
// Holes and gaps are as narrow as the black lines that are taken out of the drawing (Structure::take_lines), so they cannot have a colour from there.
Paint hole_paint() { return painted(PaintBox::kBlack, Matter::kStone, 0.5); }
Paint gap_paint(int kind) { return wall_paint(kind, 0, 0.4); }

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
    const Paint dark = hole_paint(), shade = colour_of(10, 1, Matter::kIron), main = colour_of(12, 2, Matter::kIron), light = colour_of(12, 8, Matter::kIron);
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

// The skull of a beast fills the opening: a pale band over its brow, two slanted holes below it, and three teeth on the floor.
void add_skull(Modeller& to, int kind) {
    const Paint black = gap_paint(kind), shade = wall_paint(kind, 2, 1), main = wall_paint(kind, 3, 0.95), light = wall_paint(kind, 4, 1.1);
    to.block({kLeft, -0.6, -2.6}, {kRight, kHigh, -1}, 0.4, black);
    // Its jaw: the outer teeth are the longest.
    for (const double side : {-1.0, 1.0}) {
        const double x = kMiddle + side * 6.2;
        to.tapered({x - 1.7, 12, x + 1.7, 22.6, -1.4}, {x - 1.1, 12, x + 1.1, 21.4, 1.2}, 0.8, shade, 0.4);
    }
    to.tapered({kMiddle - 2.8, 10, kMiddle + 2.8, 22, -1.4}, {kMiddle - 2, 10, kMiddle + 2, 20.8, 1.7}, 0.9, shade, 0.5);
    to.plate(mirrored({{14.4, 19}, {12.6, 17.6}, {11, 19.4}, {8.4, 18.4}, {7.2, 13.4}, {6.8, 7}, {7.6, 1.6}, {9.4, -0.6}, {kMiddle, -0.6}}, kMiddle), {kMiddle, 9}, -1.2, 1.7, 1.5, main, 0.8);
    for (const double side : {-1.0, 1.0}) to.plate(on_side(side, {{8.9, 8.6}, {12.4, 8.4}, {14, 11}, {14.2, 14}, {12.6, 14.5}, {10.4, 12.4}}), {kMiddle + side * 4.1, 11}, 1, 2.45, 0.1, black);
    to.tapered({kMiddle - 2.4, 7, kMiddle + 2.4, 18.6, 1.4}, {kMiddle - 1.3, 7, kMiddle + 1.3, 17.6, 3}, 0.9, main, 0.3);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [side](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.rod({{at(5.4, 5, 2.4), 1.3}, {at(7.2, 6, 2.2), 1.3}, {at(7.8, 9, 1.7), 0.8}}, light);
        to.rod({{at(6.2, 15.2, 1.8), 0.45}, {at(4.4, 16.8, 2.1), 0.7}, {at(2.4, 16.2, 2.4), 0.45}}, main);
    }
    to.plate({{10.8, 1.9}, {21.2, 1.9}, {22.2, 4}, {21.4, 6.9}, {10.6, 6.9}, {9.8, 4}}, {kMiddle, 4.4}, 1.4, 3.5, 0.9, light, 0.5);
}

// The same beast in a wall at the side that is of rubble (Moldorm's rocks). There one looks along it, and whatever is small would be rubble, too: so it is
// one pale bone from edge to edge, and only its eyes are holes.
void add_plain_skull(Modeller& to, int kind) {
    const Paint black = hole_paint(), shade = wall_paint(kind, 3, 0.9), main = painted(PaintBox::kGreyLinen, Matter::kClay), light = painted(PaintBox::kPaleSteel, Matter::kClay);
    to.block({kLeft, -0.6, -2.6}, {kRight, kHigh, 0}, 0.4, shade);
    to.plate(mirrored({{11.4, 22.8}, {9.8, 17}, {6.8, 12.6}, {6.8, 1}, {8.4, -0.6}, {kMiddle, -0.6}}, kMiddle), {kMiddle, 9}, -0.4, 1.8, 0.9, main, 0.6);
    for (const double side : {-1.0, 1.0}) to.plate(on_side(side, {{8.8, 8.6}, {12.2, 8.6}, {13.8, 11}, {13.4, 13.8}, {11.2, 13.8}, {9.2, 11.6}}), {kMiddle + side * 4.6, 11.2}, 1.2, 2.5, 0.1, black);
    for (const double x : {-3.0, 0.0, 3.0}) to.plate({{kMiddle + x - 1.2, 17.4}, {kMiddle + x + 1.2, 17.4}, {kMiddle + x + 0.9, 22.6}, {kMiddle + x - 0.9, 22.6}}, {kMiddle + x, 20}, 1.4, 2.4, 0.5, main);
    to.plate({{9, 1.4}, {23, 1.4}, {24.2, 3.4}, {22.8, 6.4}, {9.2, 6.4}, {7.8, 3.4}}, {kMiddle, 3.9}, 1.6, 3.2, 0.8, light, 0.4);
}

// --- Locked doors ------------------------------------------------------------------------------------------------------------------------

struct Woods {
    Paint back, plank, dark_plank, band, dark_band;
};

// In a wall at the side the game's camera looks along the leaves, so of two things beside each other the nearer one hides a little of the other and has to come after it.
bool is_right_nearer(const Modeller& to) { return to.to_viewer().x > -1e-6; }
// The planks of one leaf in that order. The first of them is the one at the hinges.
std::array<int, 3> planks_of(const Modeller& to, double side) {
    if ((side < 0) == is_right_nearer(to)) return {0, 1, 2};
    return {2, 1, 0};
}

// Planks beside each other, held by three bands of iron with bolts. A lock hides those that are next to the joint.
void add_banded(Modeller& to, double side, const Woods& woods, bool has_lock) {
    add_block(to, side, {kLeft, 0, -2.8}, {kMiddle - 0.1, kHigh, -1.8}, 0.3, woods.back);
    constexpr double kEnds[] = {kLeft, 9.7, 12.9, kMiddle - 0.1};
    for (const int i : planks_of(to, side)) add_block(to, side, {kEnds[i] + 0.1, 0, -1.8}, {kEnds[i + 1] - 0.1, kHigh - 0.4, -0.2}, 0.7, i % 2 ? woods.plank : woods.dark_plank, 0.2);
    for (const double y : {1.0, 11.6, 19.6}) {
        add_block(to, side, {kLeft, y, -0.8}, {kMiddle - 0.1, y + 2.7, 0.7}, 0.6, woods.band);
        for (const double x : {9.6, 13.6}) {
            if (!has_lock || x < 12 || y < 5) to.ball({kMiddle + side * (kMiddle - x), y + 1.35, 0.7}, {0.7, 0.7, 0.6}, woods.dark_band, Modeller::kStud);
        }
    }
}

// Old boards, some of them broken, and one that was nailed across
void add_old(Modeller& to, double side, const Woods& woods, bool has_lock) {
    add_block(to, side, {kLeft, 0, -2.8}, {kMiddle - 0.1, kHigh, -1.8}, 0.3, woods.back);
    struct Board { double left, right, top, foot, out, lean; };
    constexpr Board kBoards[] = {{6.8, 10.2, 0.4, 22.6, -0.5, 0.2}, {10.6, 13.2, 0, 20.6, -0.2, -0.3}, {13.4, 15.9, 0.6, 22.2, -0.6, 0.1}};
    for (const int number : planks_of(to, side)) {
        const Board& board = kBoards[number];
        const auto x = [&](double at) { return side < 0 ? at : 2 * kMiddle - at; };
        const double from = std::min(x(board.left), x(board.right)), until = std::max(x(board.left), x(board.right));
        to.plate({{from + board.lean, board.top}, {until + board.lean, board.top}, {until, board.foot - 1.6}, {until - 0.9, board.foot}, {from + (until - from) * 0.45, board.foot - 0.9}, {from, board.foot - 0.2}},
                 {(from + until) / 2, 11}, -1.8, board.out + 0.4, 0.6, board.lean < 0 ? woods.dark_plank : woods.plank, 0.2);
    }
    const double tilt = side * 0.5;
    to.plate(on_side(side, {{kLeft, 12 + tilt}, {kMiddle - 0.1, 12.3}, {kMiddle - 0.1, 15}, {kLeft, 14.8 + tilt}}), {kMiddle + side * 5, 13.5}, -0.4, 1, 0.6, woods.band);
    for (const double x : {3.4, 7.4}) {
        if (!has_lock || x > 5) to.ball({kMiddle + side * x, 13.5 + tilt * 0.5, 1}, {0.55, 0.55, 0.5}, woods.dark_band, Modeller::kStud);
    }
}

// A short strip comes down from the band at the head and lies over the joint of both leaves. Each of them has its half of it.
void add_strip(Modeller& to, double side, const Paint& paint) {
    add_block(to, side, {kMiddle - 1, 3.6, -0.6}, {kMiddle, 7.8, 0.5}, 0.3, paint);
}

// The outline of a keyhole, so far outside of the hole itself: around its round head, down a shank as wide as the drawn one, and closed at its foot. It goes as the hands
// of a clock do, from the left of its foot to the left of its foot, and says which way is out.
struct Keyhole {
    std::vector<Dot> at, out;
};
Keyhole keyhole(double more, int dots) {
    constexpr double kHead = 11.9, kFoot = 18.9, kPi = 3.14159265;
    // It is a little taller than wide, and its line thicker where it lies across, because all of that is seen shorter from above.
    const double wide = 2.05 + more, tall = 2.2 + 1.3 * more, half = 1 + more, waist = std::asin(half / wide), foot = kFoot + 1.4 * more;
    Keyhole line;
    const auto add = [&line](const Dot& at, const Dot& out) { line.at.push_back(at), line.out.push_back(out); };
    add({kMiddle - half, foot}, {-0.7, 0.7});
    for (int i = 0; i <= dots; i++) {
        const double turn = waist + (2 * kPi - 2 * waist) * i / dots;
        const Dot way{-std::sin(turn), std::cos(turn)};
        add({kMiddle + way.x * wide, kHead + way.y * tall}, i % dots ? way : Dot{i ? 1.0 : -1.0, 0});
    }
    add({kMiddle + half, foot}, {0.7, 0.7});
    add(line.at.front(), line.out.front());
    return line;
}

// A golden bead around a keyhole, and a dark line around that. It lies flat on the boards and on the band across them, so it can be told from far away by nothing but its form.
void add_lock(Modeller& to, const Paint& gold, const Paint& dark_gold, const Paint& dark) {
    using Skin = Modeller::Skin;
    const bool fine = to.is_fine();
    const int dots = fine ? 10 : 8;
    constexpr double kFlat = 1.35, kHigher = 2.05, kBack = -0.2, kHollow = 1.2;  // It clears the bolts of the bands, its back is that of the boards, and the hole is deeper.
    struct Line {
        double more, z, aside, light = 1;  // `aside`: so much of it looks out of the keyhole, or below 0 into it
    };
    const auto skin_of = [&](const Line& line) {
        const Keyhole there = keyhole(line.more, dots);
        std::vector<Skin> all;
        for (size_t i = 0; i < there.at.size(); i++) {
            all.push_back({{there.at[i].x, there.at[i].y, line.z}, unit({there.out[i].x * line.aside, there.out[i].y * line.aside, 1 - 0.6 * std::fabs(line.aside)}), line.light, {}});
        }
        return all;
    };
    const auto between = [&](const Line& outer, const Line& inner, const Paint& paint) { to.row(skin_of(outer), skin_of(inner), paint); };

    // The hole reaches a little below the bead. Its faces go from side to side.
    const std::vector<Skin> hole = skin_of({0.05, kHollow, 0});
    for (size_t low = 0, high = hole.size() - 2; low + 1 < high; low++, high--) {
        const size_t over = low + 1, beside = high - 1;
        to.face({hole[over], hole[beside], hole[high], hole[low]}, dark);
    }
    if (fine) between({0.35, kHigher, -0.5}, {0, kHollow, -1, 0.75}, dark_gold);  // The bead before it hides a part of what goes down to the hole.
    if (fine || AllAround::is_on()) between({1.9, kBack, 1}, {1.9, kFlat, 1}, dark);
    between({1.9, kFlat, 0}, {0.95, kFlat, 0}, dark);
    // From far away the bead is a flat band, and only its light tells that it is round.
    if (fine) between({1.05, kFlat, 0.9}, {0.35, kHigher, -0.1}, gold);
    else between({1.05, kFlat + 0.1, 0.45}, {0, kHollow, -0.3, 0.92}, gold);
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
constexpr int kCaves = 5, kRocks = 10;

}  // namespace

ModelSpace leaf_space(const WallFrame& frame) {
    const ModelSpace wall = space_before_wall(frame);
    ModelSpace space;
    switch (frame.looks()) {
        case WallFrame::kNorth: space = wall.laid({0, -1.6, kHigh}, {0, 0, -1}, {0, 1, 0}); break;
        case WallFrame::kSouth: space = wall.laid({0, -20.4, 9.8}, {0, 18.4 / kHigh, -7.2 / kHigh}, {0, 0.25, 0.7}); break;
        default: space = wall.laid({0, -3.4, kHigh}, {0, 4 / kHigh, -1}, {0, 0.55, 0.1}); break;
    }
    // The lintel keeps the light from its upper end.
    space.light = 0.60;
    space.light_down = 0.018;
    space.light_out = 0.05;
    space.least = 0.45;
    return space;
}

void build_door_leaf(Modeller& to, const DoorLeaf& leaf) {
    const int kind = std::clamp(leaf.kind, 0, kFloorKinds - 1);
    if (leaf.part == DoorLeaf::kShutter) {
        if (kind == kRocks && (leaf.side == WallFrame::kWest || leaf.side == WallFrame::kEast)) add_plain_skull(to, kind);
        else if (kHasSkull[kind]) add_skull(to, kind);
        else add_demon(to);
        return;
    }
    const Paint gap = gap_paint(kind);
    const bool crossed = kind == kCaves && leaf.side == WallFrame::kNorth, old = kIsOld[kind] || crossed;
    const Woods woods = old ? Woods{gap, colour_of(12, 2, Matter::kWood), colour_of(8, 2, Matter::kWood), colour_of(8, 10, Matter::kWood), colour_of(10, 2, Matter::kIron)}
        : Woods{gap, colour_of(8, 6, Matter::kWood), colour_of(7, 6, Matter::kWood), colour_of(8, 1, Matter::kIron), colour_of(8, 2, Matter::kIron)};
    const bool has_lock = leaf.part == DoorLeaf::kLocked && !crossed;
    const double further = is_right_nearer(to) ? -1 : 1;
    for (const double side : {further, -further}) {
        if (leaf.part == DoorLeaf::kLock || leaf.part == (side < 0 ? DoorLeaf::kRightHalf : DoorLeaf::kLeftHalf)) continue;
        if (old) {
            add_old(to, side, woods, has_lock);
        } else {
            add_banded(to, side, woods, has_lock);
            add_strip(to, side, colour_of(15, 3, Matter::kIron));
        }
    }
    if (leaf.part == DoorLeaf::kLeftHalf || leaf.part == DoorLeaf::kRightHalf) return;
    if (crossed) add_crossed(to, colour_of(12, 8, Matter::kWood), colour_of(11, 8, Matter::kWood), hole_paint());
    else add_lock(to, colour_of(13, 8, Matter::kGold), colour_of(15, 6, Matter::kGold), painted(PaintBox::kDarkSlate, Matter::kStone, 0.22));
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
