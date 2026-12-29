// The hut in the south of the village (houses.h): a mat of golden reed on four pillars, the middle of which reaches further to the front. The
// pillars are blocks with faces, as the game draws them, and between the two in the middle one goes in.
#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/sheet.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

// The tiles of its mat, of its pillars and of the dark between them
constexpr bool is_of_hut(int tile) {
    const int column = tile % Sheet::kColumns, row = tile / Sheet::kColumns;
    return (column >= 15 && column <= 20 && row >= 89 && row <= 91) || ((column == 15 || column == 16) && row == 86);
}
bool is_mat(const Props& props, int column, int row) {
    const int tile = props.cell(Props::kOver, column, row).tile;
    return tile % Sheet::kColumns >= 17 && is_of_hut(tile) && tile / Sheet::kColumns >= 89;
}

class HutMaker {
public:
    // `front` is the part in the middle, which is built after the other one because it stands before that.
    HutMaker(Modeller& to, const Hut& hut, bool front)
        : to_(to), hut_(hut), front_(front), wide_(hut.columns * kTile), in_(hut.in * kTile), back_(front ? hut.rows * kTile + kOver : 1), end_((hut.rows + (front ? hut.out - 1 : 0)) * kTile + kOver),
          foot_((hut.rows + 1 + (front ? hut.out - 1 : 0)) * kTile) {}
    void make(bool snows) {
        for (const bool east : {false, true}) add_pillar(front_ ? in_ + (east ? wide_ - 2 * in_ - 2 * kTile : 0) : east ? wide_ - 2 * kTile : 0, east);
        add_boards();
        if (AllAround::is_on()) add_edges();
        if (snows) {
            if (front_) add_snowy_mat();
        } else {
            add_mat(false);
            add_binding(false);
        }
    }
    void add_inside();

private:
    static constexpr double kOver = 6;                  // so far the mat reaches over the last row that the game draws of it
    static constexpr double kTop = Hut::kHigh + 2.6;    // of the mat at its edges
    static constexpr double kBehind = 10, kInHigh = Hut::kHigh - 4;  // so far behind the pillars' feet the dark begins, and so high it is
    double left() const { return front_ ? in_ + 2 : 1; }
    double right() const { return wide_ - left(); }
    double roll(int which) const { return chance(hut_.seed, which, 260); }
    // It is arched a little, and hangs down at its edges.
    double top(double x, double y) const {
        const double across = x / wide_ * 2 - 1, down = y / ((hut_.rows + hut_.out - 1) * kTile + kOver) * 2 - 1;
        return kTop + 2.4 * (1 - across * across) * (1 - 0.6 * down * down);
    }
    void add_walls(double left, double back, double wide, double front, int number);
    void add_edges();
    void add_pillar(double x, bool east);
    void add_boards();
    void add_mat(bool snows);
    void add_binding(bool snows);
    void add_snowy_mat();

    Modeller& to_;
    const Hut& hut_;
    const bool front_;
    const double wide_, in_, back_, end_, foot_;
};

// The dark walls below both parts, and the way in between the pillars in the front
void HutMaker::add_inside() {
    const Paint wall = painted(Box::kSoot, Matter::kWood, 0.62, 0.7);
    constexpr double kInside = 14;
    const double line = foot_ - kBehind, from = in_ + 2 * kTile - 1, till = wide_ - from, back = line - kInside, middle = line - (hut_.out - 1) * kTile;
    const bool around = AllAround::is_on();
    if (around) add_walls(2.4, 3, wide_ - 4.8, middle, 0);
    else to_.block({3, 3, 0}, {wide_ - 3, middle, kInHigh}, 0.4, wall);
    to_.surface(1, 1, painted(Box::kHollow, Matter::kWood, 0.5, 1), [&](double across, double below) { return Vector{from + (till - from) * across, back, kInHigh * (1 - below)}; });
    constexpr int kBoards = 6;
    for (int i = 0; i < kBoards; i++) {
        const double deep = kInside / kBoards, y = back + i * deep, light = 0.05 + 0.45 * i * i / ((kBoards - 1.0) * (kBoards - 1.0));
        to_.surface(1, 1, painted(Box::kOlive, Matter::kWood, light, 1), [&](double across, double below) { return Vector{from + (till - from) * across, y + (deep - 0.3) * below, 0.3}; });
    }
    if (around) {
        add_walls(in_ + 2.4, back, from - in_ - 2.4, line, 1);
        add_walls(till, back, wide_ - in_ - 2.4 - till, line, 2);
    } else {
        to_.block({in_ + 3, back, 0}, {from, line, kInHigh}, 0.4, wall);
        to_.block({till, back, 0}, {wide_ - in_ - 3, line, kInHigh}, 0.4, wall);
    }
    // A sill with small teeth, as in the game
    const Paint stone = painted(Box::kMossStone, Matter::kStone, 0.86, 0.8);
    to_.block({from, line - 1, 0}, {till, line + 1.6, 1.6}, 0.4, stone);
    constexpr int kTeeth = 8;
    for (int i = 0; i < kTeeth; i++) {
        const double x = from + (till - from) * (i + 0.5) / kTeeth;
        to_.block({x - 0.55, line - 0.6, 1.2}, {x + 0.55, line + 1.2, 2.6}, 0.2, stone);
    }
}

// The game draws them black, because nobody gets there. Whoever walks around the hut (AllAround) sees courses of the same blocks as those of the pillars.
void HutMaker::add_walls(double left, double back, double wide, double front, int number) {
    const Paint dark = painted(Box::kMossStone, Matter::kStone, 0.88, 0.8), other = painted(Box::kMossStone, Matter::kStone, 1.04, 0.8), joint = painted(Box::kSoot, Matter::kStone, 0.6, 1);
    close_with_stones(to_, {left, back, wide, front - back, Hut::kHigh - 2}, {dark, other, joint, 9.4, 13}, hut_.seed + number);
}

// What carries the mat on the sides that the game does not show, and the reed from below
void HutMaker::add_edges() {
    const Paint beam = painted(Box::kBark, Matter::kWood, 0.95, 0.9), board = painted(Box::kOlive, Matter::kWood, 1, 0.9), reed = painted(Box::kDarkReed, Matter::kSand, 0.55, 1);
    const double from = left() + 0.6, till = right() - 0.6, first = front_ ? back_ - 3 : back_ + 0.6, last = end_ - 1;
    to_.surface(front_ ? 4 : 8, 4, reed, [&](double across, double below) { return Vector{from + (till - from) * across, last + (first - last) * below, Hut::kHigh + 0.4}; });
    for (const double x : {from + 0.6, till - 3.2}) {
        to_.block({x, first, Hut::kHigh - 6.4}, {x + 2.6, last, Hut::kHigh - 2.8}, 0.8, beam);
        to_.block({x - 0.5, first, Hut::kHigh - 3.0}, {x + 3.1, last, Hut::kHigh + 0.8}, 0.9, board);
    }
    if (front_) return;
    to_.block({from, first, Hut::kHigh - 6.4}, {till, first + 2.6, Hut::kHigh - 2.8}, 0.8, beam);
    to_.block({from - 0.4, first - 0.4, Hut::kHigh - 3.0}, {till + 0.4, first + 3.1, Hut::kHigh + 0.8}, 0.9, board);
}

// Three blocks on top of each other: one with a light field, one with a mouth, and one with the eyes. The one in the west leans a little.
void HutMaker::add_pillar(double x, bool east) {
    const Paint dark = painted(Box::kMossStone, Matter::kStone, 1, 0.8), light = painted(Box::kPaleMossStone, Matter::kStone, 1, 0.85), hollow = painted(Box::kSoot, Matter::kStone, 0.5, 1);
    const double middle = x + kTile + (roll(1 + east) - 0.5) * 0.5, face = foot_ - 1;
    Modeller wall = to_.upright({middle, face, 0});
    const auto put = [&](double left, double low, double right, double high, double from, double till, const Paint& paint, double round) { wall.block({left, -high, from}, {right, -low, till}, round, paint); };
    put(-7.4, 0, 7.4, 12.6, -13, 0, dark, 1.4);
    put(-5.6, 2.0, 5.6, 10.8, -0.4, 0.7, light, 0.8);
    put(-4.2, 3.4, 4.2, 9.4, 0.2, 1.1, painted(Box::kPaleMossStone, Matter::kStone, 0.86, 0.85), 0.6);
    const double turn = (roll(3 + east) - 0.5) * 0.7;
    put(-6.9 + turn, 13.2, 6.9 + turn, 25.0, -13, -0.6, dark, 1.6);
    // The mouth, with a tooth below it
    put(-4.0 + turn, 18.6, 4.0 + turn, 23.4, -1.2, -0.45, hollow, 0.3);
    put(-2.8 + turn, 19.4, 2.8 + turn, 21.0, -0.9, 0.3, light, 0.5);
    put(-1.7 + turn, 13.8, 1.7 + turn, 17.2, -0.9, 0.3, light, 0.6);
    const double other = (roll(5 + east) - 0.5) * 0.8;
    put(-6.6 + other, 25.6, 6.6 + other, Hut::kHigh - 1, -13, -1.4, dark, 1.6);
    for (const double side : {-1.0, 1.0}) put(other + side * 4.4 - 1.9, 29.6, other + side * 4.4 + 1.9, 35, -2, -0.5, dark, 1.0);
    put(-2.4 + other, 29.8, 2.4 + other, 34.6, -2, -1.15, hollow, 0.3);
    put(-3.6 + other, 27.0, 3.6 + other, 28.8, -1.8, -0.7, light, 0.5);
}

// Two at every edge that looks to the front, a light one over a dark one
void HutMaker::add_boards() {
    const auto add = [&](double from, double till) {
        to_.block({from, end_ - 3.4, Hut::kHigh - 6.4}, {till, end_ - 0.8, Hut::kHigh - 2.8}, 0.8, painted(Box::kBark, Matter::kWood, 0.95, 0.9));
        to_.block({from - 0.4, end_ - 3.4, Hut::kHigh - 3.0}, {till + 0.4, end_ + 0.1, Hut::kHigh + 0.8}, 0.9, painted(Box::kOlive, Matter::kWood, 1, 0.9));
    };
    if (front_) return add(in_ + 2.4, wide_ - in_ - 2.4);
    add(1.4, in_ + 2);
    add(wide_ - in_ - 2, wide_ - 1.4);
}

// Bundles of reed that go over and below each other by turns
void HutMaker::add_mat(bool snows) {
    constexpr double kCell = 4.4;
    const bool fine = to_.is_fine();
    const double from = left() + 2.6, till = right() - 2.6, first = front_ ? back_ - 3.4 : back_ + 2.6, last = end_ - (front_ ? 2.6 : 3.4);
    const int columns = std::max(static_cast<int>(std::lround((till - from) / kCell)), 1), rows = std::max(static_cast<int>(std::lround((last - first) / kCell)), 1);
    to_.surface(6, 4, painted(Box::kDarkReed, Matter::kSand, 0.72, 1), [&](double across, double below) {  // what one sees between them
        const double x = from + (till - from) * across, y = first + (last - first) * below;
        return Vector{x, y, top(x, y)};
    });
    if (snows) return;
    for (int i = 0; i < columns * rows; i++) {
        const int column = i % columns, row = i / columns;
        const bool along = (column + row) % 2;
        const double x = from + (till - from) * column / columns, y = first + (last - first) * row / rows, wide = (till - from) / columns, deep = (last - first) / rows;
        const double light = 0.93 + 0.07 * chance(hut_.seed + column, row, front_ ? 271 : 270);
        const Paint paint = painted(along ? Box::kReed : Box::kDarkReed, Matter::kSand, light, 1);
        to_.surface(fine ? 3 : 1, fine ? 3 : 1, paint, [&](double across, double below) {
            const double a = across * 2 - 1, b = below * 2 - 1, high = along ? (1 - a * a) * (1 - 0.35 * b * b) : (1 - b * b) * (1 - 0.35 * a * a);
            const double at_x = x + wide * across, at_y = y + deep * below;
            return Vector{at_x, at_y, top(at_x, at_y) + (fine ? 0.75 * high : 0.3)};
        });
    }
}

// A single blanket over both parts, with the binding still in sight around it. The snow hides the weave and the seam.
void HutMaker::add_snowy_mat() {
    std::vector<Corner> mat;
    Modeller roof(to_.space(), to_.is_fine(), mat);
    for (const bool front : {false, true}) HutMaker(roof, hut_, front).add_mat(true);
    SnowCap cap = snow_on_roof(to_.is_fine());
    cap.joins = 1.5;  // the smooth mat needs fewer faces than the rows of slates
    cover_with_snow(mat, cap);
    to_.corners().insert(to_.corners().end(), mat.begin(), mat.end());
    for (const bool front : {false, true}) HutMaker(to_, hut_, front).add_binding(true);
}

// A light band of finer reed goes around it, which a seam holds. It bends over the edge.
void HutMaker::add_binding(bool snows) {
    constexpr double kBand = 3.2;
    const Paint band = painted(Box::kPaleReed, Matter::kSand, 0.94, 0.9), seam = painted(Box::kOlive, Matter::kSand, 0.95, 1);
    const double from = left(), till = right(), first = front_ ? back_ - 3.4 : back_, inner = in_ + 2;
    // The way around, the hands of a clock turned back, so that the mat is always on its left.
    const std::vector<Dot> way = front_ ? std::vector<Dot>{{from, first}, {from, end_}, {till, end_}, {till, first}}
                                        : std::vector<Dot>{{wide_ - inner, end_}, {till, end_}, {till, first}, {from, first}, {from, end_}, {inner, end_}};
    const auto inwards = [&](size_t edge) {
        const double x = way[edge + 1].x - way[edge].x, y = way[edge + 1].y - way[edge].y, far = std::hypot(x, y);
        return Dot{y / far, -x / far};
    };
    // A corner of its inner side
    const auto within = [&](size_t at) {
        Dot place = way[at];
        for (const size_t edge : {at - 1, at}) {
            if (edge >= way.size() - 1) continue;  // before the first one, or after the last
            place.x += inwards(edge).x * kBand;
            place.y += inwards(edge).y * kBand;
        }
        return place;
    };
    for (size_t edge = 0; edge + 1 < way.size(); edge++) {
        const Dot outer[] = {way[edge], way[edge + 1]}, inside[] = {within(edge), within(edge + 1)};
        const auto on = [](const Dot (&line)[2], double part) { return Dot{line[0].x + (line[1].x - line[0].x) * part, line[0].y + (line[1].y - line[0].y) * part}; };
        const int pieces = to_.is_fine() ? std::max(static_cast<int>(std::hypot(outer[1].x - outer[0].x, outer[1].y - outer[0].y) / 6), 2) : 2;
        const bool straight = AllAround::is_on() && outer[0].y == end_ && outer[1].y == end_;
        to_.surface(pieces, to_.is_fine() && !straight ? 4 : 2, band, [&](double across, double below) {
            const Dot far = on(outer, across), near = on(inside, across);
            const double x = near.x + (far.x - near.x) * below, y = near.y + (far.y - near.y) * below;
            // The outside of the binding folds down to the top of the beam below the front edge.
            if (AllAround::is_on() && below == 1 && far.y == end_) return Vector{x, end_ - 0.8, Hut::kHigh + 0.8};
            return Vector{x, y, top(x, y) + 0.9 - 2.6 * below * below * below};
        });
        if (snows) continue;  // the seam is under the snow
        std::vector<Modeller::Knot> knots;
        for (int i = 0; i <= pieces; i++) {
            const Dot at = on(inside, static_cast<double>(i) / pieces);
            knots.push_back({{at.x, at.y, top(at.x, at.y) + 0.8}, 0.42});
        }
        to_.rod(knots, seam);
    }
}

}  // namespace

std::vector<Hut> find_huts(const Props& props) {
    std::vector<Hut> huts;
    for (int at = 0; at < props.width * props.height; at++) {
        const int column = at % props.width, row = at / props.width;
        if (props.cell(Props::kOver, column, row).tile != 89 * Sheet::kColumns + 18) continue;
        Hut hut;
        hut.left = column;
        hut.top = row;
        while (is_mat(props, column + hut.columns, row)) hut.columns++;
        while (is_mat(props, column, row + hut.rows)) hut.rows++;
        while (hut.in < hut.columns / 2 && !is_mat(props, column + hut.in, row + hut.rows)) hut.in++;
        while (is_mat(props, column + hut.in, row + hut.rows + hut.out)) hut.out++;
        hut.in = std::max(hut.in - 1, 0);  // the edge of that part lies with the walls
        const int foot = row + hut.rows + hut.out + Hut::kPillarRows;
        if (hut.columns < 8 || hut.rows < 3 || hut.out < 2 || foot > props.height) continue;
        hut.lower = props.is_on_lower(Props::kOver, column, row + hut.rows + 1 + Hut::kPillarRows);
        hut.x = props.x + column * kTile;
        hut.y = props.y + (row + Hut::kPillarRows) * kTile;
        hut.z = hut.lower ? kLowerFloor : 0;
        hut.seed = static_cast<int>(chance(column, row, props.width) * 4096);
        huts.push_back(hut);
    }
    return huts;
}

void add_inside(Modeller& to, const Hut& hut) { HutMaker(to, hut, true).add_inside(); }

void build_huts(PropBuilder& builder, Props& props, bool fine) {
    for (const Hut& hut : find_huts(props)) {
        const int plane = hut.lower ? Props::kLower : Props::kUpper;
        for (int at = 0; at < hut.columns * (hut.rows + hut.out + Hut::kPillarRows); at++) {
            for (const int there : {static_cast<int>(Props::kOver), plane}) {
                PropCell& cell = props.cells[static_cast<size_t>((there * props.height + hut.top + at / hut.columns) * props.width + hut.left + at % hut.columns)];
                if (is_of_hut(cell.tile)) cell.house = true;
            }
        }
        ModelSpace space;
        space.corner = {hut.x, hut.y, hut.z};
        space.right = {1, 0, 0};
        space.down = {0, 1, 0};
        space.out = {0, 0, 1};
        space.light = 0.88;
        space.light_out = 0.003;
        const int group = hut.lower ? Props::kOnLower : Props::kOnUpper;
        const auto foot_of = [&](bool front) { return hut.top + hut.rows + (front ? hut.out : 1) + Hut::kPillarRows; };
        // Whoever goes in stands before the dark in there and below the mat, as in the door of a house.
        std::vector<Corner> dark;
        Modeller inside(space, fine, dark);
        add_inside(inside, hut);
        builder.add_body({group, hut.top + Hut::kPillarRows, PropBuilder::kRoofTurn, hut.y, hut.x, foot_of(true)}, dark);
        for (const bool front : {false, true}) {
            const int foot = foot_of(front);
            std::vector<Corner> corners;
            Modeller to(space, fine, corners);
            HutMaker(to, hut, front).make(props.snows);
            builder.add_body({group, foot, PropBuilder::kRoofTurn, props.y + foot * kTile, hut.x}, corners);
            for (const bool east : {false, true}) {
                const double in = (front ? hut.in + 1.0 : 1.0) * kTile;
                builder.add_foot(foot, hut.x + (east ? hut.columns * kTile - in : in), props.y + foot * kTile - 6, hut.z, 9, 8, 200, false);
            }
        }
    }
}

}  // namespace beyond
