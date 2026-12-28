#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/arcade_joinery.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/meals.h"
#include "view/models_parts.h"
#include "view/model_files.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7, kGrownUp); }

// The rings of a tree, as wide on every side as the tree has grown there. `around(part)` gives the outline of so much of it.
template <typename Around>
void add_rings(Modeller& to, double z, const Paint& paint, double wide, std::initializer_list<double> parts, Around&& around) {
    for (const double part : parts) {
        const Outline outer = around(part), inner = around(part - wide);
        to.surface(static_cast<int>(outer.size()), 1, paint, [&](double across, double below) {
            const size_t at = static_cast<size_t>(std::lround(across * static_cast<double>(outer.size()))) % outer.size();
            const Dot& dot = (below < 0.5 ? outer : inner)[at];
            return Vector{dot.x, dot.y, z};
        });
    }
}

// Four boards with the same waves as those of the dungeons
void add_waved_table(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kWaved); }

// One slice of an old tree, on two stubby feet. It has grown in waves, its rings follow them, and in its middle there was a branch.
struct SlabTones {
    Paint rim, top, ring, bark, knot;
};
constexpr double kSlabHigh = 13.2;
void add_slab(Modeller& to, const SlabTones& tones) {
    // As in the game's drawing
    constexpr Dot kEdge[] = {{1, 3}, {2.4, 0.6}, {5.6, 0.2}, {8.6, 0.6}, {10.8, 2.2}, {13, 0.6}, {16, 0.2}, {19, 0.6}, {21.2, 2.2}, {23.4, 0.6}, {26.4, 0.2}, {29.6, 0.6},
                             {31, 3}, {31.2, 6}, {30.2, 8.6}, {31.4, 12}, {30.2, 15.4}, {30.6, 17.4}, {31.2, 19.6}, {30.4, 21.8}, {28.2, 23.4}, {25.6, 24}, {23, 22.8}, {20.6, 20.8},
                             {18.4, 22.8}, {16, 23.9}, {13.6, 22.8}, {11.4, 20.8}, {9, 22.8}, {6.4, 24}, {3.8, 23.4}, {1.6, 21.8}, {0.8, 19.6}, {1.4, 17.4}, {1.8, 15.4}, {0.6, 12}, {1.8, 8.6}, {0.8, 6}};
    const auto around = [&](double part) {
        Outline outline;
        for (const Dot& dot : kEdge) outline.push_back({16 + (dot.x - 16) * part, drawn_line(12 + (dot.y - 12) * part, kSlabHigh)});
        return outline;
    };
    const Dot middle{16, drawn_line(12, kSlabHigh)};
    for (const double x : {7.2, 24.8}) {
        to.block({x - 3.4, 9, 0}, {x + 3.4, 13, 5}, 0.8, tones.bark);
        to.tapered({x - 2.6, 24.4, x + 2.6, 30.2, 0}, {x - 3.8, 23.4, x + 3.8, 30.6, 6}, 1.2, tones.bark);
        to.ball({x, 29.2, 2.6}, {2.6, 1.7, 1.7}, tones.top);  // worn by many shoes
    }
    to.plate(around(0.955), middle, 4.6, 11, 1.2, tones.bark);
    to.plate(around(1), middle, 9.8, kSlabHigh, 1.1, tones.rim);
    to.plate(around(0.87), middle, 12.6, kSlabHigh + 0.12, 0.25, tones.top);
    add_rings(to, kSlabHigh + 0.16, tones.ring, 0.055, {0.76, 0.58, 0.40, 0.24}, around);
    to.plate(oval(middle, 2.1, 2.3, 10), middle, kSlabHigh, kSlabHigh + 0.24, 0.1, tones.knot);
    if (!to.is_fine()) return;
    // It has cracked while it dried.
    const auto crack = [&](std::initializer_list<Dot> dots) {
        std::vector<Dot> all;
        for (const Dot& dot : dots) all.push_back({dot.x, drawn_line(dot.y, kSlabHigh)});
        add_groove(to, all, kSlabHigh + 0.16, 0.6, tones.knot, tones.rim);
    };
    crack({{18.4, 11.2}, {21.6, 10.6}, {25.4, 11.4}, {28.6, 10.8}});
    crack({{13.4, 13.4}, {10.4, 15.8}, {7.4, 16.8}});
}
void add_slab_table(Modeller& to, int) { add_slab(to, {wood(Box::kHoney, 0.92), wood(Box::kBrown, 1.02), wood(Box::kDark), wood(Box::kDark, 0.95), wood(Box::kUmber, 0.8)}); }

// Dark, and somebody has not finished what is on the plate. Nobody else wants to.
void add_dark_table(Modeller& to, int) {
    add_slab(to, {wood(Box::kOlive, 0.95), wood(Box::kBark, 0.95), wood(Box::kUmber, 0.72), wood(Box::kUmber, 0.72), wood(Box::kUmber, 0.5)});
    add_elders_dish(to, {10.4, drawn_line(8.6, kSlabHigh), kSlabHigh}, 7.4);
    add_beer(to, {23, 24.2, kSlabHigh});
}

void add_pegged_table(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kPegged); }

// The cloth marker slips between two gatherings and curls down over the lower cover.
void bind_volume(Joinery make) {
    Modeller& to = make.room();
    const Paint hide = painted(Box::kPumpkin, Matter::kFigure, 0.89), seam = painted(Box::kPumpkinShade, Matter::kFigure);
    const Paint brass = painted(Box::kDarkGold, Matter::kSteel, 0.85), gold = painted(Box::kPalePumpkin, Matter::kSteel, 1.08);
    make.foot(7, -7.5, 6.4, 7);
    // The binding bends around the gatherings. The two bands follow the same curve.
    const auto spine = [&](double u) { return 0.41 + 1.65 * std::pow(2 * u - 1, 4); };
    const int steps = make.fine() ? 10 : 6;
    for (bool front : {false, true}) {
        to.surface(1, steps, seam, [&](double u, double v) {
            return Vector{spine(v) + (2.12 - spine(v)) * (front ? u : 1 - u), front ? -0.45 : -14.5, 5.6 * (1 - v)};
        });
    }
    const auto band = [&](double start, double end, const Paint& paint) {
        to.surface(1, steps, paint, [&](double u, double v) {
            return Vector{spine(v), start + u * (end - start), 5.6 * (1 - v)};
        });
    };
    band(-14.5, -12.2, seam);
    band(-12.2, -11.64, brass);
    band(-11.64, -3.1, seam);
    band(-3.1, -2.54, brass);
    band(-2.54, -0.45, seam);
    to.block({1.87, -14.5, 0}, {13.4, -0.45, 0.88}, 0.32, hide);
    // In Low two broad steps keep the fore edge legible without hairlines.
    const int groups = make.fine() ? 6 : 2;
    for (int i = 0; i < groups; i++) {
        const Paint paper = painted(Box::kPaper, Matter::kFigure, i % 2 ? 1.17 : make.fine() ? 1.02 : 0.96, 0.85);
        const auto high = [&](double v) { return 0.88 + 3.76 * (i + 1 - v) / groups; };
        to.surface(1, 1, paper, [&](double u, double v) { return Vector{12.8 - 10.74 * u, -13.94, high(v)}; });
        to.surface(1, 1, paper, [&](double u, double v) { return Vector{12.8, -1.02 - 12.92 * u, high(v)}; });
        to.surface(make.fine() ? 4 : 1, 1, paper, [&](double u, double v) {
            const double wave = 0.13 * std::sin(kPi * u) * std::sin(kPi * (i + 1 - v) / groups);
            return Vector{2.06 + 10.74 * u, -1.02 + wave, high(v) - wave};
        });
    }
    to.block({1.87, -14.5, 4.64}, {13.4, -0.45, 5.6}, 0.32, hide);
    // Four folded corners and a worn ring stamped around the central boss.
    for (const double x : {2.12, 13.26}) {
        for (const double y : {-14.36, -0.59}) {
            const double dx = x > 7 ? -2.54 : 2.54, dy = y > -7 ? -2.54 : 2.54;
            Outline cap{{x, y}, {x + dx, y}, {x, y + dy}};
            if (dx * dy < 0) std::reverse(cap.begin(), cap.end());
            to.plate(cap, {x + dx / 3, y + dy / 3}, 5.53, 5.75, 0.12, brass);
            if (make.fine()) Joinery::dome(to, x + dx * 0.29, y + dy * 0.29, 5.74, 0.21, 0.12, gold, 6);
        }
    }
    const auto circle = [&](double r) { return oval({7.5, -7.5}, r, r, make.fine() ? 20 : 10); };
    if (make.fine()) add_rings(to, 5.68, seam, 0.78, {3.8}, circle);
    add_rings(to, 5.76, gold, 0.48, {3.59}, circle);
    Joinery::dome(to, 7.5, -7.5, 5.59, 1.76, 0.54, gold, 10);
    const Side ribbon{{-1.25, 2.74}, {-0.33, 2.74}, {0.08, 2.5}, {0.64, 0.54}, {1.05, 0.24}, {1.86, 0.18}};
    to.surface(2, 5, painted(Box::kWine, Matter::kFigure), [&](double across, double below) {
        const Dot at = ribbon[static_cast<size_t>(std::lround(5 * below))];
        return Vector{9 + across * 1.55 + below * 0.68, at.x - (below == 1 && across == 0.5 ? 0.48 : 0), at.y};
    });
}

// A slice of a round trunk that still stands on its roots
void add_trunk_table(Modeller& to, int seed) {
    constexpr double kHigh = 13.2, kX = 11.6;
    const double line = drawn_line(12.7, kHigh);
    const Paint bark = upright(Box::kDark, 0.9), root = upright(Box::kDark, 0.62), top = wood(Box::kHoney, 0.92), ring = wood(Box::kBrown, 0.95), dark = wood(Box::kUmber, 0.8), hollow = painted(Box::kBlack, Matter::kRough, 0.5, 1);
    // No tree is quite round.
    const auto around = [&](double part, int dots) {
        Outline outline;
        for (int i = 0; i < dots; i++) {
            const double angle = 2 * kPi * i / dots, own = 0.3 * std::sin(angle * 3 + seed) + 0.2 * std::sin(angle * 5 + 2.0 * seed);
            outline.push_back({kX + std::cos(angle) * (10.8 + own) * part, line + std::sin(angle) * (10.4 + own) * part});
        }
        return outline;
    };
    const int dots = to.is_fine() ? 28 : 12;
    to.plate(around(0.8, dots), {kX, line}, 0, 6, 0.1, hollow);
    for (const double side : {-1.0, 1.0}) to.rod({{{kX + side * 7, line + 4.6, 7}, 3.2}, {{kX + side * 8.2, line + 5.8, 3.4}, 2.4}, {{kX + side * 9.2, line + 6.8, 0.9}, 1.7}}, root);
    to.rod({{{kX, line + 7, 7}, 3.8}, {{kX + 0.2, line + 8.8, 3.4}, 2.6}, {{kX + 0.6, line + 10, 0.9}, 1.8}}, root);
    // Follow the same edge all the way round the cut. In the aisle behind the table
    // the bark has to meet the roots just as it does at the front.
    const Outline edge = around(1, dots);
    to.shell(dots, to.is_fine() ? 3 : 1, bark, [&](double across, double below) {
        const size_t i = static_cast<size_t>(std::lround((1 - across) * dots)) % edge.size();
        const double ridge = chance(seed, static_cast<int>(i), 229) - 0.5;
        const double part = 0.98 - 0.09 * below * below + ridge * 0.14 * below;
        return Vector{kX + (edge[i].x - kX) * part, line + (edge[i].y - line) * part, 11.4 - 7.4 * below};
    });
    to.plate(edge, {kX, line}, 10, kHigh, 1.2, top);
    add_rings(to, kHigh + 0.04, ring, 0.07, {0.84, 0.58, 0.33}, [&](double part) { return around(part, to.is_fine() ? 24 : 12); });
    if (!to.is_fine()) return;
    add_rings(to, kHigh + 0.04, ring, 0.025, {0.94, 0.70, 0.46, 0.17}, [&](double part) { return around(part, 24); });
    add_groove(to, {{kX + 3, line + 2.4}, {kX + 5.4, line + 5.2}, {kX + 8.4, line + 6.4}}, kHigh + 0.06, 0.8, dark, top);
    add_groove(to, {{kX - 4, line - 1.4}, {kX - 7, line - 2.2}}, kHigh + 0.06, 0.5, dark, top);
}
// A ham on its board, a knife, and a candle in a blue cup
void add_laid_trunk(Modeller& to, int seed) {
    add_trunk_table(to, seed);
    constexpr double kHigh = 13.2;
    const Paint blue = painted(Box::kPaleGlass, Matter::kGlaze, 1.05);
    // Its flame moves (fires.h).
    to.turned(17.2, 19, {{2.45, kHigh}, {2.6, kHigh + 0.6}, {2.8, kHigh + 2.6}, {2.5, kHigh + 2.8}, {2.2, kHigh + 2.2}, {0.01, kHigh + 2.1}}, blue, 0.88);
    to.turned(17.2, 19, {{1.4, kHigh + 1.6}, {1.3, 18.2}, {1, 18.7}, {0.01, 18.6}}, painted(Box::kLinen, Matter::kClay, 0.95), 0.88);
    to.rod({{{17.2, 19, 18.4}, 0.16}, {{17.3, 19, 19.6}, 0.12}}, painted(Box::kBlack, Matter::kRough));
    add_cowboys_ham(to, {8.4, drawn_line(16, kHigh) - 4.2, kHigh});
}

// A round stool of staves. The other one is a piece of a trunk (trunk_stool.cpp), and both are as high as the game knows them (pieces.cpp).
constexpr double kStoolHigh = 8.3;
double stool_line(double row) { return (row - 2.74 + kStoolHigh * 0.559) / 0.829; }  // of a drawing with sixteen rows (drawn_line)
void add_round_stool(Modeller& to, int seed) {
    const Paint honey = wood(Box::kHoney, 0.92), dark = wood(Box::kDark, 0.95), brown = wood(Box::kBrown), stave = upright(Box::kDark, 0.85);
    const double line = stool_line(6);
    const auto around = [&](double part) { return oval({8, line}, 6.4 * part, 5.9 * part, to.is_fine() ? 20 : 10); };
    // Shave a bevel on each stave, keeping the three light ridges at the front.
    constexpr int kStaves = 10;
    for (int i = 0; i < kStaves; i++) {
        const Paint colour = (i == 0 || i == 1 || i == kStaves - 1) ? upright(Box::kBrown, 0.97) : stave;
        to.shell(to.is_fine() ? 3 : 1, 2, colour, [&](double u, double v) {
            const bool joint = to.is_fine() && (u == 0 || u == 1);
            const double arc = u == 0 || u == 1 ? u : u < 0.5 ? 0.13 : 0.87;
            const double a = 2 * kPi * (0.25 - (i + arc - 0.5) / kStaves);
            const double r = (v == 1 ? 5.8 : v == 0 ? 6.2 : 6.4) - (joint ? 0.36 : 0);
            return Vector{8 + r * std::cos(a), line + 0.92 * r * std::sin(a), 6 * (1 - v)};
        });
    }
    to.plate(around(1), {8, line}, 5.4, kStoolHigh, 0.9, honey);
    add_rings(to, kStoolHigh + 0.04, dark, 0.13, {0.80}, around);
    add_rings(to, kStoolHigh + 0.04, brown, 0.10, {0.50}, around);
    if (!to.is_fine()) return;
    add_rings(to, kStoolHigh + 0.04, brown, 0.04, {0.94, 0.62, 0.30}, around);
    const double turn = 6 * chance(seed, 0, 199);
    add_groove(to, {{8 + std::cos(turn) * 1.2, line + std::sin(turn) * 1.1}, {8 + std::cos(turn + 0.2) * 3.6, line + std::sin(turn + 0.2) * 3.2}, {8 + std::cos(turn) * 5.4, line + std::sin(turn) * 5}}, kStoolHigh + 0.06, 0.4, dark, honey);
}

constexpr VillageBody kTables[] = {{50, 76, add_waved_table, 16, 19, 18, 14, false}, {54, 76, add_slab_table, 16, 18, 18, 15, true}, {58, 76, add_dark_table, 16, 18, 18, 15, true},
                                   {62, 76, add_pegged_table, 16, 19, 18, 14.4, false}, {66, 76, add_trunk_table, 11.6, 18.4, 13, 12, true}, {69, 76, add_laid_trunk, 11.6, 18.4, 13, 12, true},
                                   {50, 86, add_trunk_stool, 8, 10.4, 9.6, 8.4, true}, {50, 88, add_round_stool, 8, 10.6, 8.8, 7.4, true}};

}  // namespace

void add_library_book(const SolidPlace& place, bool fine, ShapeFaces& to) {
    ShapeFaces rough;
    bind_volume(Joinery(place, false, rough));
    bind_volume(Joinery(place, fine, to));
    finish_joinery(rough, to);
}

const VillageBody* find_table(int column, int row) {
    for (const VillageBody& table : kTables) {
        if (table.column == column && table.row == row) return &table;
    }
    return nullptr;
}

}  // namespace beyond
