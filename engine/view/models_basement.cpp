// The basement and the prison: tables, a bench, barrels, a rack, pedestals, and windows with a lattice or bars.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

void add_table_and_bench(Modeller& to) {
    const Paint wood{8, 10, Matter::kVarnish}, pale{8, 10, Matter::kVarnish, 0.86}, side{5, 23, Matter::kVarnish}, dark{4, 26, Matter::kVarnish}, light{1, 12, Matter::kVarnish}, nail{22, 10, Matter::kIron};
    const auto add_leg = [&](double x, double y, double wide, double high) {
        to.tapered({x - wide * 0.6, y - wide * 0.6, x + wide * 0.6, y + wide * 0.6, 0}, {x - wide, y - wide, x + wide, y + wide, high}, 0.5, dark);
    };
    for (const double y : {7.6, 28.0}) {
        for (const double x : {3.2, 17.0}) add_leg(x, y, 1.7, 7.4);
    }
    to.block({3.4, 27.2, 2.2}, {16.8, 28.8, 3.8}, 0.4, side);
    to.block({1.6, 6, 6.8}, {18.6, 31, 8.8}, 0.5, side);
    // No two of its boards end at the same place.
    constexpr double kEnds[][2] = {{5, 31.4}, {5.5, 31.8}, {4.9, 31.2}, {5.3, 31.7}};
    for (int i = 0; i < 4; i++) {
        const double x = 0.6 + i * 4.75;
        to.block({x + 0.05, kEnds[i][0], 8.6}, {x + 4.7, kEnds[i][1], 10.6}, 0.55, i % 2 ? pale : wood);
        if (i < 3) to.rod({{{x + 2.2, 9.0 + i * 3, 10.55}, 0.2}, {{x + 2.6, 14.5 + i * 2.6, 10.62}, 0.28}, {{x + 2.1, 20.0 + i * 2.4, 10.55}, 0.18}}, light);
    }
    for (const double y : {8.0, 28.6}) {
        for (int i = 0; i < 4; i++) to.ball({2.9 + i * 4.75, y, 10.6}, {0.5, 0.5, 0.3}, nail);
    }
    for (const double y : {13.4, 23.4}) {
        for (const double x : {23.0, 28.8}) add_leg(x, y, 1.1, 4.6);
    }
    for (int i = 0; i < 2; i++) {
        const double x = 21.4 + i * 4.6;
        to.block({x, 10.6 + i * 0.3, 4.4}, {x + 4.5, 26 + i * 0.3, 6.2}, 0.5, i ? pale : wood);
        for (const double y : {12.2, 24.4}) to.ball({x + 2.2, y + i * 0.3, 6.2}, {0.5, 0.5, 0.3}, nail);
    }
}

void add_barrel(Modeller& to, double x, double y, double turn) {
    const Paint wood{2, 10, Matter::kVarnish}, lid{6, 1, Matter::kVarnish, 0.9}, dark{6, 2, Matter::kVarnish}, iron{0, 4, Matter::kIron};
    to.turned(x, y, {{6, 0}, {6.9, 3}, {7.4, 6.4}, {6.9, 10}, {6.3, 12.6}, {5.5, 12.6}, {5.4, 11.6}}, wood);
    if (to.is_fine()) {
        // The joints between its staves
        for (int i = -2; i <= 2; i++) {
            const double angle = (i + 0.5 + turn) * 0.62;
            const auto at = [&](double far, double z) { return Vector{x + std::sin(angle) * far, y + std::cos(angle) * far, z}; };
            to.rod({{at(6.9, 3.4), 0.22}, {at(7.45, 6.4), 0.22}, {at(6.95, 9.6), 0.22}}, dark);
        }
    }
    for (const double z : {1.7, 10.0}) {
        const double far = z < 5 ? 6.7 : 7;
        to.turned(x, y, {{far, z - 0.7}, {far + 0.35, z - 0.4}, {far + 0.35, z + 0.4}, {far, z + 0.7}}, iron);
    }
    to.turned(x, y, {{5.4, 11.5}, {0.01, 11.6}}, lid);
    for (const double aside : {-1.8, 1.8}) {
        const double c = std::cos(turn), s = std::sin(turn), half = 4.9;
        to.rod({{{x + c * aside - s * half, y + s * aside + c * half, 11.6}, 0.22}, {{x + c * aside + s * half, y + s * aside - c * half, 11.6}, 0.22}}, dark);
    }
    to.ball({x + 3.2 * std::cos(turn + 0.8), y + 3.2 * std::sin(turn + 0.8), 11.7}, {0.9, 0.9, 0.5}, dark);
}

void add_barrels(Modeller& to) {
    add_barrel(to, 8.2, 8.6, 0.3);
    add_barrel(to, 23.8, 8.4, -0.5);
    add_barrel(to, 8.0, 24, -0.2);
    add_barrel(to, 24.0, 24, 0.7);
}

// Beams on feet with boards on them, and a roller with ropes at each end
void add_rack(Modeller& to) {
    const Paint light{4, 6, Matter::kWood}, wood{10, 12, Matter::kWood}, shade{2, 11, Matter::kWood}, dark{3, 28, Matter::kWood}, iron{0, 10, Matter::kIron};
    for (const double x : {3.4, 28.6}) {
        for (const double y : {8.6, 28.6}) to.tapered({x - 2.6, y - 1.8, x + 2.6, y + 1.8, 0}, {x - 1.7, y - 1.4, x + 1.7, y + 1.4, 5.4}, 0.5, dark);
    }
    to.block({4, 27.8, 1.4}, {28, 29.6, 3.4}, 0.5, shade);
    for (const double y : {7.0, 28.2}) to.block({0.6, y - 1.6, 4.8}, {31.4, y + 1.6, 7.4}, 0.6, shade);
    for (int i = 0; i < 4; i++) to.block({4.2, 8.8 + i * 4.6, 5.4}, {27.8, 13.2 + i * 4.6, 7}, 0.5, i % 2 ? wood : Paint{10, 12, Matter::kWood, 0.88});
    for (const double x : {2.4, 29.6}) {
        const double in = x < 16 ? 1 : -1;
        to.rod({{{x + in * 1.2, 5.4, 9}, 2.1}, {{x + in * 1.2, 29.8, 9}, 2.1}}, wood);
        for (const double y : {11.0, 12.6, 14.2, 21.0, 22.6, 24.2}) {
            to.rod({{{x + in * 3.4, y, 8.4}, 0.5}, {{x + in * 2, y, 10.8}, 0.55}, {{x + in * 0.2, y, 11}, 0.55}, {{x - in * 1.1, y, 9}, 0.5}}, light);
        }
        for (const double y : {6.0, 29.4}) {
            to.turned(x + in * 1.2, y, {{2.8, 7}, {3, 8}, {3, 10.8}, {2.4, 11.8}, {0.1, 12.2}}, shade);
            to.ball({x + in * 1.2, y, 12.2}, {1.1, 1.1, 0.7}, iron);
        }
    }
    // Their ropes, with a ring at the end of each
    for (const double y : {12.6, 22.6}) {
        for (const double side : {-1.0, 1.0}) {
            to.rod({{{16 + side * 10.4, y, 8.4}, 0.45}, {{16 + side * 7.6, y + 0.4, 7.6}, 0.45}, {{16 + side * 5.6, y, 7.5}, 0.45}}, light);
            to.cord(oval({16 + side * 4.2, y}, 1.6, 1.4, 10), 7.5, 0.45, iron);
        }
    }
}

void add_iron_table(Modeller& to) {
    const Paint plate{5, 10, Matter::kIron}, rim{5, 1, Matter::kSteel, 0.62}, corner{5, 1, Matter::kSteel, 0.74}, dark{4, 30, Matter::kIron, 0.7};
    for (const double x : {4.6, 27.4}) {
        for (const double y : {9.4, 28.4}) {
            to.tapered({x - 2.4, y - 2, x + 2.4, y + 2, 0}, {x - 1.2, y - 1.2, x + 1.2, y + 1.2, 2.2}, 0.4, dark);
            to.rod({{{x, y, 1.6}, 1.2}, {{x, y, 8}, 1.2}}, dark);
        }
    }
    to.rod({{{4.6, 28.4, 4}, 0.7}, {{27.4, 28.4, 4}, 0.7}}, dark);
    to.block({0.6, 5.2, 7.6}, {31.4, 31.6, 9.8}, 0.6, plate);
    to.cord(rounded(1.5, 6.1, 30.5, 30.7, 1.2), 9.9, 0.75, rim);
    to.block({4.4, 9, 9.7}, {27.6, 27.8, 10.1}, 0.3, plate);
    for (const double x : {2.4, 29.6}) {
        for (const double y : {7.0, 29.8}) to.block({x - 2, y - 2, 9.8}, {x + 2, y + 2, 10.7}, 0.5, corner);
        for (const double y : {13.0, 18.4, 23.8}) to.ball({x, y, 10}, {0.7, 0.7, 0.5}, rim);
    }
    // Four shackles
    for (const double x : {8.0, 24.0}) {
        for (const double y : {12.0, 25.0}) {
            to.cord(oval({x, y}, 2, 1.7, 10), 10.5, 0.55, rim);
            to.block({x - 0.9, y - 2.6, 9.9}, {x + 0.9, y - 1.2, 11.2}, 0.3, dark);
        }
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
const FloorModels kPrisonModels{{add_rack, add_carved_table, add_iron_table, add_pedestal}, {add_banner, nullptr}};  // the window is one of windows.h

}  // namespace beyond
