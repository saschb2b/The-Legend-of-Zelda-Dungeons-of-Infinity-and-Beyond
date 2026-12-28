#include "view/coal_pits.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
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
constexpr double kHigh = 7, kBed = 3.2;

// The game's lamp burns right over it and is stronger than all other light. So everything here has a much darker colour than it is seen in.
Paint stone(int tone) { return painted(Box::of_wall(kMines, tone), Matter::kStone, 0.6); }
Paint sooty() { return painted(Box::kSootyStone, Matter::kStone, 0.5); }
Paint cold() { return painted(Box::kCoal, Matter::kRough, 0.6); }
Paint embers(Box::Colour colour) { return painted(colour, Matter::kFire); }

// It has eight corners. This is its plan so far inside of its outermost edge, as the hands of a clock go, from the left end of its north side on.
Outline eight_corners(double wide, double deep, double inside) {
    constexpr double kCorner = 5, kLess = 0.586;  // that a corner is cut off by, for each pixel further inside
    const double left = 0.4 + inside, right = wide - left, back = 5 + inside, front = deep - 2 - inside, cut = kCorner - kLess * inside;
    return {{left + cut, back}, {right - cut, back}, {right, back + cut}, {right, front - cut}, {right - cut, front}, {left + cut, front}, {left, front - cut}, {left, back + cut}};
}

// Its sides by the corners where they begin, what is further away first.
constexpr size_t kAround[] = {0, 7, 1, 6, 2, 5, 3, 4};
struct Edge {
    double inside, z;
};
// One face for each of these sides, from an edge to another one further inside
void add_strip(Modeller& to, double wide, double deep, const Edge& from, const Edge& till, const Paint& paint) {
    const Outline outer = eight_corners(wide, deep, from.inside), inner = eight_corners(wide, deep, till.inside);
    for (const size_t side : kAround) {
        to.grounded().shell(1, 1, paint, [&](double across, double below) {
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
        for (const Coal& one : kHeap) {
            const int own = seed + 11 * number++;
            if (!to.is_fine() && one.heat == 1 && number % 2) continue;
            const auto roll = [&](int which) { return chance(own, which, 264); };
            const Vector at{x + one.x + 0.5 * (roll(0) - 0.5), y + one.y + 0.5 * (roll(1) - 0.5), kBed};
            const double size = 1.04 + 0.21 * roll(2), high = (1.6 + 0.35 * one.heat) * (0.9 + 0.3 * roll(3));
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
    const Edge lip{3.4, kHigh}, bed{4, kBed};
    add_strip(to, wide, deep, lip, bed, sooty());
    const auto fill = [&](const Edge& edge, const Paint& paint, bool underside) {
        const Outline corners = eight_corners(wide, deep, edge.inside);
        for (size_t i = 0; i < 3; i++) {
            to.surface(1, 1, paint, [&](double a, double b) {
                const size_t j = i + (b > 0);
                const Dot& p = corners[(a > 0) != underside ? j + 1 : (8 - j) % 8];
                return Vector{p.x, p.y, edge.z};
            });
        }
    };
    // Soot blackens the ash between the lumps. Even this dark bed catches the light of the forge.
    fill(bed, painted(Box::kSootyStone, Matter::kRough, 0.5), false);
    lay_coals(to, wide, deep, seed);
    // The wall stone of the forge, cut back at the corners. The inside edge catches the glow.
    const Edge foot{0.6, 0}, neck{0, 5.9}, worn{0.6, kHigh}, inner{2.6, kHigh};
    add_strip(to, wide, deep, foot, neck, stone(1));
    add_strip(to, wide, deep, neck, worn, stone(2));
    add_strip(to, wide, deep, worn, inner, stone(1));
    add_strip(to, wide, deep, inner, lip, embers(Box::kGlow));
    if (AllAround::is_on()) fill(foot, sooty(), true);
    const double front = eight_corners(wide, deep, 0)[4].y;
    Modeller rim = to.grounded().mounted();
    for (double y = 16; y <= deep - 12; y += kTile) {
        for (const double x : {1.0, wide - 3.8}) rim.block({x, y - 1.5, kHigh}, {x + 2.8, y + 1.5, kHigh + 1.15}, 0.4, stone(2));
    }
    // A smith rests the iron here. The lip widens towards the top, with a stud to either side.
    for (double x = 2 * kTile; x + 8 < wide; x += 4 * kTile) {
        to.grounded().tapered({x - 3, front - 0.9, x + 3, front + 0.5, 0}, {x - 5, front - 0.9, x + 5, front + 1, kHigh + 0.35}, 0.5, stone(2));
        for (const double side : {-6.6, 6.6}) rim.block({x + side - 1.4, front - 3.2, kHigh}, {x + side + 1.4, front - 0.6, kHigh + 1.25}, 0.5, stone(2));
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
            // The stone and the ground around it have some of its light.
            add_gleam(corners, {x + wide / 2, y + deep / 2, z + 3}, {wide * 0.8, 0, 0}, {0, -deep * 0.85, 0}, PaintBox::kHotGlow, 0.16);
            builder.add_body({plane == Props::kLower ? Props::kOnLower : Props::kOnUpper, foot, PropBuilder::kBodyTurn, y + deep, x}, corners);
            builder.add_foot(foot, x + wide / 2, y + deep / 2, z, wide / 2 + 3, deep / 2 + 1, 200, false);
        }
    }
}

}  // namespace beyond
