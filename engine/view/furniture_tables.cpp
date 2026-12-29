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

void add_slab_table(Modeller& to, int) { ModelFiles::put(to, ModelFiles::kSlabTable); }

// The elder has left his meal on the dark table.
void add_dark_table(Modeller& to, int) {
    ModelFiles::put(to, ModelFiles::kDarkTable);
    constexpr double kSlabHigh = 13.2;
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

void add_trunk_table(Modeller& to, int seed) { ModelFiles::put_wood(to, ModelFiles::kTrunkTable, seed); }

void add_laid_trunk(Modeller& to, int seed) {
    ModelFiles::put_wood(to, ModelFiles::kLaidTrunkTable, seed);
    constexpr double kHigh = 13.2;
    add_cowboys_ham(to, {8.4, drawn_line(16, kHigh) - 4.2, kHigh});
}

// The split turns about the middle of the seat. The staves keep
// their three light ridges at the front whichever way it runs.
void add_round_stool(Modeller& to, int seed) {
    using namespace ModelFiles;
    put(to, kRoundStool, 0, [](std::string_view part) { return part != "split"; });
    const auto& stool = get(kRoundStool);
    const Part* split = stool.part("split", stool.workshop_detail.value_or(to.is_fine()));
    if (!split) return;
    const double turn = 6 * chance(seed, 0, 199);
    const Vector right{std::cos(turn), std::sin(turn), 0}, down{-right.y, right.x, 0};
    const Vector pivot = split->pivot;
    const Vector start = pivot - right * pivot.x - down * pivot.y - Vector{0, 0, pivot.z};
    const Modeller turned = to.set(start, right, down, {0, 0, 1});
    put(turned, kRoundStool, 0, [](std::string_view part) { return part == "split"; });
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
