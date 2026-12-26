#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/solids.h"

// What has boards, drawers and doors. Each has the front of its drawing, row by row, so one knows it at once: its planks and posts, how many
// drawers it has, the light edges of those, and what stands in it.

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.75, kGrownUp); }
Paint honey(double light = 0.92) { return wood(Box::kHoney, light); }

// Where a case stands and how large it is, in rows of its drawing: its foot, the edge between its front and its top, and the far end of that.
// So its front is as high here as the drawing has it, and its top as deep.
struct Case {
    double wide, foot, edge, top, tall;  // and how many rows the drawing has
    double side = 3.6;                   // how thick its posts are

    double front() const { return (foot - tall * 0.171) / 0.829; }
    double high() const { return (foot - edge) / 0.559; }
    double back() const { return front() - (edge - top) / 0.829; }
    double line(double row) const { return (row - foot) / 0.559; }  // as seen from the front (Modeller::upright)
    double level(double row) const { return (row - tall * 0.171 + high() * 0.559) / 0.829; }  // on its top
};

// Its ends and its back, as deep as its top is
void close_case(Modeller& to, const Case& size) {
    const double back = size.back() + 0.4, high = size.high() - 1.8, left = 0.9, wide = size.wide - 2 * left, deep = size.front() - 0.4 - back;
    const bool is_shallow = deep < 10;
    Boarding how{deep, high, is_shallow ? 1.8 : 2.8, 2.6};
    how.frame = upright(Box::kBrown, 0.96);
    how.plain = upright(Box::kDark, 0.98);
    if (high > 36) how.middle = high * 0.56;
    for (const Side side : {Side::kEast, Side::kWest}) {
        Modeller there = seen_from(to, side, left, back, wide, deep);
        add_boarding(there, how);
    }
    how.wide = wide;
    how.frame = upright(Box::kDark, 1.05);
    how.plain = upright(Box::kUmber, 1.1);
    how.board = 6;
    Modeller behind = seen_from(to, Side::kBack, left, back, wide, deep);
    add_boarding(behind, how);
}

// It is open in front, and dark inside.
void begin_case(Modeller& to, const Case& size) {
    const double front = size.front(), back = AllAround::is_on() ? size.back() + 0.6 : front - 8;
    const double left = AllAround::is_on() ? 2 : 0.8, inner = AllAround::is_on() ? std::max(front - 5, size.back() + 3.2) : front - 5;  // before the boards of its back
    if (AllAround::is_on()) close_case(to, size);
    to.block({left, back, 0}, {size.wide - left, front - 0.6, 2.4}, 0.4, wood(Box::kUmber, 0.8));
    to.surface(1, 2, painted(Box::kUmber, Matter::kWood, 0.5, 0.8, kGrownUp), [&](double across, double below) { return Vector{1.4 + (size.wide - 2.8) * across, inner, (size.high() - 1) * (1 - below)}; });
}
// A board with its light edge on this row. The one above it leaves little light on its top. Returns how high something stands on it.
double add_shelf_board(Modeller& to, const Case& size, double row, bool is_pale = false) {
    const double left = size.side - 0.8, right = size.wide - size.side + 0.8, front = size.front(), z = -size.line(row);
    const int strips = to.is_fine() ? 2 : 1;
    for (int i = 0; i < strips; i++) {
        const double light = to.is_fine() ? 0.22 + 0.2 * i : 0.3;
        to.surface(1, 1, wood(Box::kDark, light, 1), [&](double across, double below) { return Vector{left + (right - left) * across, front - 5 + 3.6 * (i + below) / strips, z - 0.2}; });
    }
    to.block({left, front - 2.6, std::max(z - 3.4, 0.0)}, {right, front - 0.9, z - 1.4}, 0.3, wood(Box::kDark));
    to.block({left, front - 2.4, z - 1.9}, {right, front - 0.3, z}, 0.45, is_pale ? wood(Box::kPine, 0.95) : honey());
    return z;
}
// Two posts, lighter where they begin, and the planks between them
void add_posts(Modeller& to, const Case& size) {
    const double front = size.front(), back = size.back(), high = size.high(), turn = high * 0.72;
    for (const double x : {0.6, size.wide - size.side}) {
        const double right = x + size.side - 0.6;
        to.block({x + 0.1, front - 4, 0}, {right - 0.1, front + 0.1, turn + 0.4}, 0.5, upright(Box::kDark, 1.02));
        to.block({x, front - 4, turn}, {right, front + 0.3, high - 0.6}, 0.5, upright(Box::kBrown));
        to.block({x, back, high - 2}, {right, front + 0.5, high + 0.3}, 0.6, honey());
        if (!to.is_fine()) continue;
        const double middle = (x + right) / 2;
        for (const double y : {back + 1.4, front - 1.4}) to.ball({middle, y, high + 0.3}, {0.6, 0.55, 0.3}, wood(Box::kDark));
        for (const double z : {2.6, turn + 1.4}) to.ball({middle, front + 0.3, z}, {0.6, 0.3, 0.6}, wood(Box::kUmber));
    }
}
void add_planks(Modeller& to, const Case& size, double left, double right, std::initializer_list<double> joints) {
    const double high = size.high();
    to.block({left + 0.2, size.back() + 0.6, high - 2.2}, {right - 0.2, size.front() - 0.6, high - 0.6}, 0.2, wood(Box::kDark, 0.85));
    double from = size.back();
    int number = 0;
    const auto lay = [&](double till) {
        to.block({left, from + 0.14, high - 1.6}, {right, till - 0.14, high + 0.1 * (number % 2)}, 0.5, honey(number % 2 ? 0.88 : 0.93));
        from = till;
        number++;
    };
    for (const double joint : joints) lay(size.level(joint));
    lay(size.front() + 0.2);
    // The edge below them, in the shade of the light ones
    to.block({left, size.front() - 1.6, high - 5}, {right, size.front() + 0.1, high - 1.4}, 0.4, wood(Box::kBrown, 1.02));
}
void add_top(Modeller& to, const Case& size, std::initializer_list<double> joints) {
    add_planks(to, size, size.side + 0.5, size.wide - size.side - 0.5, joints);
    add_posts(to, size);
}

// A drawer that stands out a little, light along its upper edge, between two rows
void add_drawer(Modeller& front, const Case& size, double left, double right, double top, double bottom, const Paint& edge, const Paint& body) {
    front.block({left, size.line(top), -1.4}, {right, size.line(bottom), 0.5}, 0.4, body);
    front.block({left, size.line(top), -1}, {right, size.line(top) + 1.7, 0.95}, 0.45, edge);
}
// Room for two fingers, and the lip below it
void add_pull(Modeller& front, const Case& size, double x, double row, double half = 1) {
    if (front.is_fine()) front.block({x - half, size.line(row), 0.3}, {x + half, size.line(row + 1), 0.62}, 0.1, wood(Box::kUmber, 0.55));
    front.block({x - half, size.line(row + 1), 0.4}, {x + half, size.line(row + 2) - 0.2, 1.5}, 0.35, honey());
}

// What stands on boards. `foot` is where, and a pot is `half` as wide to each side. A large one has a lid. Of the others whoever looks down on them
// sees the far rim as well, and between the two how dark it is inside.
void add_pot(Modeller& to, const Vector& foot, double half, double high, const Paint& paint, bool has_ears, bool has_lid = false) {
    add_half(to, foot, {{half * 0.6, 0}, {half * 0.96, high * 0.24}, {half, high * 0.5}, {half * 0.8, high * 0.8}, {half * 0.66, high * 0.88}, {half * 0.74, high}}, paint);
    // What goes around its upper end, from its middle outwards: how far, and how much higher than the pot is
    const auto top = [&](std::initializer_list<Dot> steps, const Paint& own) {
        const std::vector<Dot> all(steps);
        const int rows = static_cast<int>(all.size()) - 1;
        to.surface(to.is_fine() ? (half > 2.2 ? 12 : 8) : 6, rows, own, [&](double across, double below) {
            const Dot& step = all[static_cast<size_t>(std::lround(below * rows))];
            const double angle = -2 * kPi * across;
            return Vector{foot.x + std::cos(angle) * half * step.x, foot.y + std::sin(angle) * half * step.x * 0.9, foot.z + high + half * step.y};
        });
    };
    if (has_lid) {
        top({{0.02, 0.32}, {0.4, 0.26}, {0.7, 0.06}, {0.78, 0}}, paint);
        top({{0.02, 0.62}, {0.2, 0.52}, {0.14, 0.3}}, paint);
    } else {
        Paint inside = paint;
        inside.light *= 0.5;
        top({{0.02, -0.1}, {0.6, -0.02}}, inside);
        top({{0.56, 0}, {0.76, 0.02}}, paint);
    }
    if (!has_ears) return;
    for (const double side : {-1.0, 1.0}) to.rod({{{foot.x + side * half * 0.7, foot.y + 0.4, foot.z + high * 0.86}, 0.5}, {{foot.x + side * half * 0.96, foot.y + 0.6, foot.z + high * 1.02}, 0.6}, {{foot.x + side * half * 1.04, foot.y + 0.8, foot.z + high * 0.66}, 0.45}}, paint);
}
// The eye looks down into a shelf, and the next board would cut off what stands further in. So all of it stands close to the edge of its own.
double at_edge(const Case& size) { return size.front() - 2.3; }
// Of coloured glass, as pointed as a drop
void add_drop_flask(Modeller& to, const Vector& foot, double high) {
    const Paint glass = painted(Box::kBlueGlass, Matter::kGlass, 1.15, 0.85), light = painted(Box::kPaleGlass, Matter::kGlass, 1.1, 1);
    add_half(to, foot, {{1.7, 0}, {2.6, high * 0.2}, {2.5, high * 0.42}, {1.4, high * 0.66}, {0.8, high * 0.86}, {0.9, high}}, glass);
    to.ball({foot.x + 0.4, foot.y + 1.9, foot.z + high * 0.36}, {1.2, 0.7, high * 0.24}, light);
    if (to.is_fine()) to.ball({foot.x - 0.7, foot.y + 2.3, foot.z + high * 0.4}, {0.5, 0.3, high * 0.12}, painted(Box::kLinen, Matter::kGlass, 1.1));
}
// Books in wine red, paper and copper, side by side as the drawings have them. No two are as high, one or two are missing, and some lean.
void add_books(Modeller& to, double left, double right, double front, double z, double high, int seed) {
    const Paint wine = painted(Box::kWine, Matter::kCloth, 1.08, 0.8), paper = painted(Box::kPaper, Matter::kCloth, 0.95, 0.8), copper = painted(Box::kSpice, Matter::kCloth, 1.1, 0.8);
    double x = left;
    for (int i = 0; x < right - 1.2; i++) {
        const auto own = [&](int which) { return chance(seed, i, which); };
        const int kind = i % 3;  // a broad one with its title on paper, a thin one of copper, and a broad red one with a band
        const double thick = std::min((kind == 1 ? 1.3 : 2.2) + 0.4 * own(201), right - x), tall = high * (kind == 1 ? 0.72 + 0.2 * own(202) : 0.84 + 0.16 * own(202)), at = front - 0.5 * own(203);
        const double gap = 0.5 + 0.5 * own(204);
        if (own(205) < 0.05) {
            x += thick + gap;
            continue;
        }
        const double lean = own(206) < 0.10 ? 0.9 : 0;
        const auto put = [&](double low, double top, double out, const Paint& paint) {
            to.surface(1, 2, paint, [&](double across, double below) {
                const double up = below < 0.6 ? top : low;
                return Vector{x + 0.1 + (thick - 0.2) * across + lean * up / tall, below < 0.4 ? at - 2.6 : at + out, z + up};
            });
        };
        if (kind == 0) {
            put(0, tall, 0, wine);
            put(tall * 0.1, tall * 0.76, 0.12, paper);
        } else {
            put(0, tall, 0, kind == 1 ? copper : wine);
            if (to.is_fine()) put(tall * 0.78, tall * 0.9, 0.12, kind == 1 ? wine : paper);
        }
        x += thick + gap + lean * 0.6;
    }
}

// Two large jars and three flasks of blue glass, five jugs, and five bowls
void add_jar_shelf(Modeller& to, int) {
    const Case size{48, 38.6, 12, 0.8, 40};
    begin_case(to, size);
    const double at = at_edge(size);
    const Paint pale = painted(Box::kPaleMauve, Matter::kGlaze, 1), mauve = painted(Box::kMauve, Matter::kGlaze, 1.1);
    double z = add_shelf_board(to, size, 33);
    for (const double x : {8.6, 16.6, 24.4, 31.6, 39.4}) add_pot(to, {x, at, z}, 2.8, 2.9, x > 15 && x < 32 ? pale : mauve, true);
    z = add_shelf_board(to, size, 28);
    add_pot(to, {8, at, z}, 2, 5.4, pale, false);
    add_pot(to, {11.8, at, z}, 1.2, 4.4, mauve, false);
    add_pot(to, {17, at, z}, 2, 5.4, pale, false);
    add_pot(to, {20.4, at, z}, 1.1, 4.2, mauve, false);
    add_pot(to, {25, at, z}, 2.8, 4.9, pale, true);
    add_pot(to, {33.4, at, z}, 2.6, 4.2, mauve, true);
    add_pot(to, {40, at, z}, 2.8, 4.2, mauve, true);
    z = add_shelf_board(to, size, 21, true);
    for (const double x : {9.6, 18.8}) add_pot(to, {x, at, z}, 3.4, 4.7, pale, true, true);
    for (const double x : {27.6, 33.8, 39.8}) add_drop_flask(to, {x, at, z}, 7.6);
    // Its foot has two panels.
    Modeller front = to.upright({0, size.front(), 0});
    for (const double left : {5.8, 26.0}) front.block({left, size.line(36), -1}, {left + 16.2, size.line(38.4), 0.3}, 0.5, wood(Box::kDark));
    add_top(to, size, {3.4, 8.4});
}

// A counter with four jugs on it, two iron stands beside them, and copper bowls below
void add_jug_shelf(Modeller& to, int seed) {
    const Case size{48, 30.6, 18.2, 10.4, 32, 3};
    begin_case(to, size);
    const double at = at_edge(size), high = size.high();
    const Paint copper = painted(Box::kSpice, Matter::kGlaze, 1), rose = painted(Box::kRose, Matter::kGlaze, 1);
    for (const double row : {29.0, 24.0}) {
        const double z = add_shelf_board(to, size, row);
        for (const double x : {11.6, 20.6, 27.8, 36.0}) add_pot(to, {x, at, z}, row > 25 ? 2.4 : 2.8, row > 25 ? 3.1 : 3.8, chance(seed, static_cast<int>(x + row), 212) < 0.5 ? copper : rose, false);
    }
    for (const double x : {0.8, 44.6}) to.block({x, size.front() - 4, 0}, {x + 2.6, size.front() - 0.1, high - 1}, 0.4, upright(Box::kBrown, 0.9));
    to.block({0.2, size.back(), high - 2}, {47.8, size.front() + 0.4, high}, 0.7, honey(0.96));
    to.block({0.6, size.front() - 1.6, high - 4}, {47.4, size.front() + 0.1, high - 1.6}, 0.4, wood(Box::kBrown));
    to.rod({{{1, size.back() + 0.4, high}, 0.5}, {{47, size.back() + 0.4, high}, 0.5}}, wood(Box::kDark));
    const Paint iron = painted(Box::kSoot, Matter::kIron, 1.2);
    const double line = size.level(15);
    for (const double x : {5.4, 42.6}) {
        for (const double side : {-1.0, 0.0, 1.0}) to.rod({{{x + side * 2.4, line + (side == 0 ? 1.6 : 0.4), high + 0.4}, 0.5}, {{x, line, high + 2.6}, 0.7}}, iron);
        to.rod({{{x, line, high + 2}, 0.6}, {{x, line, high + 12}, 0.55}}, iron);
        to.turned(x, line, {{0.6, high + 11.4}, {1.7, high + 12.4}, {1.8, high + 14.4}, {1.2, high + 14.6}, {0.01, high + 13.8}}, iron);
        to.ball({x, line + 0.5, high + 14.6}, {1.1, 1, 1.2}, painted(Box::kAmber, Matter::kGlaze, 1.05));
    }
    int number = 0;
    for (const double x : {11.6, 20.6, 27.6, 36.0}) add_ring_jug(to, {x + 0.4 * chance(seed, number, 213), line + 0.4, high}, 3.3 + 0.2 * chance(seed, number, 214)), number++;
}

// Everything that anybody in the village has written down, below a pale board in its frame
void add_bookcase(Modeller& to, int seed) {
    const Case size{48, 31, 9.6, 0.4, 32, 3.4};
    begin_case(to, size);
    const double high = size.high(), front = size.front();
    for (const double row : {29.4, 24.0, 17.0}) add_books(to, 4.6, size.wide - 4.6, front - 0.9, add_shelf_board(to, size, row), row > 29 ? 6.4 : row > 20 ? 7.8 : 8.8, seed + static_cast<int>(row));
    for (const double x : {1.4, size.wide - 4}) {
        to.block({x, front - 4, 0}, {x + 2.6, front + 0.1, high - 1.4}, 0.5, upright(Box::kBrown));
        to.rod({{{x + (x < 9 ? 1.1 : 1.5), front + 0.2, 1}, 0.55}, {{x + (x < 9 ? 1.1 : 1.5), front + 0.2, high - 2}, 0.55}}, upright(Box::kHoney, 0.95));
    }
    to.block({0.2, size.back(), high - 2}, {47.8, front + 0.5, high}, 0.7, honey());
    to.block({0.8, front - 1.6, high - 3.6}, {47.2, front + 0.2, high - 1.6}, 0.4, wood(Box::kBrown));
    to.plate(rounded(2.8, size.level(1.4), 45.2, size.level(7.2), 0.5), {24, size.level(4.3)}, high - 0.3, high + 0.06, 0.05, wood(Box::kDark));
    to.plate(rounded(3, size.level(2), 45, size.level(7), 0.6), {24, size.level(4.5)}, high - 0.3, high + 0.3, 0.2, wood(Box::kPine, 0.96));
}

// The low ones have a light board in a dark frame on top.
constexpr double kLowFoot = 23.4;
Case low_case(double wide, double from = 0) { return {wide, kLowFoot, 6.4 + from, 0.8 + from, 24, 2.2}; }
void end_low_case(Modeller& to, const Case& size, double from = 0) {
    const double high = size.high(), front = size.front(), middle = size.wide / 2;
    for (const double x : {0.6, size.wide - 2.2}) to.block({x, front - 4, 0}, {x + 1.6, front + 0.1, high - 1}, 0.4, upright(Box::kBrown));
    to.block({0.3, size.back(), high - 2.4}, {size.wide - 0.3, front + 0.3, high}, 0.6, wood(Box::kDark, 1.1));
    to.block({0.6, front - 1.4, high - 3}, {size.wide - 0.6, front + 0.35, high - 1.2}, 0.4, wood(Box::kBrown, 1.05));
    for (const double x : {0.4, size.wide - 1.8}) to.block({x, front - 1.4, high - 2.6}, {x + 1.4, front + 0.5, high - 0.8}, 0.4, honey());
    if (to.is_fine()) to.plate(rounded(1.9, size.level(1.8 + from), size.wide - 1.9, size.level(5 + from), 0.5), {middle, size.level(3.4 + from)}, high - 0.2, high + 0.2, 0.15, wood(Box::kBrown));
    to.plate(rounded(2.8, size.level(2 + from), size.wide - 2.8, size.level(4.2 + from), 0.5), {middle, size.level(3.1 + from)}, high, high + 0.5, 0.25, honey(0.96));
}
void add_low_drawers(Modeller& to, double wide, std::initializer_list<double> pulls) {
    const Case size = low_case(wide);
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    for (const double row : {20.0, 16.0, 12.0, 8.0}) {
        add_drawer(front, size, 2.9, wide - 2.9, row, row + 3.2, honey(), wood(Box::kBrown, 1.02));
        for (const double x : pulls) add_pull(front, size, x, row + 1.1);
    }
    end_low_case(to, size);
}
void add_long_drawers(Modeller& to, int) { add_low_drawers(to, 32, {8, 24}); }
void add_short_drawers(Modeller& to, int) { add_low_drawers(to, 16, {8}); }
// Four trays that one pulls out
void add_trays(Modeller& to, int seed) {
    const Case size = low_case(16);
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    for (const double row : {20.0, 16.0, 12.0, 8.0}) {
        const double out = 0.5 * chance(seed, static_cast<int>(row), 215);
        front.block({3, size.line(row), -3}, {13, size.line(row + 1.2), -0.8}, 0.4, wood(Box::kBrown, 0.9));
        front.block({3.9, size.line(row + 0.9), -1.4}, {13, size.line(row + 2.1), 0.5 + out}, 0.5, honey());
        front.block({1, size.line(row + 2), -1.4}, {15, size.line(row + 3), 0.3}, 0.35, wood(Box::kBrown));
    }
    end_low_case(to, size);
}
void add_low_books(Modeller& to, double wide, int seed) {
    const Case size = low_case(wide);
    begin_case(to, size);
    for (const double row : {22.0, 14.0}) add_books(to, 3, wide - 2.8, size.front() - 0.9, add_shelf_board(to, size, row), 9.2, seed + static_cast<int>(row));
    end_low_case(to, size);
}
void add_long_books(Modeller& to, int seed) { add_low_books(to, 32, seed); }
void add_short_books(Modeller& to, int seed) { add_low_books(to, 16, seed); }
void add_niche(Modeller& to, int) {
    const Case size = low_case(16, 3);
    begin_case(to, size);
    const double z = add_shelf_board(to, size, 22);
    to.block({2.4, size.front() - 4.4, z}, {13.6, size.front() - 2.6, z + 3}, 0.4, wood(Box::kDark, 0.9));
    add_ring_jug(to, {8, size.front() - (AllAround::is_on() ? 2 : 2.8), z + 0.2}, 3.2);
    end_low_case(to, size, 3);
}

// Night looks through twelve panes. In the game they are of the same blue.
void add_glass_case(Modeller& to, int) {
    const Case size{32, 38.6, 13, 0.8, 40};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    for (const double row : {34.2, 36.2}) front.block({4, size.line(row), -1.2}, {28, size.line(row + 1.6), 0.2}, 0.4, wood(Box::kUmber, 1.25));
    front.block({4.2, size.line(13.8), -1}, {27.8, size.line(34), 0}, 0.4, painted(Box::kNight, Matter::kGlaze, 1.1));
    for (int i = 0; i < 12; i++) {
        const int column = i % 4, row = i / 4;
        const double x = 6 + column * 5 + (column > 1 ? 1 : 0), top = size.line(15 + row * 6), bottom = size.line(20 + row * 6), light = column < 2 ? x + 1.4 : x + 2.6;
        front.plate(rounded(x, top, x + 4, bottom, 0.5), {x + 2, (top + bottom) / 2}, -0.1, 0.5, 0.3, painted(Box::kBlueGlass, Matter::kGlass, 1.1));
        front.plate(rounded(x + 0.8, top + 1.4, x + 3.4, bottom - 1.6, 0.5), {x + 2.1, (top + bottom) / 2}, 0.4, 0.75, 0.2, painted(Box::kPaleGlass, Matter::kGlass, 1.05), 0.2);
        if (to.is_fine()) front.block({light - 0.35, top + 1.2, 0.6}, {light + 0.35, bottom - 0.8, 0.95}, 0.15, painted(Box::kLinen, Matter::kGlass, 0.8));
    }
    add_top(to, size, {3.4, 8.4});
}

// The head of a case that is bent like the lid of a chest. Its light middle is one board, and its front has a pale rim. `arch` is how many rows
// its middle is above its ends.
void add_round_top(Modeller& to, const Case& size, double arch, double middle_wide) {
    const double front = size.front(), back = size.back(), low = size.high(), rise = arch / 0.559, half = size.wide / 2 - 0.6, middle = size.wide / 2;
    const auto bend = [&](double across) {  // from -1 to 1
        const double at = std::fabs(across);
        return low + rise * std::sqrt(std::max(1 - at * at * at, 0.0));
    };
    const int columns = to.is_fine() ? 16 : 8;
    const auto roof = [&](double from, double till, double over, const Paint& paint) {
        to.surface(columns, 1, paint, [&](double across, double below) {
            const double at = from + (till - from) * across;
            return Vector{middle + at * half, back + (front + 0.5 - back) * below, bend(at) + over};
        });
    };
    const double part = middle_wide / size.wide;
    roof(-1, -part, 0, wood(Box::kBrown));
    roof(part, 1, 0, wood(Box::kBrown));
    roof(-part, part, 0.05, honey(0.95));
    // Its front, and the rim that follows its edge
    Modeller face = to.upright({middle, front, 0});
    Outline outline;
    for (int i = 0; i <= 12; i++) {
        const double at = -1 + i / 6.0;
        outline.push_back({at * half, -bend(at) + 0.3});
    }
    outline.push_back({half, -low + 3});
    outline.push_back({-half, -low + 3});
    face.plate(outline, {0, -low - 1}, -1.4, 0.3, 0.3, wood(Box::kBrown, 1.04));
    if (AllAround::is_on()) to.set({middle, back + 0.4, 0}, {-1, 0, 0}, {0, 0, -1}, {0, -1, 0}).plate(outline, {0, -low - 1}, -1.4, 0.3, 0.3, wood(Box::kDark, 1.04));
    std::vector<Modeller::Knot> rim;
    for (int i = 0; i <= 12; i++) {
        const double at = -1 + i / 6.0;
        rim.push_back({{at * (half - 0.2), -bend(at) + 0.4, 0.2}, 0.6});
    }
    face.rod(rim, honey(1));
}

// A house for glasses: a barrel roof with a boss in its gable, and jars in red, green and amber
void add_glasses(Modeller& to, int) {
    const Case size{32, 38.8, 18, 7, 40};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    for (const double left : {5.0, 18.6}) {
        front.block({left, size.line(34.6), -1.4}, {left + 9, size.line(38), 0.2}, 0.5, wood(Box::kDark, 0.95));
        front.block({left, size.line(37), 0}, {left + 9, size.line(38), 0.6}, 0.3, wood(Box::kBrown));
    }
    struct Glass {
        double x, half;
        PaintBox::Colour colour;
    };
    const double at = size.front() - 2.6;
    const auto fill = [&](double row, std::initializer_list<Glass> glasses) {
        const double z = add_shelf_board(to, size, row);
        for (const Glass& glass : glasses) {
            add_half(to, {glass.x, at, z}, {{glass.half * 0.9, 0}, {glass.half, 1}, {glass.half, 6.8}, {glass.half * 0.8, 7.8}}, painted(glass.colour, Matter::kGlass, 1.1, 0.85));
            to.ball({glass.x, at, z + 8}, {glass.half * 0.8, glass.half * 0.7, 0.8}, wood(Box::kDark));
            if (to.is_fine() && glass.colour == Box::kScarlet) add_half(to, {glass.x, at + 0.14, z}, {{glass.half, 3}, {glass.half, 4.6}}, painted(Box::kPaper, Matter::kCloth, 0.95));
        }
    };
    fill(32.2, {{8, 1.9, Box::kAmber}, {11.8, 1.6, Box::kAmber}, {15, 1.6, Box::kLeaf}, {18.6, 1.7, Box::kEmber}, {21.6, 1.4, Box::kScarlet}, {25, 1.7, Box::kAmber}});
    fill(25.2, {{8, 1.8, Box::kScarlet}, {11.8, 1.8, Box::kScarlet}, {15, 1.5, Box::kLeaf}, {18, 1.5, Box::kForest}, {20.8, 1.5, Box::kAmber}, {24.8, 1.9, Box::kScarlet}});
    for (const double x : {2.4, 26.6}) to.block({x, size.front() - 4, 0}, {x + 3, size.front() + 0.1, size.high()}, 0.5, upright(Box::kDark, 1.05));
    add_round_top(to, size, 7, 17);
    // Its gable: a round boss between two triangles
    for (const double side : {-1.0, 1.0}) front.plate(side < 0 ? Outline{{8.6, size.line(17)}, {11.6, size.line(14)}, {11.8, size.line(17)}} : Outline{{20.2, size.line(17)}, {20.4, size.line(14)}, {23.4, size.line(17)}}, {16 + side * 5.2, size.line(16.2)}, 0.2, 0.7, 0.2, wood(Box::kDark));
    front.ball({16, size.line(15.4), 0.3}, {3.4, 4.2, 0.7}, wood(Box::kUmber, 1.1));
    front.ball({16, size.line(15.4), 0.5}, {2.7, 3.4, 1.5}, wood(Box::kDark, 1.15));
}

// Two doors that meet below an arch, each with a ring to pull, and a drawer under them
void add_wardrobe(Modeller& to, int) {
    const Case size{24, 38.6, 12.6, 0.8, 40, 2.4};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    const Paint door = upright(Box::kBrown, 1.04), panel = upright(Box::kDark, 1.08), dark = wood(Box::kUmber, 0.75);
    front.block({2, size.line(12.8), -1.4}, {22, size.line(38), -0.2}, 0.4, wood(Box::kUmber, 0.9));
    add_drawer(front, size, 4.2, 19.8, 33.8, 37, wood(Box::kBrown), wood(Box::kDark));
    add_pull(front, size, 12, 34.6);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double far) { return 12 + side * far; };
        Outline half{{x(0.4), size.line(32.4)}, {x(0.4), size.line(14)}, {x(4.4), size.line(14.2)}, {x(6.4), size.line(15)}, {x(8), size.line(16.6)}, {x(8.6), size.line(18.4)}, {x(8.6), size.line(32.4)}};
        if (side < 0) std::reverse(half.begin(), half.end());
        front.plate(half, {x(4.4), size.line(24)}, -0.6, 0.7, 0.5, door);
        front.block({std::min(x(0.8), x(8.2)), size.line(28.8), 0.5}, {std::max(x(0.8), x(8.2)), size.line(32), 1}, 0.4, panel);
        front.rod({{{x(0.9), size.line(14.5), 0.7}, 0.5}, {{x(4.4), size.line(14.6), 0.7}, 0.55}, {{x(6.4), size.line(15.4), 0.7}, 0.55}, {{x(8), size.line(17.2), 0.7}, 0.4}}, wood(Box::kPine, 1));
        front.cord(oval({x(3.5), size.line(25.2)}, 1.9, 3.4, to.is_fine() ? 14 : 8), 1.1, 0.5, painted(Box::kSoot, Matter::kIron, 1.05));
        front.ball({x(3.5), size.line(22.6), 1.2}, {0.9, 1.1, 0.8}, painted(Box::kPine, Matter::kGold, 0.95));
    }
    front.block({11.6, size.line(13.6), -0.4}, {12.4, size.line(32.4), 0.5}, 0.2, dark);
    add_planks(to, size, 0.6, 23.4, {6.6, 10.4});
    for (const double x : {0.6, 21.4}) to.block({x, size.front() - 4, 0}, {x + 2, size.front() + 0.2, size.high() - 4}, 0.5, upright(Box::kBrown, 0.98));
}

// Four drawers, each a little darker than the one above it
void add_drawers(Modeller& to, int seed) {
    const Case size{24, 38.6, 12.6, 0.8, 40, 2.4};
    begin_case(to, size);
    // One is not quite closed.
    const int open = static_cast<int>(chance(seed, 0, 219) * 7);
    const double rows[] = {15, 21, 27, 31.4}, ends[] = {20, 26, 30.6, 35};
    to.block({2, size.front() - 2, 0}, {22, size.front() - 0.2, size.high() - 4}, 0.4, wood(Box::kUmber, 0.9));
    for (int i = 3; i >= 0; i--) {
        Modeller drawer = to.upright({0, size.front() + (i == open ? 1 : 0), 0});
        add_drawer(drawer, size, 3.8, 20.2, rows[i], ends[i], i < 2 ? honey() : wood(Box::kBrown), upright(i ? Box::kDark : Box::kBrown, 1.05));
        add_pull(drawer, size, 12, rows[i] + 1.7, 1.2);
    }
    add_planks(to, size, 0.6, 23.4, {6.8});
    for (const double x : {0.6, 21.4}) to.block({x, size.front() - 4, 0}, {x + 2, size.front() + 0.2, size.high() - 4}, 0.5, upright(Box::kBrown, 0.98));
}
// Below a bent lid two drawers with long pulls, and two small doors
void add_cabinet(Modeller& to, int) {
    const Case size{24, 38.4, 15.6, 4.8, 40, 2.4};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front(), 0});
    front.block({2, size.line(16), -1.4}, {22, size.line(36), -0.2}, 0.4, wood(Box::kUmber, 0.75));
    for (const double left : {4.0, 12.6}) front.block({left, size.line(29.6), -1}, {left + 7.4, size.line(33.8), 0.5}, 0.5, upright(Box::kDark));
    add_drawer(front, size, 3.6, 20.4, 24, 29, wood(Box::kBrown), wood(Box::kDark, 1.04));
    add_drawer(front, size, 3.6, 20.4, 17, 23, wood(Box::kBrown, 1.1), wood(Box::kBrown, 1));
    for (const double row : {19.0, 26.0}) {
        front.block({9, size.line(row + 0.6), 0.4}, {15, size.line(row + 2.2), 0.7}, 0.3, wood(Box::kUmber, 0.8));
        front.block({9.6, size.line(row), 0.4}, {14.4, size.line(row + 1.1), 1.7}, 0.5, honey(1));
    }
    front.block({1.4, size.line(34.4), -1.4}, {22.6, size.line(36.6), 0.3}, 0.5, wood(Box::kDark, 0.95));
    for (const double x : {0.8, 21.2}) to.block({x, size.front() - 4, 0}, {x + 2, size.front() + 0.2, size.high()}, 0.5, upright(Box::kBrown, 0.98));
    add_round_top(to, size, 4, 12);
}

// Two large jars, three cups and two bowls
void add_dishes(Modeller& to, int) {
    const Case size{24, 38.6, 12.6, 0.8, 40, 2.4};
    begin_case(to, size);
    const double at = at_edge(size);
    const Paint white = painted(Box::kRosy, Matter::kGlaze, 1.12), pale = painted(Box::kPaleMauve, Matter::kGlaze, 1.02), mauve = painted(Box::kMauve, Matter::kGlaze, 1.1);
    double z = add_shelf_board(to, size, 35);
    for (const double x : {8, 16}) add_pot(to, {x, at, z}, 2.8, 4.1, mauve, true);
    z = add_shelf_board(to, size, 28.6);
    for (const double x : {7.0, 12.4, 17.0}) add_pot(to, {x, at, z}, x > 10 && x < 14 ? 1.4 : 1.9, x > 10 && x < 14 ? 4.8 : 6.2, pale, false);
    z = add_shelf_board(to, size, 21.2, true);
    for (const double x : {7.4, 16.6}) add_pot(to, {x, at, z}, 3.4, 4.7, white, true, true);
    add_planks(to, size, 0.6, 23.4, {6.8, 10.6});
    for (const double x : {0.6, 21.4}) to.block({x, size.front() - 4, 0}, {x + 2, size.front() + 0.2, size.high() - 4}, 0.5, upright(Box::kBrown, 0.98));
}
void add_small_dishes(Modeller& to, int) {
    const Case size{24, 38.4, 20.4, 9, 40, 2.4};
    begin_case(to, size);
    const double at = at_edge(size);
    const Paint cream = painted(Box::kCream, Matter::kGlaze, 1.1), old = painted(Box::kSandStone, Matter::kGlaze, 0.9);
    double z = add_shelf_board(to, size, 35);
    for (const double x : {7.6, 16.4}) add_pot(to, {x, at, z}, 2.8, 4.4, old, true);
    z = add_shelf_board(to, size, 28.2, true);
    for (const double x : {7.4, 16.6}) add_pot(to, {x, at, z}, 3.4, 4.7, cream, true, true);
    for (const double x : {0.8, 21.2}) to.block({x, size.front() - 4, 0}, {x + 2, size.front() + 0.2, size.high()}, 0.5, upright(Box::kBrown, 0.98));
    add_round_top(to, size, 4, 12);
}

constexpr VillageBody kShelves[] = {
    {62, 80, add_jar_shelf, 24, 33, 25.6, 9, false}, {68, 81, add_jug_shelf, 24, 27, 25.6, 6.4, false}, {74, 81, add_bookcase, 24, 26, 25.6, 7.4, false}, {58, 85, add_glass_case, 16, 33, 17.6, 9, false},
    {62, 85, add_glasses, 16, 33, 17.6, 9, false}, {66, 85, add_wardrobe, 12, 33, 13.6, 9, false}, {69, 85, add_drawers, 12, 33, 13.6, 9, false}, {72, 85, add_cabinet, 12, 33, 13.6, 9, false},
    {75, 85, add_dishes, 12, 33, 13.6, 9, false}, {78, 85, add_small_dishes, 12, 33, 13.6, 9, false}, {58, 90, add_long_drawers, 16, 20.6, 17.6, 6, false}, {62, 90, add_long_books, 16, 20.6, 17.6, 6, false},
    {66, 90, add_trays, 8, 20.6, 9.6, 6, false}, {68, 90, add_short_drawers, 8, 20.6, 9.6, 6, false}, {70, 90, add_short_books, 8, 20.6, 9.6, 6, false}, {72, 90, add_niche, 8, 20.6, 9.6, 6, false}};

}  // namespace

void add_half(Modeller& to, const Vector& foot, std::initializer_list<Modeller::Ring> rings, const Paint& paint) {
    const std::vector<Modeller::Ring> all(rings);
    const int rows = static_cast<int>(all.size()) - 1;
    const bool is_whole = AllAround::is_on();
    to.surface((to.is_fine() ? 6 : 3) * (is_whole ? 2 : 1), rows, paint, [&](double across, double below) {
        const Modeller::Ring& ring = all[static_cast<size_t>(rows - std::lround(below * rows))];
        const double angle = is_whole ? kPi * (1.5 - 2 * across) : kPi * (1.06 - 1.12 * across);
        return Vector{foot.x + std::cos(angle) * ring.radius, foot.y + std::sin(angle) * ring.radius * 0.9, foot.z + ring.z};
    });
}
void add_ring_jug(Modeller& to, const Vector& foot, double size, PaintBox::Colour ring) {
    const Paint clay = painted(Box::kSpice, Matter::kGlaze, 1.05, 0.7), handle = painted(ring, Matter::kGlaze, 1), shine = painted(Box::kPaper, Matter::kGlaze, 1.05);
    add_half(to, foot, {{size * 0.5, 0}, {size * 0.94, size * 0.6}, {size, size * 1.1}, {size * 0.7, size * 1.7}, {size * 0.34, size * 1.95}, {size * 0.3, size * 2.2}}, clay);
    Modeller front = to.upright({foot.x, foot.y + 0.4, foot.z + size * 2.9});
    front.cord(oval({0, 0}, size * 0.56, size * 0.72, to.is_fine() ? 12 : 8), 0, size * 0.27, handle);
    to.ball({foot.x - size * 0.2, foot.y + size * 0.82, foot.z + size * 1.2}, {size * 0.24, size * 0.16, size * 0.26}, shine);
    if (to.is_fine()) to.ball({foot.x, foot.y + 0.7, foot.z + size * 2.3}, {size * 0.2, size * 0.16, size * 0.18}, shine);
}

const VillageBody* find_shelf(int column, int row) {
    for (const VillageBody& shelf : kShelves) {
        if (shelf.column == column && shelf.row == row) return &shelf;
    }
    return nullptr;
}

}  // namespace beyond
