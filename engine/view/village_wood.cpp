#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/pumpkins.h"
#include "view/solids.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.75, kGrownUp); }
Paint cut_end(PaintBox::Colour colour) {
    Paint paint = wood(colour);
    paint.fibres = Modeller::kCutEnd;
    return paint;
}

// Water in a frame of wood: as blue as nothing else in the village, and darker where its frame throws a shade on it. It glows a little like a
// crystal, for the warm light of the evening would take its blue away.
void add_still_water(Modeller& to, const Dot& from, const Dot& till, double z, int) {
    to.surface(1, 1, painted(Box::kDeepWater, Matter::kCrystal, 0.48, 1), [&](double across, double below) { return Vector{from.x + (till.x - from.x) * across, from.y + (till.y - from.y) * below, z - 0.2}; });
    to.surface(to.is_fine() ? 16 : 8, to.is_fine() ? 10 : 5, painted(Box::kDeepWater, Matter::kCrystal, 0.84, 1), [&](double across, double below) {
        const double x = from.x + 1.4 + (till.x - from.x - 2.8) * across, y = from.y + 2.2 + (till.y - from.y - 2.2) * below;
        return Vector{x, y, z + 0.09 * std::sin(y * 2.1 + std::sin(x * 0.5) * 1.6) + 0.05 * std::sin(x * 0.9 + y * 0.7)};
    });
    // Light lies on it in short strokes, as on all water of this view.
    constexpr struct { double across, below, half, bend; } kStrokes[] = {{0.28, 0.42, 2.6, 0.20}, {0.70, 0.64, 2.2, -0.16}, {0.58, 0.31, 1.3, 0.05}, {0.40, 0.78, 1.5, -0.12}, {0.85, 0.40, 0.8, 0.10}};
    for (const auto& [across, below, half, bend] : kStrokes) {
        const Dot middle{from.x + (till.x - from.x) * across, from.y + (till.y - from.y) * below};
        Outline stroke;
        for (int i = 0; i < 16; i++) {
            const double angle = i * 3.14159 / 8, along = std::cos(angle);
            stroke.push_back({middle.x + half * along, middle.y + bend * std::sin(along * 2.6) + 0.30 * std::sin(angle) * std::sqrt(half * 0.5)});
        }
        to.plate(stroke, middle, z + 0.1, z + 0.2, 0, painted(Box::kPaleGlass, Matter::kCrystal, 0.95, 1));
    }
}

// In winter it has frozen. Snow has blown onto the ice, and somebody has broken a hole into it to draw water.
void add_ice(Modeller& to, const Dot& from, const Dot& till, double z, int seed) {
    const Paint ice = painted(Box::kIce, Matter::kGlass, 0.70, 0.9), water = painted(Box::kNight, Matter::kGlass, 1.1, 0.9), edge = painted(Box::kSnow, Matter::kSand, 0.95), crack = painted(Box::kSnow, Matter::kGlass, 0.85);
    const bool turned = chance(seed, 0, 54) < 0.5;
    const auto at = [&](double across, double below) { return Dot{from.x + (till.x - from.x) * (turned ? 1 - across : across), from.y + (till.y - from.y) * below}; };
    to.surface(2, 2, ice, [&](double across, double below) { const Dot dot = at(across, below); return Vector{dot.x, dot.y, z - 0.2}; });
    const Dot hole = at(0.60 + 0.10 * chance(seed, 0, 55), 0.46 + 0.14 * chance(seed, 0, 56));
    Outline broken;
    constexpr double kFar[] = {1.0, 0.8, 1.1, 0.9, 0.75, 1.05, 0.85};
    for (size_t i = 0; i < std::size(kFar); i++) {
        const double angle = 6.28318 * (static_cast<double>(i) / static_cast<double>(std::size(kFar)) + chance(seed, 0, 57));
        broken.push_back({hole.x + std::cos(angle) * 3.6 * kFar[i], hole.y + std::sin(angle) * 2.7 * kFar[i]});
    }
    to.plate(broken, hole, z - 0.2, z - 0.1, 0, water);
    to.cord(broken, z - 0.05, 0.28, crack);
    if (to.is_fine()) {
        const Dot a = at(0.18, 0.16), b = at(0.40, 0.45), c = at(0.24, 0.92), d = at(0.93, 0.28);
        to.rod({{{a.x, a.y, z - 0.15}, 0.08}, {{b.x, b.y, z - 0.12}, 0.16}, {{hole.x + (turned ? 3.2 : -3.2), hole.y, z - 0.1}, 0.18}}, crack);
        to.rod({{{b.x, b.y, z - 0.12}, 0.14}, {{c.x, c.y, z - 0.15}, 0.06}}, crack);
        to.rod({{{hole.x + (turned ? -2.8 : 2.8), hole.y - 1.6, z - 0.1}, 0.16}, {{d.x, d.y, z - 0.15}, 0.06}}, crack);
    }
    for (const auto& [across, below, wide] : {Vector{0.05, 0.10, 2.6}, {0.04, 0.95, 3.4}, {0.97, 0.93, 2.8}, {0.42, 0.03, 3.2}}) {
        const Dot dot = at(across, below);
        to.ball({dot.x, dot.y, z - 0.3}, {wide, wide * 0.62, 0.7}, edge);
    }
}

using Fill = void (*)(Modeller& to, const Dot& from, const Dot& till, double z, int seed);

// A broad frame around a trough with a keel, on two feet
template <Fill kFill>
void add_trough(Modeller& to, int seed) {
    const Paint light = wood(Box::kTan, 0.96), inside = wood(Box::kDark, 0.95), edge = wood(Box::kBlack, 1.1), keel = wood(Box::kOlive, 0.92), dark = wood(Box::kBark, 0.9), foot = upright(Box::kStraw, 1.02);
    constexpr double kHigh = 11.8, kFront = 22.8;
    for (const double x : {3.6, 23.8}) to.block({x, 8.6, 0}, {x + 4.6, 11, 5}, 0.6, dark);
    to.tapered({4, 10.6, 28, 21, 2.4}, {1.8, 9, 30.2, 22.2, 8.8}, 1, dark);
    Modeller front = to.upright({0, kFront - 0.8, 0});
    front.plate({{1.8, -9.8}, {30.2, -9.8}, {30, -7}, {27.6, -4.4}, {4.4, -4.4}, {2, -7}}, {16, -7}, -0.8, 0.2, 0.4, keel);
    for (const double x : {3.8, 24.0}) {
        front.block({x - 0.5, -8, -1.4}, {x + 4.7, 0, 0.5}, 0.6, dark);
        front.block({x + 0.3, -7.4, 0}, {x + 3.9, -0.6, 1}, 0.5, foot);
    }
    to.block({2.8, 9.4, 8.6}, {29.2, 21.2, 9.1}, 0.1, edge);
    kFill(to, {4.2, 10}, {27.8, 20.8}, 9.5, seed);
    // What one sees of its back wall, below the beam
    to.block({3, 8.6, 9}, {29, 10.2, kHigh - 0.8}, 0.2, inside);
    to.block({0.6, 6.6, 9}, {31.4, 9.4, kHigh + 0.2}, 0.7, light);
    for (const double x : {0.6, 28.2}) to.block({x, 8, 9}, {x + 3.2, 22, kHigh}, 0.7, light);
    to.block({0.6, 20.4, 9}, {31.4, kFront + 0.2, kHigh + 0.2}, 0.7, light);
}

// The smith's tub: a broad frame around water that is as blue as nothing else in the village
template <Fill kFill>
void add_square_tub(Modeller& to, int seed) {
    const Paint frame = wood(Box::kSpice, 1), light = wood(Box::kCopper, 0.84), apron = upright(Box::kDark, 1), foot = upright(Box::kHollow, 1.3);
    constexpr double kHigh = 11.6, kFront = 23.8;
    for (double x : {1.4, 19.8}) {
        to.block({x, kFront - 3.2, 0}, {x + 2.8, kFront - 0.4, 6}, 0.48, light);
        if (AllAround::is_on()) to.block({x, 7.7, 0}, {x + 2.8, 10.5, 6}, 0.48, light);
    }
    // Staves held fast by a hoop under the rim, hidden by the apron at the front.
    if (AllAround::is_on()) {
        // The water already closes the top. Only the underside and the back need boards here.
        to.shell(1, 1, foot, [](double u, double v) { return Vector{1.7 + 20.6 * u, 22.9 - 14.85 * v, 4.12}; });
        to.shell(1, 1, foot, [](double u, double v) { return Vector{22.3 - 20.6 * u, 8.05, 9.42 - 5.3 * v}; });
        const Paint band = painted(Box::kDarkIron, Matter::kIron, 0.99);
        for (double x : {1.36, 20.86}) {
            for (int i = 0; i < 4; i++) {
                const double y = 8.05 + i * 3.68;
                to.block({x, y, 4.1}, {x + 1.78, y + 3.61, 9.45}, 0.34, upright(Box::kDark, 0.91 + 0.14 * chance(seed, i, 143)));
            }
            to.block({x - 0.2, 7.98, 6.48}, {x + 1.98, 23.1, 7.64}, 0.22, band);
        }
    }
    // The board in front, cut in three bows
    Modeller front = to.upright({0, kFront - 0.6, 0});
    Outline board{{1.4, -10}, {22.6, -10}};
    for (int i = 0; i <= 12; i++) board.push_back({22.6 - 21.2 * i / 12, -5.4 + 1.5 * std::fabs(std::sin(3.14159 * i / 4))});
    front.plate(board, {12, -8}, -0.6, 0.4, 0.3, apron);
    kFill(to, {4.2, 9.2}, {19.8, 21}, 9.7, seed);
    // Its frame, with a lighter bead around the water
    to.block({0.6, 6.4, 8.8}, {23.4, 9.8, kHigh}, 0.9, frame);
    for (double x : {0.6, 19.8}) to.block({x, 9.53, 8.8}, {x + 3.6, 21.1, kHigh - 0.1}, 0.47, frame);
    to.block({0.6, 20.8, 8.8}, {23.4, kFront + 0.2, kHigh}, 0.67, frame);
    if (to.is_fine()) {
        for (double x : {2.26, 21.74}) {
            for (double y : {8.12, 22.38}) to.turned(x, y, {{0.58, 11.46}, {0.53, 11.74}, {0.08, 11.74}}, cut_end(Box::kBrown));
        }
    }
    for (const double y : {8.6, 20.6}) to.block({3.4, y, kHigh - 1}, {20.6, y + 1.2, kHigh + 0.5}, 0.3, light);
    for (const double x : {3.2, 19.6}) to.block({x, 8.8, kHigh - 1}, {x + 1.2, 21.6, kHigh + 0.5}, 0.3, light);
}

// A thick slab on a row of logs. Its edge has two bays on each side, and its grain runs around three knots.
void add_bench(Modeller& to, int) {
    const Paint top = wood(Box::kStraw, 1), grain = wood(Box::kOlive, 1.05), side = wood(Box::kBark, 1.05), log = upright(Box::kBark, 1), dark = upright(Box::kHollow, 1.2);
    constexpr double kHigh = 7.6;
    const Dot middle{16, 9.6};
    to.block({2, 6.4, 0}, {30, 13.6, 4.4}, 0.4, dark);
    for (const double x : {2.0, 6.2, 13.2, 22.2, 26.2}) to.block({x, 5.6, 0}, {x + (x > 10 && x < 20 ? 5.6 : 3.8), 14.9, 5}, 0.9, log);
    for (const double x : {10.4, 19.2}) to.block({x, 5.8, 1.6}, {x + 2.4, 14.2, 5}, 0.6, log);
    const auto shape = [&](double less) {
        const double left = 1 + less, right = 31 - less, back = 3.6 + less, near = 15.6 - less, bay = 1.3;
        return Outline{{left, back + 1.6}, {left + 1.6, back}, {9.4, back}, {10.8, back + bay}, {12.8, back + bay}, {14, back}, {18, back}, {19.2, back + bay}, {21.2, back + bay}, {22.6, back}, {right - 1.6, back}, {right, back + 1.6},
                       {right, near - 1.6}, {right - 1.6, near}, {22.6, near}, {21.2, near - bay}, {19.2, near - bay}, {18, near}, {14, near}, {12.8, near - bay}, {10.8, near - bay}, {9.4, near}, {left + 1.6, near}, {left, near - 1.6}};
    };
    to.plate(shape(0.2), middle, 4, 6.2, 0.4, side);
    to.plate(shape(0), middle, 5.4, kHigh, 0.7, top);
    if (!to.is_fine()) return;
    to.cord(shape(1.5), kHigh + 0.06, 0.2, grain);
    for (const double x : {6.4, 16.0, 25.6}) {
        for (const double size : {1.0, 2.6, 4.2}) {
            if (size > 4 && x != 16) continue;
            const Dot corners[] = {{-1.1, 0}, {0, -0.86}, {1.1, 0}, {0, 0.86}, {-1.1, 0}};
            to.surface(4, 1, grain, [&](double across, double below) {
                const Dot& corner = corners[std::lround(across * 4)];
                const double far = size - 0.5 * below;
                return Vector{x + corner.x * far, middle.y + corner.y * far, kHigh + 0.08};
            });
        }
    }
}

// Somebody has put a pumpkin on its end. There is still room for one who wants to sit.
void add_carved_bench(Modeller& to, int seed) {
    add_bench(to, seed);
    const bool right = seed % 2 > 0;
    Modeller on = to.laid({right ? 25.4 : 6.6, 9.2, 7.6}, {0, 1, 0}, {0, 0, 1}).sized({0, 0, 0}, 0.94);
    build_pumpkin(on, seed / 2 + right, right ? -0.22 : 0.22);
}

// This one ends a fence, or stands in one from west to east.
void add_fence_post(Modeller& to, int seed) { add_post(to, 3.8 + 0.4 * chance(seed, 0, 44), 11, 12.4 - 1.4 * chance(seed, 0, 45)); }
// From this one a rail goes on to the south.
void add_fence_way(Modeller& to, int seed) {
    add_fence_post(to, seed);
    add_south_rail(to, seed);
}
void add_fence_rail(Modeller& to, int seed) {
    const double sunk = 0.5 * chance(seed, 0, 46);
    to.rod({{{-1.4, 11, 8.8}, 1.7}, {{4, 11.2, 8.6 - sunk}, 1.9}, {{9.4, 11, 8.8}, 1.7}}, wood(Box::kStraw, 0.92));
}

constexpr VillageBody kBodies[] = {{26, 86, add_trough<add_still_water>, 16, 16.5, 17, 8, false, false, add_trough<add_ice>},
                                   {27, 89, add_square_tub<add_still_water>, 12, 16.5, 13, 9.5, false, false, add_square_tub<add_ice>}, {26, 82, add_bench, 16, 10.5, 17, 6.5, false, true, nullptr, nullptr, 0, nullptr, add_carved_bench},
                                   {26, 84, add_fence_post, 4, 11.6, 5.4, 4.2, true}, {29, 84, add_fence_way, 4, 13, 5, 7, true}, {27, 84, add_fence_rail, 4, 13, 5.4, 2.6, false},
                                   {28, 84, add_fence_rail, 4, 13, 5.4, 2.6, false}, {19, 76, add_gate_board, 0, 0, 0, 0, false, false, nullptr, nullptr, 0, add_snowed_gate_board}};

}  // namespace

void add_south_rail(Modeller& to, int) {
    to.rod({{{4, 14, 8.6}, 1.6}, {{4.3, 18, 8.4}, 1.7}, {{4, 24, 8.6}, 1.6}}, wood(Box::kStraw, 0.92));
}

void add_post(Modeller& to, double x, double y, double high) {
    const Paint bark = upright(Box::kOlive, 0.82), cut = cut_end(Box::kStraw);
    to.turned(x, y, {{3.5, 0}, {3.3, 1.6}, {3.2, high - 4.4}, {3.5, high - 1}, {3.1, high}, {0.01, high + 0.1}}, bark);
    const double wide = to.is_fine() ? 2.7 : 2.9;  // inside of its bark
    to.plate(oval({x, y}, wide, wide, to.is_fine() ? 16 : 12), {x, y}, high - 0.4, high + 0.3, 0.3, cut);
}

const VillageBody* find_wooden_body(int column, int row) {
    for (const VillageBody& one : kBodies) {
        if (one.column == column && one.row == row) return &one;
    }
    return nullptr;
}

}  // namespace beyond
