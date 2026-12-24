// The basement and the prison: tables, benches, barrels, pedestals, and windows with a lattice or bars.
#include <array>
#include <cmath>
#include <initializer_list>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A table of light wood on two trestles, and a bench beside it
void add_table_and_bench(Modeller& to) {
    const Paint wood{1, 2, Matter::kVarnish}, rim{2, 1, Matter::kVarnish, 0.96}, front{1, 1, Matter::kVarnish}, leg{4, 26, Matter::kWood}, joint{1, 0, Matter::kWood}, nail{22, 10, Matter::kIron};
    constexpr double kTop = 10.6;
    for (const double y : {8.6, 28.6}) {
        for (const double x : {4.7, 15.6}) to.tapered({x - 1.7, y - 1.5, x + 1.7, y + 1.5, 0}, {x - 1.3, y - 1.2, x + 1.3, y + 1.2, 8}, 0.4, leg);
        to.rod({{{4.7, y, 3.4}, 0.8}, {{15.6, y, 3.4}, 0.8}}, front);
    }
    to.block({1.6, 6.4, 6.6}, {18.8, 30.6, 8.6}, 0.4, leg);
    // Four boards in one frame
    to.block({0.4, 5.6, 7.8}, {20, 31.8, 10}, 0.8, front);
    to.block({0.7, 5.7, 9.2}, {19.7, 31.4, kTop - 0.2}, 0.7, rim);
    to.block({1.8, 6.6, 9.8}, {18.6, 30.2, kTop}, 0.4, wood);
    for (const double x : {6.0, 10.2, 14.4}) to.rod({{{x, 6.8, kTop - 0.06}, 0.16}, {{x, 30, kTop - 0.06}, 0.16}}, joint);
    // The grain where the drawing has it, and the knot in the middle
    const auto grain = [&](double x, double from, double to_row, double bent) {
        const auto y = [](double row) { return 6.4 + (row - 1) * 1.1; };
        to.rod({{{x, y(from), kTop}, 0.16}, {{x + bent, y((from + to_row) / 2), kTop + 0.04}, 0.3}, {{x, y(to_row), kTop}, 0.14}}, rim);
    };
    for (const auto& [x, from, until, bent] : std::initializer_list<std::array<double, 4>>{{3.2, 1.6, 4.4, 0.3}, {8.6, 1.2, 4.8, -0.2}, {13.4, 1.4, 6.8, 0.3}, {4.6, 5, 7.4, 0.2}, {17.2, 5.4, 9.6, -0.3}, {11.6, 9.4, 12, 0.3}, {8.8, 11.2, 15, -0.4},
                                                                              {16.4, 14.4, 17, 0.2}, {5.2, 16.4, 21.4, 0.3}, {11.8, 19, 21.6, 0.2}, {17.4, 18.6, 21.2, -0.3}, {2.9, 15, 17.8, 0.2}}) grain(x, from, until, bent);
    to.cord(oval({10.2, 18.6}, 0.9, 1.5, 8), kTop, 0.22, rim);
    for (const double y : {14.6, 25.6}) {
        for (const double x : {22.4, 29.4}) to.tapered({x - 1.2, y - 1.2, x + 1.2, y + 1.2, 0}, {x - 0.9, y - 0.9, x + 0.9, y + 0.9, 5}, 0.3, leg);
        to.rod({{{22.4, y, 2.2}, 0.5}, {{29.4, y, 2.2}, 0.5}}, leg);
    }
    to.block({20.4, 11.4, 4.4}, {31.6, 27.6, 6}, 0.5, front);
    for (const double x : {20.5, 26.1}) {
        to.block({x, 11.4, 5.4}, {x + 5.4, 27.3, 6.8}, 0.6, rim);
        to.block({x + 0.8, 12.2, 6.4}, {x + 4.6, 26.4, 6.95}, 0.3, wood);
        for (const double y : {13.4, 25.2}) to.ball({x + (x < 24 ? 2 : 3.4), y, 6.95}, {0.55, 0.55, 0.35}, nail);
    }
}

// A barrel of oak in dark hoops. `turn` says how the boards of its lid lie, and `rings` whether one sees the rings of the wood on it.
void add_barrel(Modeller& to, double x, double y, double turn, bool rings) {
    const Paint light{5, 1, Matter::kVarnish}, wood{1, 8, Matter::kVarnish}, groove{5, 2, Matter::kWood}, iron{4, 0, Matter::kIron};
    to.turned(x, y, {{6.2, 0}, {7, 2.6}, {7.5, 6.2}, {7.1, 9.6}, {6.5, 12.6}}, wood);
    const auto belly = [](double z) { return 7.52 - 0.032 * (z - 6.2) * (z - 6.2); };
    // Every other stave has the lighter wood of the lid, and there is a joint on both of its sides.
    const auto add_strip = [&](double from, double until, double out, const Paint& paint) {
        to.surface(to.is_fine() ? 2 : 1, to.is_fine() ? 5 : 2, paint, [&](double across, double below) {
            const double angle = from + (until - from) * across, z = 12.4 - 12.1 * below, far = belly(z) + out;
            return Vector{x + std::sin(angle) * far, y + std::cos(angle) * far, z};
        });
    };
    constexpr int kStaves = 7;
    constexpr double kWide = 3.2 / kStaves;
    for (int i = 0; i < kStaves; i++) {
        const double from = -1.6 + i * kWide + turn * 0.12;
        if (i % 2 == 0) add_strip(from, from + kWide, 0.1, light);
        add_strip(from - 0.035, from + 0.035, 0.14, groove);
    }
    for (const double z : {2.2, 9.6}) {
        const double far = z < 5 ? 6.95 : 7.2;
        to.turned(x, y, {{far, z - 0.9}, {far + 0.42, z - 0.6}, {far + 0.42, z + 0.6}, {far, z + 0.9}}, iron);
    }
    // The ends of its staves stand up around the lid.
    to.turned(x, y, {{6.4, 11.8}, {6.6, 12.6}, {6.3, 13.2}, {5.7, 13.2}, {5.4, 12.6}, {5.4, 12}}, light);
    to.turned(x, y, {{5.5, 12}, {0.01, 12.2}}, groove);
    to.turned(x, y, {{4.9, 12}, {4.7, 12.5}, {0.01, 12.7}}, light);
    if (rings) {
        for (const double size : {3.3, 1.5}) {
            to.cord(oval({x, y}, size, size, to.is_fine() ? 12 : 8), 12.6, 0.36, groove);
        }
        to.ball({x, y, 12.7}, {0.8, 0.8, 0.4}, wood);
        return;
    }
    const double c = std::cos(turn), s = std::sin(turn);
    for (const double aside : {-1.7, 1.7}) {
        const double half = 4.4;
        to.rod({{{x + c * aside - s * half, y + s * aside + c * half, 12.55}, 0.36}, {{x + c * aside + s * half, y + s * aside - c * half, 12.55}, 0.36}}, groove);
    }
    to.rod({{{x - c * 3.6, y - s * 3.6, 12.9}, 0.75}, {{x + c * 3.6, y + s * 3.6, 12.9}, 0.75}}, wood);
}

void add_barrels(Modeller& to) {
    add_barrel(to, 8.1, 12.6, 0.1, true);
    add_barrel(to, 23.9, 12.6, -0.1, true);
    add_barrel(to, 8.1, 24.4, 0.06, false);
    add_barrel(to, 23.9, 24.4, -0.08, false);
}

void add_prison_bench(Modeller& to) { add_bench(to, {{7, 4, Matter::kWood}, {13, 4, Matter::kWood}, {3, 4, Matter::kWood, 0.96}, {3, 24, Matter::kWood}}); }

// A plain plate of iron in a rim, on four feet
void add_iron_table(Modeller& to) {
    const Paint plate{3, 2, Matter::kIron}, rim{2, 1, Matter::kSteel, 0.72}, corner{1, 1, Matter::kSteel, 0.72}, foot{3, 30, Matter::kIron}, dark{0, 0, Matter::kIron};
    for (const double x : {4.8, 27.2}) {
        for (const double y : {9.4, 28.8}) {
            to.tapered({x - 2.8, y - 2, x + 2.8, y + 2.2, 0}, {x - 2.2, y - 1.6, x + 2.2, y + 1.6, 1.8}, 0.4, foot);
            to.block({x - 1.3, y - 1.3, 1.6}, {x + 1.3, y + 1.3, 7}, 0.4, dark);
        }
    }
    to.block({1, 6, 5.8}, {31, 31.2, 8}, 0.5, dark);
    to.block({0.3, 5.4, 7}, {31.7, 32, 9.4}, 0.6, plate);
    to.block({0.5, 5.6, 9}, {31.5, 31.7, 10}, 0.5, plate);
    to.cord(rounded(1.2, 6.3, 30.8, 31, 0.7), 9.9, 0.62, rim);
    for (const double x : {1.9, 30.1}) {
        for (const double y : {7.0, 30.4}) to.block({x - 1.3, y - 1.3, 9.6}, {x + 1.3, y + 1.3, 10.6}, 0.4, corner);
    }
}

// Windows below the edge of the wall. What is behind them is dark.
void add_lattice(Modeller& to) {
    const Paint light{5, 1, Matter::kStone, 0.8}, stone{0, 5, Matter::kStone}, iron{3, 5, Matter::kIron}, dark{5, 6, Matter::kStone, 0.6};
    const Outline opening = {{4.8, 14.8}, {1.6, 10.8}, {1.6, 4}, {30.4, 4}, {30.4, 10.8}, {27.2, 14.8}};
    to.plate(opening, {16, 9}, 0, 0.3, 0.1, dark);
    const double bottom = 14.6;
    for (const double way : {-1.0, 1.0}) {
        for (int i = -1; i < 6; i++) {
            const double from = 16 + way * (-15 + i * 5.6), down = bottom - 3.8;
            const auto inside = [](double x) { return std::fmin(std::fmax(x, 2.4), 29.6); };
            const double last = from + way * down;
            if ((last - 2.4) * way < 0 && way > 0) continue;
            if ((29.6 - last) < 0 && way < 0) continue;
            const double x0 = inside(from), x1 = inside(last);
            const double y0 = 3.8 + (x0 - from) * way, y1 = 3.8 + (x1 - from) * way;
            if (y1 - y0 < 1) continue;
            to.rod({{{x0, y0, way > 0 ? 0.9 : 1.3}, 0.42}, {{x1, y1, way > 0 ? 0.9 : 1.3}, 0.42}}, iron);
        }
    }
    to.cord(opening, 1, 1.1, stone);
    to.block({3, 14.4, -1}, {29, 16.8, 3.2}, 0.7, stone);
    to.block({0.4, 2.4, -1}, {31.6, 4.6, 2.6}, 0.7, light);
}

}  // namespace

const FloorModels kBasementModels{{add_table_and_bench, add_carved_table, add_barrels, add_pedestal}, {add_banner, add_lattice}};
const FloorModels kPrisonModels{{add_prison_bench, add_carved_table, add_iron_table, add_pedestal}, {add_banner, nullptr}};  // the window is one of windows.h

}  // namespace beyond
