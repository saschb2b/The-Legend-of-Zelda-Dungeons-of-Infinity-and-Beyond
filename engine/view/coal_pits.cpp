#include "view/coal_pits.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/gleams.h"
#include "view/models.h"
#include "view/prop_builder.h"
#include "view/rocks.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr int kLeft = 118, kTop = 76, kSize = 4;  // where the sheet has them

// The row of the picture that a tile of a pit belongs to, or -1.
int row_in_pit(const Props& props, int plane, int column, int row) {
    const PropCell& cell = props.cell(plane, column, row);
    const int across = cell.tile % Sheet::kColumns - kLeft, down = cell.tile / Sheet::kColumns - kTop;
    return cell.prop.shape == Prop::kBuilt && across >= 0 && across < kSize && down >= 0 && down < kSize ? down : -1;
}
bool begins(const Props& props, int plane, int column, int row) {
    return row_in_pit(props, plane, column, row) == 0 && props.cell(plane, column, row).tile % Sheet::kColumns == kLeft;
}

// --- The basin -------------------------------------------------------------------------------------------------------

using Paint = Modeller::Paint;

constexpr int kMines = 9;  // of the paint box
constexpr double kHigh = 7, kBed = 2;

// The game's lamp burns right over it and is stronger than all other light. So everything here has a much darker colour than it is seen in.
Paint iron(int tone) { return painted(Box::of_wall(kMines, tone), Matter::kIron, 0.6); }
Paint sooty() { return painted(Box::kSootyStone, Matter::kIron, 0.5); }
Paint cold() { return painted(Box::kCoal, Matter::kRough, 0.6); }
Paint embers(Box::Colour colour) { return painted(colour, Matter::kFire); }

// It has eight corners. This is its plan so far inside of its outermost edge, as the hands of a clock go, from the left end of its north side on.
Outline eight_corners(double wide, double deep, double inside) {
    constexpr double kCorner = 7.4, kLess = 0.586;  // that a corner is cut off by, for each pixel further inside
    const double left = 0.4 + inside, right = wide - left, back = kHigh + inside, front = deep - 2.2 - inside, cut = kCorner - kLess * inside;
    return {{left + cut, back}, {right - cut, back}, {right, back + cut}, {right, front - cut}, {right - cut, front}, {left + cut, front}, {left, front - cut}, {left, back + cut}};
}

// Its sides by the corners where they begin, what is further away first: all of them, and those whose outer side one sees
constexpr size_t kAround[] = {0, 7, 1, 6, 2, 5, 3, 4}, kInView[] = {6, 2, 5, 3, 4};
struct Edge {
    double inside, z;
};
// One face for each of these sides, from an edge to another one further inside
template <size_t kCount>
void add_strip(Modeller& to, double wide, double deep, const Edge& from, const Edge& till, const Paint& paint, const size_t (&sides)[kCount]) {
    const Outline outer = eight_corners(wide, deep, from.inside), inner = eight_corners(wide, deep, till.inside);
    for (const size_t side : sides) {
        to.surface(1, 1, paint, [&](double across, double below) {
            const Dot& at = (below < 0.5 ? outer : inner)[across < 0.5 ? side : (side + 1) % outer.size()];
            return Vector{at.x, at.y, below < 0.5 ? from.z : till.z};
        });
    }
}

// The coals lie as the game has drawn them: seven that glow brightest, in the middle of others that are red, and around these some that go out. Each
// is so far from the middle of its heap and so large, and this is how much it glows, from 1 to 3.
struct Coal {
    double x, y, wide, deep;
    int heat;
};
constexpr double kHeapWide = 16, kHeapDeep = 24;
constexpr Coal kHeap[] = {{-5.6, -10, 1, 0.9, 1}, {5.6, -10, 1, 0.9, 1}, {-1.8, -9.9, 1.9, 1.5, 1}, {1.9, -9.7, 1.8, 1.5, 1}, {-4.6, -7.9, 1.6, 1.3, 1}, {4.7, -8, 1.6, 1.3, 1},
                          {-2.6, -7.3, 1.4, 1.2, 2}, {2.6, -7.3, 1.4, 1.2, 2}, {0, -5.2, 2.3, 2.2, 3}, {-5.1, -4.3, 1.5, 1.5, 3}, {5.1, -4.3, 1.5, 1.5, 3},
                          {-7.4, -2.4, 1.2, 1.5, 1}, {7.4, -2.6, 1.2, 1.5, 1}, {-5, -1.4, 1.6, 1.3, 2}, {5, -1.3, 1.6, 1.3, 2}, {-1.8, -1.5, 1.6, 1.3, 2}, {1.7, -1.4, 1.6, 1.3, 2},
                          {-6.8, 1.3, 1.3, 1.3, 1}, {6.8, 1.4, 1.3, 1.3, 1}, {-3.8, 1.2, 1.5, 1.3, 2}, {3.8, 1.2, 1.5, 1.3, 2}, {0, 1.6, 2.2, 1.6, 3},
                          {-7.2, 4.8, 1.2, 1.4, 1}, {7.2, 4.6, 1.2, 1.4, 1}, {-4.6, 4.1, 1.9, 1.2, 3}, {4.7, 4.1, 1.9, 1.2, 3}, {0, 5.6, 2.3, 1.8, 3},
                          {-4, 7, 1.6, 1.2, 2}, {4, 7, 1.6, 1.2, 2}, {0, 8.4, 1.8, 1.2, 2}, {-5.4, 9.4, 1.3, 1.2, 1}, {5.4, 9.5, 1.3, 1.2, 1}, {-2.3, 10.4, 1.6, 1.2, 1}, {2.2, 10.3, 1.6, 1.2, 1}};

void lay_coals(Modeller& to, double wide, double deep, int seed) {
    // In a larger basin there are more of these heaps.
    const Outline bed = eight_corners(wide, deep, 5.4);
    const int across = std::max(static_cast<int>(std::lround((wide - 2 * kTile) / kHeapWide)), 1), below = std::max(static_cast<int>(std::lround((deep - 3 * kTile) / kHeapDeep)), 1);
    int number = 0;
    for (int heap = 0; heap < across * below; heap++) {
        const double x = wide / 2 + (heap % across - (across - 1) / 2.0) * kHeapWide, y = (bed[0].y + bed[4].y) / 2 - 0.4 + (heap / across - (below - 1) / 2.0) * kHeapDeep;
        to.plate(oval({x, y}, 7.4, 10.6, to.is_fine() ? 16 : 8), {x, y}, kBed, kBed + 0.3, 0.1, embers(Box::kDullGlow));
        for (const Coal& one : kHeap) {
            const int own = seed + 11 * number++;
            if (!to.is_fine() && one.heat == 1 && number % 2) continue;
            const auto roll = [&](int which) { return chance(own, which, 264); };
            const Vector at{x + one.x + 0.5 * (roll(0) - 0.5), y + one.y + 0.5 * (roll(1) - 0.5), kBed};
            const double size = 1.06 + 0.16 * roll(2), high = (1.6 + 0.35 * one.heat) * (0.9 + 0.3 * roll(3));
            // It is hottest above, where one looks into it.
            constexpr Box::Colour kAbove[] = {Box::kDullGlow, Box::kGlow, Box::kHotGlow};
            const Paint side = one.heat == 1 ? cold() : embers(kAbove[one.heat - 2]);
            const Fireside top{at + Vector{0, 2, 12}, embers(kAbove[one.heat - 1])};
            add_rock(to, at, {one.wide * size, one.deep * size, high}, side, own, true, &top);
        }
    }
}

}  // namespace

// Its upper edge says how wide it is, and its left one how deep. What lies between them is no part of it.
std::vector<CoalPit> find_coal_pits(const Props& props, int plane) {
    std::vector<CoalPit> pits;
    for (int row = 0; row < props.height; row++) {
        for (int column = 0; column < props.width; column++) {
            if (!begins(props, plane, column, row)) continue;
            CoalPit pit{column, row, 1, 1};
            while (row_in_pit(props, plane, column + pit.columns, row) == 0 && !begins(props, plane, column + pit.columns, row)) pit.columns++;
            while (row_in_pit(props, plane, column, row + pit.rows) > 0) pit.rows++;
            if (pit.columns >= kSize && pit.rows >= kSize) pits.push_back(pit);
        }
    }
    return pits;
}

void add_coal_pit(Modeller& to, double wide, double deep, int seed) {
    // What one sees of its inside: from the glowing edge down to the bed.
    const Edge lip{3.4, kHigh}, bed{5.4, kBed};
    add_strip(to, wide, deep, lip, bed, sooty(), kAround);
    to.plate(eight_corners(wide, deep, bed.inside), {wide / 2, deep / 2}, kBed - 0.6, kBed, 0.2, cold());
    lay_coals(to, wide, deep, seed);
    // The tub is of iron as brown as the rock there. Its foot is a little narrower than its brim, and that overhangs it.
    const Edge foot{2, 0}, neck{1.3, 4.6}, below{0, 4.4}, above{0, 6.4}, worn{0.6, kHigh}, inner{3.6, kHigh};
    add_strip(to, wide, deep, foot, neck, sooty(), kInView);
    const double front = eight_corners(wide, deep, 0)[4].y;
    for (const double x : {7.6, wide / 2, wide - 7.6}) to.tapered({x - 2.6, front - 4, x + 2.6, front + 0.2, 0}, {x - 1.8, front - 4, x + 1.8, front - 0.6, 3.6}, 0.7, iron(1));
    add_strip(to, wide, deep, below, above, iron(1), kInView);
    add_strip(to, wide, deep, above, worn, iron(2), kAround);
    add_strip(to, wide, deep, worn, inner, iron(1), kAround);
    // It is red hot where the coals lie next to it.
    to.cord(eight_corners(wide, deep, lip.inside), kHigh + 0.1, 0.62, embers(Box::kGlow));
    // Straps hold it together, where the game has drawn its joints.
    for (double y = 12 + kHigh; y < deep - 10; y += kTile) {
        for (const double x : {0.0, wide - 4.4}) to.block({x, y - 1, 3.4}, {x + 4.4, y + 1, kHigh + 0.9}, 0.6, iron(2));
    }
    for (double x = 2 * kTile; x < wide; x += 2 * kTile) {
        for (const double side : {-5.0, 5.0}) to.block({x + side - 1, front - 4.4, 3.4}, {x + side + 1, front + 0.4, kHigh + 0.9}, 0.6, iron(2));
    }
}

void build_coal_pits(PropBuilder& builder, Props& props, bool fine) {
    for (const int plane : {Props::kLower, Props::kUpper}) {
        for (const CoalPit& pit : find_coal_pits(props, plane)) {
            for (int at = 0; at < pit.columns * pit.rows; at++) {
                const int column = pit.left + at % pit.columns, row = pit.top + at / pit.columns;
                if (row_in_pit(props, plane, column, row) >= 0) props.cells[static_cast<size_t>((plane * props.height + row) * props.width + column)].whole = true;
            }
            const double x = props.x + pit.left * kTile, y = props.y + pit.top * kTile, wide = pit.columns * kTile, deep = pit.rows * kTile, z = plane == Props::kLower ? kLowerFloor : 0;
            const int foot = pit.top + pit.rows;
            std::vector<Corner> corners;
            Modeller to(space_on_floor(x, y, z, 0, 0), fine, corners);
            add_coal_pit(to, wide, deep, static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 263) * 4096));
            // The iron and the ground around it have some of its light.
            add_gleam(corners, {x + wide / 2, y + deep / 2, z + 3}, {wide * 0.8, 0, 0}, {0, -deep * 0.85, 0}, PaintBox::kHotGlow, 0.16);
            builder.add_body({plane == Props::kLower ? Props::kOnLower : Props::kOnUpper, foot, PropBuilder::kBodyTurn, y + deep, x}, corners);
            builder.add_foot(foot, x + wide / 2, y + deep / 2, z, wide / 2 + 3, deep / 2 + 1, 200, false);
        }
    }
}

}  // namespace beyond
