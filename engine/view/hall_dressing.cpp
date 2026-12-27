#include "view/hall_dressing.h"

#include <algorithm>
#include <cmath>

#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kPi = 3.14159265358979;

Paint cloth_of(PaintBox::Colour colour, double light = 1) {
    Paint paint = painted(colour, Matter::kCloth, light);
    paint.foot = 1;
    return paint;
}
Paint stone_of(int kind, int tone, double light) {
    Paint paint = wall_paint(kind, tone, light);
    paint.foot = 1;
    return paint;
}

// The front half of what goes into a wall, from its left side to its right one: round, or with hollows between sharp edges
Outline half_round(int pieces) {
    Outline plan;
    for (int i = 0; i <= pieces; i++) plan.push_back({-std::cos(kPi * i / pieces), std::sin(kPi * i / pieces)});
    return plan;
}
Outline half_fluted(int flutes, int pieces, double deep) {
    Outline plan;
    for (int i = 0; i <= flutes * pieces; i++) {
        const double angle = kPi * i / (flutes * pieces), out = 1 - deep * std::sin(kPi * (i % pieces) / pieces);
        plan.push_back({-std::cos(angle) * out, std::sin(angle) * out});
    }
    return plan;
}
// The same, with its front turned that way
Outline turned_to(const Outline& plan, const Dot& way) {
    Outline turned;
    for (const Dot& dot : plan) turned.push_back({way.y * dot.x + way.x * dot.y, way.y * dot.y - way.x * dot.x});
    return turned;
}

}  // namespace

void add_hall_column(Modeller& to, const HallColumn& column, int kind, bool fine) {
    const Outline slab{{-1, 0}, {-1, 0.72}, {-0.68, 1}, {0.68, 1}, {1, 0.72}, {1, 0}}, round = half_round(fine ? 8 : 4), fluted = half_fluted(7, fine ? 3 : 1, 0.15);
    const Paint pale = stone_of(kind, 4, 0.8), stone = stone_of(kind, 2, 0.95), dark = stone_of(kind, 0, 0.8);
    const double foot = column.foot, neck = column.beam - 14;
    const auto at = [&](double high, double more) { return Modeller::Slice{high, column.wide + more, column.out + more}; };
    const auto body = [&](const Outline& plan, const std::vector<Modeller::Slice>& slices, const Paint& paint) { to.pillar(column.middle, 0, plan, slices, paint); };
    body(slab, {at(foot, 1.7), at(foot + 2.2, 1.7), at(foot + 2.8, 1.1), at(foot + 2.8, 0.1)}, pale);
    if (fine) body(round, {at(foot + 2.7, 0.7), at(foot + 3.4, 1.0), at(foot + 4.5, 1.0), at(foot + 5.1, -0.7)}, stone);  // up to the hollows of the shaft
    else body(round, {at(foot + 2.7, 0.9), at(foot + 5.1, 0.5)}, stone);
    body(fluted, {at(foot + 5, 0), at(neck, -0.2)}, stone);
    if (fine) body(round, {at(neck - 0.3, 0), at(neck + 0.3, 0.8), at(neck + 1.7, 0.8), at(neck + 2.2, -0.6)}, stone);
    else body(round, {at(neck, 0.6), at(neck + 2, 0.6)}, stone);
    body(round, {at(neck + 2, -0.4), at(neck + 7, 0.2)}, dark);
    // Its notches stand between dark hollows.
    for (int i = 0; fine && i < 5; i++) {
        const double angle = kPi * (i + 0.5) / 5, across = 0.13;
        const auto rib = [&](double turn, double high, double more) { return Vector{column.middle - std::cos(turn) * (column.wide + more), std::sin(turn) * (column.out + more), high}; };
        to.surface(1, 1, stone, [&](double a, double b) { return rib(angle + (a * 2 - 1) * across, neck + 7 - 5 * b, 0.45 - 0.5 * b); });
    }
    body(slab, {at(neck + 6.8, 0.4), at(neck + 7.8, 1.7), at(column.beam - 1.4, 1.9), at(column.beam, 1.4)}, pale);
    // Its top, of which one sees what the beam leaves free
    to.surface(3, 1, pale, [&](double across, double below) {
        const Dot& dot = slab[static_cast<size_t>(std::lround(across * 3)) + 1];
        return Vector{column.middle + dot.x * (column.wide + 1.4), dot.y * (column.out + 1.4) * below, column.beam};
    });
}

void hang_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine) {
    const double point = half;  // so much higher are its sides than its middle
    const auto place = [&](double x, double z, double before) {
        const double part = std::clamp((top - z) / (top - low), 0.0, 1.0);
        return Vector{middle + x, out + before + (0.25 + 0.65 * part) * std::sin(x * 1.05 + 0.6 + 0.02 * z), z};
    };
    const auto low_at = [&](double x) { return low + point * std::fabs(x) / half; };
    const Paint wine = cloth_of(PaintBox::kWine), gold = cloth_of(PaintBox::kDullGold, 0.95);
    const int columns = fine ? 12 : 4, rows = fine ? 3 : 1;
    to.surface(columns, rows, wine, [&](double across, double below) {
        const double x = (across * 2 - 1) * half;
        return place(x, top + (low_at(x) - top) * below, 0);
    });
    // Its border
    constexpr double kWide = 0.9, kIn = 0.7;
    for (const int side : {-1, 1}) {
        to.surface(1, rows, gold, [&](double across, double below) {
            const double x = side * (half - kIn) + (across - 0.5) * kWide;
            return place(x, top + (low_at(x) + kIn * 1.4 - top) * below, 0.12);
        });
    }
    to.surface(columns, 1, gold, [&](double across, double below) {
        const double x = (across * 2 - 1) * (half - kIn * 0.4);
        return place(x, low_at(x) + kIn + 1.1 * (1 - below), 0.14);
    });
    // A plain sign: one stone set on its point in a ring
    const double sign = low + 18;
    const auto diamond = [&](double wide, double tall, const Paint& paint, double before) {
        to.surface(2, 2, paint, [&](double across, double below) {
            const double a = across * 2 - 1, b = below * 2 - 1;
            return place(wide * (a - b) / 2, sign - tall * (a + b) / 2, before);
        });
    };
    diamond(3.4, 5.2, gold, 0.16);
    diamond(2.3, 3.7, wine, 0.22);
    diamond(1.2, 2.0, gold, 0.28);
    const Paint rod = painted(PaintBox::kDullGold, Matter::kGold, 0.9);
    to.rod({{{middle - half - 1.4, out + 0.4, top + 0.3}, 0.7}, {{middle + half + 1.4, out + 0.4, top + 0.3}, 0.7}}, rod);
}

void hang_great_cloth(Modeller& to, double middle, double half, double low, double top, double out, bool fine) {
    // It falls in folds, which are deeper the further down they are.
    const auto place = [&](double x, double z, double before) {
        const double part = std::clamp((top - z) / (top - low), 0.0, 1.0);
        return Vector{middle + x, out + before + (0.2 + 0.8 * part) * (0.8 * std::sin(x * 0.92 + 0.4) + 0.25 * std::sin(x * 2.1 + 1.7 + part)), z};
    };
    const auto low_at = [&](double x) { return low + 0.35 * std::sin(x * 0.92 + 1.2); };
    const int columns = std::max(static_cast<int>(std::lround(half * (fine ? 2 : 0.7))), 2);
    // From one height over its lower edge to another one, all across
    const auto band = [&](double from, double till, int rows, double before, const Paint& paint) {
        to.surface(columns, rows, paint, [&](double across, double below) {
            const double x = (across * 2 - 1) * half, foot = low_at(x);
            return place(x, foot + till + (from - till) * below, before);
        });
    };
    const auto diamond = [&](double x, double z, double wide, double tall, double before, const Paint& paint) {
        to.surface(2, 2, paint, [&](double across, double below) {
            const double a = across * 2 - 1, b = below * 2 - 1;
            return place(x + wide * (a - b) / 4, z - tall * (a + b) / 4, before);
        });
    };
    const Paint wine = cloth_of(PaintBox::kWine), dark = cloth_of(PaintBox::kWine, 0.62), gold = cloth_of(PaintBox::kDullGold), shade = cloth_of(PaintBox::kDarkGold, 0.7);
    band(0, top - low, fine ? 4 : 2, 0, wine);

    // Along its sides a line of gold, and above its lower edge a dark border between two of them with a chain of knots, as the carpets of this castle have it
    constexpr double kLine = 0.8, kIn = 1.6, kBorder = 2.4, kTall = 5.6;
    for (const int side : {-1, 1}) {
        to.surface(1, fine ? 4 : 2, gold, [&](double across, double below) { return place(side * (half - kIn) + (across - 0.5) * kLine, top + (low + kBorder - top) * below, 0.1); });
    }
    band(kBorder, kBorder + kTall, 1, 0.1, dark);
    band(kBorder - kLine, kBorder, 1, 0.14, gold);
    band(kBorder + kTall, kBorder + kTall + kLine, 1, 0.14, gold);
    const int knots = std::max(static_cast<int>(half * 2 / 6.2), 1);
    const double way = half * 2 / knots, line = low + kBorder + kTall / 2;
    for (int i = 0; i < knots; i++) {
        const double x = -half + way * (i + 0.5);
        diamond(x, line, 5.2, 4.6, 0.18, gold);
        diamond(x, line, 3.4, 3.0, 0.22, dark);
        diamond(x, line, 1.5, 1.4, 0.26, gold);
        if (i) diamond(x - way / 2, line, 1.1, 1.6, 0.18, gold);
    }

    // Its sign, which only a tall window of the program shows: four stones around one
    const double sign = low + (top - low) * 0.62, size = std::min(half * 0.8, (top - low) * 0.3);
    diamond(0, sign, size * 1.5, size * 1.7, 0.18, gold);
    diamond(0, sign, size * 1.3, size * 1.48, 0.22, wine);
    for (const int side : {-1, 1}) {
        diamond(side * size * 0.32, sign, size * 0.44, size * 0.5, 0.26, gold);
        diamond(0, sign + side * size * 0.36, size * 0.44, size * 0.5, 0.26, gold);
    }
    diamond(0, sign, size * 0.26, size * 0.3, 0.28, gold);

    // Tassels
    constexpr double kLong = 2.3;
    band(-kLong * 0.8, 0.2, 1, -0.05, shade);
    const int tassels = std::max(static_cast<int>(std::lround(half * (fine ? 1.7 : 0.8))), 2);
    for (int i = 0; i < tassels; i++) {
        const double wide = half * 2 / tassels, x = -half + wide * (i + 0.5);
        to.surface(1, 1, gold, [&](double across, double below) { return place(x + (across - 0.5) * wide * (0.62 + 0.2 * below), low_at(x) + 0.5 - (kLong + 0.5) * below, 0.16); });
    }
    const Paint rod = painted(PaintBox::kDullGold, Matter::kGold, 0.9);
    to.rod({{{middle - half - 2.4, out + 0.3, top + 0.2}, 0.9}, {{middle + half + 2.4, out + 0.3, top + 0.2}, 0.9}}, rod);
    for (const int side : {-1, 1}) to.ball({middle + side * (half + 2.9), out + 0.3, top + 0.2}, {1.5, 1.5, 1.5}, rod);
}

void add_piers(const std::vector<UpperStorey::Run>& runs, double front, double floor, int kind, bool fine, std::vector<Corner>& to) {
    constexpr double kAside = 4, kBehind = 12, kRound = 8.5, kFoot = 11;
    for (const WallFrame::Side side : {WallFrame::kWest, WallFrame::kEast}) {
        // That piece of the wall which stands furthest in the south
        const auto last = std::find_if(runs.rbegin(), runs.rend(), [side](const UpperStorey::Run& run) { return run.side == side; });
        if (last == runs.rend()) continue;
        ModelSpace space{};
        space.corner = {last->at + (side == WallFrame::kWest ? kAside : -kAside), front + kBehind, floor};
        space.right = {1, 0, 0};
        space.down = {0, 1, 0};
        space.out = {0, 0, 1};
        space.light = 0.40;
        space.light_down = -0.036;  // It comes from the windows in the north, so only one edge of it is light.
        space.light_out = -0.002;
        space.least = 0.02;
        Modeller model(space, fine, to);
        const Paint pale = stone_of(kind, 4, 0.8), stone = stone_of(kind, 2, 1);
        model.block({-kFoot, -kFoot, 0}, {kFoot, kFoot, 5}, 0.8, pale);
        // Only that half of it is there which the eye sees.
        const Dot way{side == WallFrame::kWest ? 0.54 : -0.54, 0.84};
        const Outline round = turned_to(half_round(fine ? 12 : 6), way), fluted = turned_to(half_fluted(9, fine ? 3 : 1, 0.09), way);
        const auto at = [&](double high, double more) { return Modeller::Slice{high, kRound + more, kRound + more}; };
        model.pillar(0, 0, round, {at(5, 2), at(6.2, 2.3), at(7.4, 2), at(8.2, 0.9)}, stone);
        model.pillar(0, 0, round, {at(8.2, 0.9), at(9.4, 0.9), at(10.6, -1)}, stone);  // up to the hollows of the shaft
        model.pillar(0, 0, fluted, {at(10.4, 0), at(UpperStorey::kHigh, 0)}, stone);
    }
}

}  // namespace beyond
