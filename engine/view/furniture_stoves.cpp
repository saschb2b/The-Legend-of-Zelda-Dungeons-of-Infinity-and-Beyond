#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/furniture.h"
#include "view/meals.h"
#include "view/rocks.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7, kGrownUp); }
Paint stone(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kStone, light); }
Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light); }
Paint embers(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kFire, light, 1); }
// Within the same pixel of the paint box, tell the close view where the tool left a mark.
// A fine hammer works sheet iron. A chisel dresses a block or just nicks its worn edges.
Paint worked(Paint paint, bool edge_only = false) {
    if (AllAround::is_on()) paint.row += edge_only ? 0.375 : 0.25;
    return paint;
}
// The steel of a smith. It is painted cooler than it is, so that it is grey in the light of his fires: what he has worn bright, and what is black
// from the forge.
Paint cold(double light) { return painted(Box::kQuartz, Matter::kSteel, light); }
Paint forged(double light) { return painted(Box::kPaleIron, Matter::kIron, light); }

// Where the front of a piece has a row of its drawing, as seen from the front (Modeller::upright), if its foot is on this row
double front_line(double row, double foot) { return (row - foot) / 0.559; }

// The dogs hold both logs clear of the ash. The moving flame rises between them (burn_in_hearth).
void fire_bed(Modeller& to, int seed) {
    const Paint black = iron(Box::kCoal, 0.9), charred = painted(Box::kUmber, Matter::kWood, 0.57);
    add_coals(to, {9.3, 21.1}, {22.7, 26.4}, 1.24, 1.16, seed);
    for (double x : {10.1, 21.9}) {
        to.rod({{{x, 18.2, 1.24}, 0.57}, {{x, 19.8, 2.84}, 0.67}, {{x, 26.9, 2.84}, 0.67}, {{x, 28.3, 1.24}, 0.57}}, black);
        to.turned(x, 27.7, {{0.82, 1.24}, {0.5, 2.6}, {0.5, 5.85}, {0.87, 6.63}, {0.22, 7.24}}, iron(Box::kSoot));
    }
    for (double y : {20.6, 25.65}) {
        const double skew = y < 22 ? 0.61 : -0.5;
        to.rod({{{8.3, y - skew, 4.11}, 1.12}, {{16, y, 4.21}, 1.23}, {{23.56, y + skew, 4.06}, 1.05}}, charred);
        to.rod({{{10.4, y - skew + 0.82, 4.47}, 0.27}, {{15.6, y + 0.96, 4.48}, 0.4}, {{21.45, y + skew + 0.79, 4.39}, 0.23}}, embers(Box::kGlow, 0.87));
    }
}

// The top of the S rests on the fixed rail. The lower curl opens towards the cook.
// There is room to lift the bail over its tip and pull the pot forwards.
void kettle_hook(Modeller& to, double at, double bar) {
    const auto bend = [&](double y, double z) {
        return Modeller::Knot{{16 + 0.23 * y, at + y, bar + z}, 0.39};
    };
    to.rod({bend(-1.16, -0.37), bend(-1.14, 0.39), bend(-0.74, 0.97), bend(0, 1.16), bend(0.79, 0.93),
            bend(1.19, 0.24), bend(1.12, -0.56), bend(-1.06, -2.96), bend(-1.08, -3.76), bend(-0.68, -4.37),
            bend(0, -4.58), bend(0.78, -4.3), bend(1.1, -3.65)}, painted(Box::kDullGold, Matter::kSteel, 0.85));
}

void hang_kettle(Modeller& to, double at, Cook cook) {
    constexpr double kBottom = 11.2, kLip = kBottom + 6, kBar = kBottom + 15;  // a hand over the logs, so there is a fire to see below it
    const Paint rubbed = painted(Box::kSandStone, Matter::kSteel, 0.86), black = iron(Box::kSoot, 0.83);
    for (double x : {7.05, 24.95}) to.block({x - 0.8, at - 1.24, kBar - 1.48}, {x + 0.8, at + 1.24, kBar + 0.9}, 0.42, black);
    to.rod({{{7.32, at, kBar}, 0.74}, {{24.68, at, kBar}, 0.74}}, rubbed);
    kettle_hook(to, at, kBar);
    to.turned(16, at, {{0.32, kBottom}, {3.85, kBottom}, {5.36, kBottom + 1.5}, {5.82, kBottom + 3.1}, {5.46, kLip - 0.79}}, worked(iron(Box::kDarkIron, 0.59)), 0.94);
    to.turned(16, at, {{4.78, kLip}, {4.61, kLip - 1.4}}, worked(iron(Box::kCoal, 0.59)), 0.94);
    to.turned(16, at, {{5.46, kLip - 0.79}, {5.96, kLip - 0.44}, {5.87, kLip + 0.28}, {4.78, kLip}}, rubbed, 0.94);
    cook(to, {{16, at, kLip - 1.05}, 4.62, 0.94});
    const auto bail = [&](double x, double over, double thick) { return Modeller::Knot{{x, at, kLip + over}, thick}; };
    to.rod({bail(10.44, -1.05, 0.46), bail(11.98, 0.68, 0.43), bail(12.95, 3.97, 0.46), bail(14.1, 5.07, 0.48), bail(16, 5.28, 0.47),
            bail(17.9, 5.07, 0.48), bail(19.05, 3.97, 0.46), bail(20.02, 0.68, 0.43), bail(21.56, -1.05, 0.46)},
           painted(Box::kCreamStone, Matter::kSteel, 0.92));
}

// Four green stones carry a pale carved capital. Their sloping faces catch the firelight
// while the narrow beds of mortar stay back in the joints.
void hearth_pier(Modeller& to, int seed, double sign) {
    constexpr double kLeft[] = {1.24, 7.9, 14.8, 21.3, 27.8};
    constexpr double kRight[] = {1.24, 7.3, 13.9, 20.7, 27.8};
    const double* levels = sign < 0 ? kLeft : kRight;
    const double x = 16 + sign * 12.02;
    Modeller pier = to.upright({x, 0, 0});
    const Paint joint = stone(Box::kMossyStone, 0.36);
    for (int i = 0; i < 4; i++) {
        const auto own = [&](int n) { return chance(seed, i + (sign < 0 ? 0 : 4), n); };
        const double half = 2.57 + 0.13 * i + 0.14 * own(221), front = 29.4 + 0.21 * i;
        const double bottom = levels[i], top = levels[i + 1] - 0.39;
        const double chip = i == (sign < 0 ? 3 : 1) ? 1.36 : 0.43;
        Outline cut{{-half, -top + chip}, {-half + chip, -top}, {half - 0.32, -top + 0.18}, {half, -top + 0.67},
                    {half - 0.12, -bottom - 0.48}, {half - 0.71, -bottom}, {-half + 0.34, -bottom - 0.14}};
        pier.plate(cut, {0, -(top + bottom) / 2}, 14.4, front, 0.32, worked(painted(Box::kMossyStone, Matter::kStone, 0.55 + 0.12 * own(222), 0.66)),
                   0.14 + 0.19 * own(224));
        // The worn arris of each stone catches a line of light across the green.
        pier.shell(1, 1, stone(Box::kMossStone, 0.94), [&](double u, double v) {
            return Vector{-half + chip + (2 * half - chip - 0.6) * u, -top + 0.22 + 0.17 * u + 0.38 * v, front + 0.26 * v};
        });
        to.block({x - half + 0.28, 14.74, top - 0.1}, {x + half - 0.28, front - 0.18, levels[i + 1] + 0.12}, 0.08, joint);
    }
    const Paint green = stone(Box::kMossyStone, 0.55);
    to.block({x - 3.32, 14.4, 27.8}, {x + 3.32, 30.3, 29.6}, 0.55, worked(stone(Box::kCreamStone, 0.60), true));
    const Paint pale = worked(stone(Box::kQuartz, 0.47), true);
    to.block({x - 3.18, 16.4, 29.6}, {x + 3.18, 29.4, 40.55}, 0.49, pale);
    to.tapered({x - 3.18, 16.4, x + 3.18, 29.4, 40.55}, {x - 3.42, 16.4, x + 3.42, 30.78, 41.8}, 0.22, pale);
    pier.block({-1.23, -38.9, 29.4}, {1.23, -34.3, 29.86}, 0.42, green);
    pier.block({-1.84, -32.9, 29.4}, {1.84, -31.3, 29.82}, 0.37, green);
}

}  // namespace

void add_fireplace(Modeller& to, int seed, Cook cook) {
    constexpr double kBack = 14.4, kFront = 29.4, kSill = 1.24, kLintel = 31.7, kHood = 16.4, kMantel = 41.8;
    const Paint olive = stone(Box::kMossyStone, 0.51);
    to.block({1.2, kBack, 0}, {30.8, 31.8, kSill}, 0.54, stone(Box::kSandStone, 0.61));
    // The smoke leaves the upper part of the back and the teeth of the lintel almost black.
    to.block({6.02, kBack, kSill}, {25.98, kHood, kLintel}, 0.28, painted(Box::kCoal, Matter::kStone, 0.33, 2.4));
    to.block({6.6, kHood, kLintel}, {25.4, 26.56, kMantel}, 0.56, olive);
    if (AllAround::is_on()) {
        // The hearth in the witch's shop stands clear of the wall. The soot ends at the lining.
        for (int i = 0; i < 5; i++) {
            const double bottom = kSill + 6.1 * i, seam = i % 2 ? 18.8 : 13.1;
            for (double x : {6.1, seam}) {
                to.block({x, 14.16, bottom}, {x == seam ? 25.9 : seam, 15, bottom + 6.1}, 0.29, stone(Box::kMossyStone, 0.58 + 0.09 * chance(seed, i, 228)));
            }
        }
    }
    // The teeth hang from the front of the hood, where one can see their ends from above.
    constexpr int teeth = 8;
    for (int i = 0; i < teeth; i++) {
        const double x = 8.3 + i * 16.0 / teeth;
        to.block({x, 24.9, kLintel - 2.28}, {x + 9.92 / teeth, 26.98, kLintel + 0.16}, 0.24, stone(Box::kMossyStone, 0.32));
    }
    fire_bed(to, seed);
    hang_kettle(to, kFront - 6, cook);
    for (double sign : {-1.0, 1.0}) hearth_pier(to, seed, sign);
    // The overhanging slab has an underside visible from the room and a worn cream arris.
    Paint slab = stone(Box::kQuartz, 0.47);
    slab.row -= 0.25;  // the smooth finish of wall_paint
    to.shell(1, 1, slab, [&](double across, double below) { return Vector{32 * across, 30.8 - 14.4 * below, kMantel}; });
    to.block({0, 16.4, kMantel}, {32, 30.8, kMantel + 2.8}, 0.77, slab);
    to.block({0.52, 30.78, kMantel + 0.68}, {31.48, 31.24, kMantel + 1.9}, 0.22, worked(stone(Box::kCreamStone, 0.6), true));
}

// Two walls of brick with pale plates on them, and between them the lower stone on which somebody cooks. The fire is below that.
void add_stove(Modeller& to, int seed, Cook cook) {
    constexpr double kFront = 27.4, kPlate = 10, kWall = 19.4;
    const Paint cream = stone(Box::kCreamStone, 0.9), pale = stone(Box::kCreamStone, 1.06), dark = stone(Box::kMossyStone, 0.24), sand = stone(Box::kSandStone, 0.6), hollow = stone(Box::kCoal, 0.8);
    const auto brick = [&](Modeller& front, double left, double top, double right, double bottom, int number) {
        front.block({left + 0.12, top + 0.15, -1.6}, {right - 0.12, bottom - 0.15, 0.3}, 0.5, stone(Box::kMossyStone, 0.5 + 0.12 * chance(seed, number, 222)));
    };
    // What is behind the plate, with a board of stone on it
    to.block({6.4, 10.4, 0}, {25.6, 13.6, 17}, 0.5, dark);
    to.block({6.2, 9.8, 16.4}, {25.8, 13.4, 18.4}, 0.7, pale);
    to.block({6.8, 13.6, 0}, {25.2, 20, 8.6}, 0.48, hollow);
    for (double x : {6.8, 21.0}) to.block({x, 20, 0}, {x + 4.2, kFront - 1.6, 8.6}, 0.45, dark);
    to.block({11, 20, 0}, {21, kFront - 0.4, 0.66}, 0.26, hollow);
    Modeller below = to.upright({0, kFront, 0});
    brick(below, 6.8, -6.4, 11, 0, 2);
    brick(below, 21, -6.4, 25.2, 0, 3);
    brick(below, 6.8, -8.6, 25.2, -6.4, 1);

    to.block({7, 13.6, 8.6}, {25, kFront + 0.5, kPlate}, 0.7, sand);
    to.rod({{{7.6, kFront + 0.1, kPlate - 0.2}, 0.55}, {{24.4, kFront + 0.1, kPlate - 0.2}, 0.55}}, cream);
    // The shallow pan sits in an iron collar. The spoon rests in what they eat.
    const double line = 20.4;
    to.turned(16, line, {{5.83, kPlate}, {6.03, 10.27}, {5.6, 10.46}, {4.25, 10.46}}, embers(Box::kDarkRed, 0.87), 0.91);
    to.turned(16, line, {{4.25, 10.38}, {5.24, 12.6}, {5.42, 13.1}, {4.8, 13.05},
              {4.5, 12.21}}, painted(Box::kSteel, Matter::kSteel, 0.93), 0.91);
    cook(to, {{16, line, 12.16}, 4.42, 0.91});
    to.rod({{{17.5, line - 1.05, 12.2}, 0.5}, {{19.9, line - 3, 13.6}, 0.53}, {{22.56, line - 5.1, 14.97}, 0.74}}, wood(Box::kHoney, 1.06));
    for (const double side : {-1.0, 1.0}) {
        const double left = side < 0 ? 0.6 : 24.8, right = left + 6.6;
        to.block({left + 0.2, 11, 0}, {right - 0.2, 27.6, 18}, 0.5, dark);
        Modeller front = to.upright({0, 28, 0});
        const double joint = left + (side < 0 ? 3 : 3.4);
        // A course hides the top of the one below when looking down into the room.
        brick(front, left, -4.6, right, 0, 15);
        brick(front, left, -9.2, joint + 0.9, -4.6, 11);
        brick(front, joint + 0.9, -9.2, right, -4.6, 13);
        brick(front, left, -13.8, right, -9.2, 14);
        brick(front, left, -17.8, joint, -13.8, 10);
        brick(front, joint, -17.8, right, -13.8, 12);
        to.block({left - 0.5, 10.6, 17.4}, {right + 0.5, 28.9, kWall}, 0.8, cream);
    }
}

namespace {

// The same range stands clear of the wall in the pub, where one sees the bond from both sides.
void range_base(Modeller& to, int seed) {
    to.block({1.08, 7.1, 0}, {46.92, 22.76, 12.2}, 0.4, stone(Box::kCoal));
    const std::initializer_list<double> straight{7.6, 15.6, 24, 32.4, 40.4, 47.6}, shifted{11.4, 19.6, 28.4, 36.6, 47.6};
    int number = 0;
    for (int row = 0; row < 3; row++) {
        const double z = row * 4.12;
        double left = 0.4;
        for (const double right : row % 2 ? shifted : straight) {
            const double own = chance(seed, number++, 222);
            const double back = 6.34 + 0.24 * own, front = 23.49 + 0.25 * own;
            // The drawing keeps the lower face olive. Only the shoulder of an upper brick catches cream light.
            const double shoulder = z + (row == 0 ? 4.06 : 2.28 + 0.18 * own);
            to.block({left + 0.14, back, z}, {right - 0.14, front, shoulder}, row == 0 ? 0.53 : 0.16, stone(Box::kOldStone, 0.9 + 0.14 * own));
            if (row > 0) to.block({left + 0.14, back, shoulder}, {right - 0.14, front, z + 4.06}, 0.53, stone(Box::kCreamStone, 0.99 + 0.14 * own));
            left = right;
        }
    }
}

void iron_pan(Modeller& to, Cook cook) {
    constexpr double kX = 24, kY = 14.6;
    const Paint black = iron(Box::kSoot, 0.62), rim = painted(Box::kSteel, Matter::kSteel, 0.9);
    to.turned(kX, kY, {{7.42, 14.2}, {7.09, 14.92}, {6.61, 15.24}, {5.37, 15.24}, {4.51, 15.44}, {4.48, 15.81}}, black);
    for (double side : {-1.0, 1.0}) {
        for (double end : {-1.0, 1.0}) {
            to.rod({{{kX + side * 6.5, kY + end * 6.1, 14.2}, 0.81}, {{kX + side * 5.85, kY + end * 5.18, 15.41}, 0.76},
                    {{kX + side * 3.65, kY + end * 3.24, 15.74}, 0.57}}, iron(end > 0 ? Box::kSteel : Box::kDullSteel));
        }
        to.rod({{{kX + side * 5, kY - 2.43, 17.12}, 0.64}, {{kX + side * 7.55, kY - 2.62, 18.18}, 0.53},
                {{kX + side * 8.53, kY - 1.63, 18.48}, 0.61}, {{kX + side * 8.53, kY + 1.63, 18.48}, 0.61},
                {{kX + side * 7.55, kY + 2.62, 18.18}, 0.53}, {{kX + side * 5, kY + 2.43, 17.12}, 0.64}}, rim);
    }
    to.turned(kX, kY, {{4.47, 15.81}, {4.97, 16.08}, {5.98, 17.83}, {5.29, 17.83}}, black);
    if (cook) to.turned(kX, kY, {{5.29, 17.83}, {4.9, 16.9}}, black);
    else to.turned(kX, kY, {{5.29, 17.83}, {4.47, 16.67}, {3.75, 16.4}, {0.04, 16.4}}, black);
    to.turned(kX, kY, {{5.98, 17.83}, {6.02, 18.28}, {5.46, 18.35}, {5.29, 17.83}}, rim);
    if (cook) cook(to, {{kX, kY, 17.2}, 5.05, 1});
}

}  // namespace

void add_range(Modeller& to, int seed, Cook cook) {
    constexpr double kBack = 5.8, kFront = 23.2, kHigh = 14.2;
    const Paint steel = painted(Box::kSteel, Matter::kSteel, 0.95), pale = painted(Box::kPaleSteel, Matter::kSteel, 0.95);
    range_base(to, seed);
    // The lip turns back under the plate to bear on the top course.
    to.tapered({0.91, kBack + 1, 47.09, kFront - 0.12, 12.3}, {0, kBack, 48, kFront + 0.7, kHigh}, 0.61, steel);
    for (const double y : {kBack + 0.7, kFront}) to.block({0.7, y - 0.6, kHigh - 0.17}, {47.3, y + 0.7, kHigh + 0.45}, 0.35, pale);
    for (const double x : {4.5, 12.5, 35.5, 43.5}) {
        for (const double y : {9.0, 19.8}) to.ball({x, y, kHigh}, {0.7, 0.65, 0.4}, iron(Box::kDullSteel));
    }
    iron_pan(to, cook);
}

namespace {

void add_plain_fireplace(Modeller& to, int seed) { add_fireplace(to, seed, add_plain_pan); }
void add_plain_stove(Modeller& to, int seed) { add_stove(to, seed, add_plain_pan); }
void add_cold_range(Modeller& to, int seed) { add_range(to, seed, nullptr); }

// Staves between broad wooden hoops, a rim of the same wood, and a lid of upright boards that lies a little deeper
struct StaveTones {
    Paint stave, hoop, foot, board, gap;
};
void add_staved(Modeller& to, const StaveTones& tones, int seed) {
    constexpr double kX = 8, kY = 16.2, kFlat = 0.88;
    const auto around = [&](double radius) { return oval({kX, kY}, radius, radius * kFlat, to.is_fine() ? 22 : 10); };
    // No false dark strips over the wood. Each stave turns into the joint,
    // from its damp foot to the upper hoop.
    const int count = to.is_fine() ? 16 : 12;
    const auto run = [&](double low, double r1, double high, double r2, Paint paint) {
        for (int i = 0; i < count; i++) {
            Paint own = paint;
            own.light *= 0.90 + 0.22 * chance(seed, i, 241);
            to.shell(to.is_fine() ? 3 : 1, 1, own, [&](double u, double v) {
                const bool joint = to.is_fine() && (u == 0 || u == 1);
                const double across = u == 0 || u == 1 ? u : u < 0.5 ? 0.08 : 0.92;
                const double a = 6.28318530718 * (0.25 - (i + across - 0.5) / count);
                const double r = (v > 0 ? r1 : r2) - (joint ? 0.32 : 0);
                return Vector{kX + r * std::cos(a), kY + r * std::sin(a) * kFlat, v > 0 ? low : high};
            });
        }
    };
    run(0, 5.86, 3.46, 6.68, tones.foot);
    to.turned(kX, kY, {{6.52, 3.38}, {7.14, 3.64}, {7.22, 5.22}, {6.86, 5.48}}, tones.hoop, kFlat);
    run(5.43, 6.83, 9.56, 7.12, tones.stave);
    to.turned(kX, kY, {{7.12, 9.55}, {7.5, 9.83}, {7.52, 11.34}, {7.07, 11.72}}, tones.hoop, kFlat);
    run(11.71, 7.07, 17.14, 6.41, tones.stave);
    to.turned(kX, kY, {{6.4, 17}, {7, 18}, {7, 19.4}, {6.4, 20.2}, {5.4, 20.2}, {5, 19}, {5, 18}}, tones.hoop, kFlat);
    to.plate(around(5.1), {kX, kY}, 17.4, 18.2, 0.1, tones.gap);
    // Three boards with gaps between them
    for (const double x : {-3.3, 0.0, 3.3}) {
        const double half = x == 0 ? 1.4 : 1, reach = std::sqrt(std::max(26 - x * x, 0.0)) * kFlat - (x == 0 ? 0 : 0.5);
        to.block({kX + x - half, kY - reach, 17.8}, {kX + x + half, kY + reach, 18.9 + 0.2 * chance(seed, static_cast<int>(x), 230)}, 0.35, tones.board);
    }
    if (!to.is_fine()) return;
    for (const double x : {-6.0, 6.0}) to.block({kX + x - 0.7, kY - 0.6, 19.9}, {kX + x + 0.7, kY + 0.2, 20.4}, 0.1, tones.gap);
}
// It has stood there for so long that it is dark and a little green, most of all at its foot.
void add_old_barrel(Modeller& to, int seed) { add_staved(to, {upright(Box::kBark, 0.74), wood(Box::kOlive, 0.70), upright(Box::kMossyStone, 0.70), wood(Box::kOlive, 0.76), wood(Box::kHollow, 0.8)}, seed); }
void add_light_barrel(Modeller& to, int seed) { add_staved(to, {upright(Box::kBrown, 1.02), wood(Box::kHoney, 0.95), upright(Box::kDark, 0.9), wood(Box::kHoney, 0.95), wood(Box::kDark, 0.8)}, seed); }

// A stave ends at the edge of each iron hoop. Its narrow bevel meets the next stave
// down in the joint. The end grain is visible all the way round the sunken lid.
struct RedBarrel {
    static constexpr double kX = 8, kY = 16.2, kFlat = 0.88, kTurn = 6.283185307179586;
    int count, index;

    Vector point(double part, double radius, double z) const {
        const double a = kTurn * (0.25 - (index + part - 0.42) / count);
        return {kX + radius * std::cos(a), kY + radius * std::sin(a) * kFlat, z};
    }

    void stave(Modeller& to, int seed, int course) const {
        const auto own = [&](int n) { return chance(seed, index, n); };
        const double top = 20.02 + 0.46 * own(231), wear = own(232), lean = 0.7 * own(233) - 0.35;
        const double worn = 3.26 + 1.66 * own(234), lip = 6.46 + 0.28 * own(235);
        const Paint wine = upright(Box::kDarkRed, 0.74 + 0.26 * own(236)), bare = upright(Box::kBrown, 0.61 + 0.19 * own(237));
        const auto strip = [&](double r1, double z1, double slope1, double r2, double z2, double slope2, const Paint& paint) {
            to.shell(3, 1, paint, [&](double u, double v) {
                const bool joint = u == 0 || u == 1;
                const double across = joint ? u : u < 0.5 ? 0.075 : 0.925;
                const double z = v > 0 ? z1 + slope1 * across : z2 + slope2 * across;
                return point(across, (v > 0 ? r1 : r2) - (joint ? 0.39 : 0), z);
            });
        };
        if (course == 0) {
            strip(5.83, 0, 0, 6.62, worn, lean, bare);
            strip(6.62, worn, lean, 7.01, 6.54, 0, wine);
            return;
        }
        if (course == 1) {
            // Where a hoop slipped, the red has rubbed away to a sliver of oak.
            if (to.is_fine() && wear > 0.42) {
                strip(7.21, 8.44, 0, 7.23, 8.54, 0.82 * wear, bare);
                strip(7.23, 8.54, 0.82 * wear, 7.14, 12.62, 0, wine);
            } else strip(7.21, 8.44, 0, 7.14, 12.62, 0, wine);
            return;
        }
        strip(6.99, 14.54, 0, lip, top - 0.48, 0, wine);
        const Paint end = wood(wear > 0.72 ? Box::kBrown : Box::kRed, 0.69 + 0.23 * own(236));
        to.shell(3, 3, end, [&](double u, double v) {
            const bool joint = u == 0 || u == 1;
            const double across = joint ? u : u < 0.5 ? 0.075 : 0.925;
            if (v == 1) return point(across, lip - (joint ? 0.39 : 0), top - 0.48);
            const double radius = v == 0 ? 5.18 : v < 0.5 ? 5.12 : lip - 0.3;
            return point(across, radius, (v == 0 ? 18.28 : top) - (joint ? 0.28 : 0));
        });
    }
};

void add_red_barrel(Modeller& to, int seed) {
    constexpr double kX = RedBarrel::kX, kY = RedBarrel::kY, kFlat = RedBarrel::kFlat;
    const int count = to.is_fine() ? 16 : 12;
    const auto staves = [&](int course) {
        for (int i = count / 2; i > 0; i--) {
            RedBarrel{count, i}.stave(to, seed, course);
            RedBarrel{count, 1 - i}.stave(to, seed, course);
        }
    };
    // Each run of staves hides the far side of the hoop below it.
    const Paint iron_band = painted(Box::kDarkIron, Matter::kIron, 0.86, 0.56);
    staves(0);
    to.turned(kX, kY, {{6.88, 6.54}, {7.38, 6.74}, {7.56, 8.09}, {7.14, 8.44}}, iron_band, kFlat);
    staves(1);
    to.turned(kX, kY, {{7.06, 12.62}, {7.48, 12.81}, {7.36, 14.26}, {6.86, 14.54}}, iron_band, kFlat);
    to.turned(kX, kY, {{5.24, 17.76}, {5.24, 18.23}, {0.18, 18.23}}, wood(Box::kUmber, 0.55), kFlat);
    for (int i = 0; i < 3; i++) {
        const double y = kY + (i - 1) * 2.64, half = i == 1 ? 4.81 : 3.72;
        to.block({kX - half, y - 1.22, 18.23}, {kX + half, y + 1.22, 18.79 + 0.21 * chance(seed, i, 230)}, 0.24, wood(Box::kBrown, 0.81 + i * 0.06));
    }
    staves(2);
    // The scarf joints on the fronts of the hoops have worn bright at the rivets.
    Modeller face = to.upright({kX, kY + 7.43 * kFlat, 0});
    for (double z : {7.49, 13.58}) {
        face.block({-1.08, -z - 0.73, -0.33}, {1.08, -z + 0.73, 0.28}, 0.26, painted(Box::kDullGold, Matter::kSteel, 0.94));
        if (to.is_fine()) {
            for (double x : {-0.62, 0.62}) {
                face.shell(2, 2, iron(Box::kSoot), [&](double u, double v) {
                    const bool middle = u == 0.5 && v == 0.5;
                    const double wide = u == 0.5 || v == 0.5 ? 0.55 : 0.38;
                    return Vector{x + (u - 0.5) * wide, -z + (v - 0.5) * wide, middle ? 0.47 : 0.28};
                });
            }
        }
    }
}

// Slats of warm wood that somebody has nailed into a box, with a pale rope to carry it by. Some of what was bought is still in it.
void add_crate(Modeller& to, int seed) {
    constexpr double kLeft = 0.8, kRight = 15.2, kBack = 5.2, kFront = 15.4, kHigh = 12;
    const Paint honey = wood(Box::kHoney, 0.88), brown = wood(Box::kBrown, 0.98), post = upright(Box::kHoney, 0.84), nail = iron(Box::kSoot), dark = wood(Box::kUmber, 0.42);
    to.block({kLeft + 0.6, kBack + 0.6, 0}, {kRight - 0.6, kFront - 0.7, 1.4}, 0.3, wood(Box::kDark, 0.7));
    // The boards at its back, and the shade between those in front
    to.block({kLeft + 0.4, kBack, 1}, {kRight - 0.4, kBack + 1, kHigh - 0.6}, 0.3, brown);
    to.surface(1, 2, dark, [&](double across, double below) { return Vector{kLeft + 1 + (kRight - kLeft - 2) * across, below < 0.4 ? kBack + 1 : kFront - 1, below > 0.6 ? 1.0 : kHigh - 2.6}; });
    for (const double x : {kLeft, kRight - 1.2}) to.block({x, kBack + 0.2, 1}, {x + 1.2, kFront - 0.4, kHigh}, 0.3, honey);
    const double inside = kHigh - 2.4;
    if (to.is_fine()) {
        const int what = static_cast<int>(chance(seed, 0, 247) * 3);
        for (int i = 0; i < 7; i++) {
            const double x = 3.6 + (i % 4) * 2.9 + (i / 4) * 1.4 + 0.5 * chance(seed, i, 248), y = 8.6 + (i / 4) * 3.4;
            if (what == 0) to.ball({x, y, inside}, {1.6, 1.5, 1.5}, painted(i % 3 ? Box::kGarnet : Box::kAmber, Matter::kGlaze, 0.85));
            else if (what == 1) to.turned(x, y, {{1.4, inside - 2}, {1.2, inside}, {0.6, inside + 1}, {0.6, inside + 3}, {0.01, inside + 3.2}}, painted(i % 2 ? Box::kForest : Box::kSpice, Matter::kGlass, 0.95));
            else to.rod({{{x - 2, y + 1.4 * chance(seed, i, 249), inside}, 0.3}, {{x, y - 0.6, inside + 0.9}, 0.35}, {{x + 2.2, y + 0.6, inside + 0.1}, 0.25}}, painted(Box::kStrawInside, Matter::kCloth, 0.95));
        }
        // The rope, from one side of its back to the other
        to.rod({{{5.6, 6.2, kHigh - 0.6}, 0.45}, {{6, 7, kHigh + 2.4}, 0.5}, {{8, 7.4, kHigh + 3.6}, 0.55}, {{10, 7, kHigh + 2.4}, 0.5}, {{10.4, 6.2, kHigh - 0.6}, 0.45}}, painted(Box::kPine, Matter::kCloth, 0.95));
    }
    to.block({kLeft + 0.6, 9.6, kHigh - 1.4}, {kRight - 0.6, 10.8, kHigh - 0.5}, 0.3, wood(Box::kDark));
    Modeller front = to.upright({0, kFront, 0});
    front.block({kLeft + 0.3, -6.6, -0.9}, {kRight - 0.3, -4.6, -0.1}, 0.3, brown);
    front.block({kLeft + 0.3, -2, -0.9}, {kRight - 0.3, 0, 0.1}, 0.3, brown);
    // Upright slats, and the rim over them
    int number = 0;
    for (const double x : {0.8, 3.1, 5.2, 9.6, 11.7, 14.0}) {
        const double own = chance(seed, number++, 246);
        front.block({x, -kHigh + 0.6, -0.7}, {x + 1.2, 0, 0.4}, 0.35, upright(Box::kBrown, 0.92 + 0.2 * own));
    }
    front.block({kLeft - 0.2, -kHigh - 0.2, -0.9}, {kRight + 0.2, -kHigh + 1.8, 0.7}, 0.4, post);
    if (!to.is_fine()) return;
    for (const double x : {1.5, 3.8, 12.3, 14.6}) front.ball({x, -kHigh + 0.9, 0.7}, {0.35, 0.35, 0.2}, nail);
}

// Glowing coals in an iron trough. A smith needs them all day.
void add_forge(Modeller& to, int seed) {
    constexpr double kBack = 1, kFront = 13.6, kHigh = 8.6;
    const Paint plate = forged(0.38), rim = cold(0.5), pale = painted(Box::kPaleSteel, Matter::kSteel, 0.95);
    const Paint soot = iron(Box::kCoal, 0.78);
    for (double x : {2.2, 24.6}) {
        to.tapered({x, 8.6, x + 5.2, 13, 0}, {x + 0.6, 9.1, x + 4.6, 12.6, 3.8}, 0.44, rim);
        if (AllAround::is_on()) to.tapered({x, 1.8, x + 5.2, 6.2, 0}, {x + 0.6, 2.3, x + 4.6, 5.8, 3.8}, 0.44, rim);
    }
    // A draught under the coals, between two iron cheeks.
    if (AllAround::is_on()) {
        to.block({1.2, kBack + 0.4, 3.1}, {30.8, kFront - 2.6, 7.3}, 0.6, soot);
        for (double x : {1.2, 21.4}) to.block({x, kFront - 3.4, 3.1}, {x + 9.4, kFront - 0.5, 7.3}, 0.42, plate);
        for (double x : {11.6, 14.5, 17.4, 20.3}) to.block({x - 0.43, kFront - 1.8, 3.2}, {x + 0.43, kFront - 0.9, 7}, 0.17, forged(0.25));
        to.block({9.9, kFront - 2.9, 2.94}, {22.1, kFront - 0.52, 3.78}, 0.22, forged(0.22));
    } else {
        to.block({1.2, kBack + 0.4, 3.1}, {30.8, kFront - 0.5, 7.3}, 0.42, plate);
    }
    // The lip rises around the bed. The coals at the edge have cooled to black.
    // Only the inside of the trough shows between the cheeks. Its rim covers the ends.
    to.surface(1, 1, soot, [](double u, double v) { return Vector{3.88 + 24.24 * u, 3.18 + 7.04 * v, 7.91}; });
    constexpr double back = 3.2, front = 10.2;
    for (double x : {0.6, 28.1}) to.block({x, kBack, 7.2}, {x + 3.3, kFront, 9.1}, 0.57, plate);
    to.block({3.9, kBack, 7.2}, {28.1, back, 9.1}, 0.39, plate);
    to.block({3.9, front, 7.2}, {28.1, kFront, 9.1}, 0.53, plate);
    to.surface(1, 1, embers(Box::kGlow, 0.8), [](double u, double v) { return Vector{4 + 24 * u, back + (front - back) * v, 8.18}; });
    const int columns = to.is_fine() ? 13 : 6, rows = to.is_fine() ? 4 : 2;
    for (int i = 0; i < columns * rows; i++) {
        const auto own = [&](int which) { return chance(seed, i, which); };
        const double across = (i % columns + 0.3 + 0.4 * own(232)) / columns, below = (i / columns + 0.3 + 0.4 * own(233)) / rows, edge = std::max(std::fabs(2 * across - 1), std::fabs(2 * below - 1));
        const Paint paint = own(230) < (edge > 0.76 ? 0.39 : 0.07) ? painted(Box::kSoot, Matter::kRough, 0.6) : edge > 0.76 ? embers(Box::kHotGlow, 0.8) : own(231) < 0.62 ? embers(Box::kHottestGlow, 1.1) : embers(Box::kHotGlow, 1.05);
        const double half = (to.is_fine() ? 1 : 1.9) * (0.8 + 0.4 * own(234));
        add_rock(to, {4.6 + 22.8 * across, back + 0.5 + (front - back - 1) * below, 8.17}, {half, half * 0.86, 0.85 + 0.46 * own(235)}, paint, seed + 13 * i, true);
    }
    for (const double x : {0.2, 30.0}) to.block({x, kBack - 0.2, kHigh - 1}, {x + 1.8, kFront + 0.2, kHigh + 0.8}, 0.5, rim);
    to.block({0.2, kFront - 0.7, kHigh - 0.4}, {31.8, kFront + 0.2, kHigh + 0.7}, 0.4, rim);
    for (double x : {1.6, 30.4}) {
        to.block({x - 1.35, kFront - 1.9, 3.36}, {x + 1.35, kFront + 0.55, kHigh + 1}, 0.51, pale);
        if (to.is_fine()) for (double z : {4.65, 8.12}) to.ball({x, kFront + 0.54, z}, {0.53, 0.28, 0.53}, forged(0.3));
    }
}

// It is as large as his forge, bright along its edges and dull where he strikes. His hammer lies on it.
void add_smiths_anvil(Modeller& to, int) {
    constexpr double kHigh = 10;
    const Paint dark = forged(0.3), face = cold(0.62), worn = cold(0.42);
    to.tapered({3.3, 5.8, 21.8, 15.6, 0}, {4.6, 6.4, 20.4, 15.1, 1.7}, 0.56, dark);
    to.tapered({4.5, 6.4, 20.5, 15.1, 1.68}, {8.2, 8.1, 16, 13.2, 3.86}, 0.46, forged(0.24));
    to.tapered({8.2, 8.1, 16, 13.2, 3.86}, {3, 5.4, 20.4, 15.2, 7.69}, 0.61, dark);
    to.rod({{{17.4, 10.4, 7}, 3.1}, {{23.4, 10.4, 7.7}, 2.38}, {{28.6, 10.5, 8.8}, 1.31}, {{31, 10.6, 9.3}, 0.39}}, face);
    to.block({1.2, 4.8, 7.36}, {19.4, 15.8, kHigh}, 0.66, face);
    to.surface(1, 1, worn, [](double u, double v) { return Vector{3.2 + 13.8 * u, 6.6 + 7.4 * v, kHigh + 0.06}; });
    // The head and the thick end of the handle both rest on the striking surface.
    to.rod({{{5.2, 13.32, 10.76}, 0.87}, {{6.9, 11.84, 11.04}, 0.73}, {{11.1, 8.17, 11.62}, 0.64}}, wood(Box::kOchre, 1.05));
    Modeller head = to.set({10.3, 8.91, 11.49}, {0.66, 0.75, 0}, {-0.75, 0.66, 0}, {0, 0, 1});
    head.block({-3.63, -1.32, -1.39}, {3.63, 1.32, 1.39}, 0.37, iron(Box::kSoot, 1.5));
    for (double x : {-3.89, 2.6}) head.block({x, -1.5, -1.45}, {x + 1.29, 1.5, 1.45}, 0.3, forged(0.24));
}

// Each guard rests on two hooks. One blade passes just in front of the other.
void hung_sword(Modeller& front, double side) {
    const double depth = side < 0 ? 2.13 : 3.52;
    Modeller blade = front.set({24 - side * 2.3, -6.94, 0}, {0.91, 0.414 * side, 0}, {-0.414 * side, 0.91, 0}, {0, 0, 1});
    for (double x : {-1.45, 1.45}) {
        blade.rod({{{x, 0.88, 0.82}, 0.34}, {{x, 0.88, depth + 0.43}, 0.34}, {{x, 0.15, depth + 0.84}, 0.34}}, forged(0.2));
    }
    const Outline edge{{0, -15.24}, {0.93, -12.64}, {0.91, 0}, {-0.91, 0}, {-0.93, -12.64}};
    blade.plate(edge, {0, -6}, depth - 0.42, depth + 0.42, 0.32, painted(Box::kPaleSteel, Matter::kSteel, 0.96));
    blade.rod({{{-2.27, -0.3, depth}, 0.42}, {{0, 0, depth}, 0.65}, {{2.27, -0.3, depth}, 0.42}}, cold(0.53));
    blade.rod({{{0, 0, depth}, 0.63}, {{0, 4.12, depth}, 0.53}}, iron(Box::kDarkIron));
    blade.ball({0, 4.18, depth}, {0.81, 0.81, 0.76}, cold(0.48));
}

// What a smith sells and works with, on a wall of steel between two iron posts: two crossed swords, and two hammers with their heads down
void add_tools(Modeller& to, int) {
    constexpr double kFront = 23.2, kFoot = 23.4;
    const auto line = [](double row) { return front_line(row, kFoot); };
    const Paint dull = forged(0.22), steel = cold(0.55), black = iron(Box::kBlack);
    to.block({0.6, 19.4, 0}, {47.4, kFront + 1.2, 2.6}, 0.5, black);
    // Each fitting lies flat against the plate, within the narrow space behind the anvil.
    Modeller front = to.laid({0, kFront + 0.39, 0}, {0, 0, -1}, {0, 0.6, 0});
    front.block({0.6, line(11), -1.3}, {47.4, line(22.6), 1.12}, 0.56, dull);
    if (to.is_fine()) {
        for (double side : {-1.0, 1.0}) {
            const double x = 24 + 21.6 * side;
            front.rod({{{x, line(12.6), 1.02}, 0.32}, {{x - 0.5 * side, line(19), 1.02}, 0.48}}, steel);
            front.rod({{{x - 1.3 * side, line(16.6), 1.04}, 0.31}, {{x - 2 * side, line(21), 1.04}, 0.35}}, steel);
        }
    }
    front.block({0.2, line(9), -1.42}, {47.8, line(11.6), 1.53}, 0.6, steel);
    front.rod({{{1, line(10.2), 1.41}, 0.64}, {{47, line(10.2), 1.41}, 0.64}}, painted(Box::kPaleSteel, Matter::kSteel));
    for (double x : {5.5, 42.5}) {
        front.rod({{{x, line(5.5), 1.57}, 0.89}, {{x, line(12), 1.57}, 0.89}}, black);
        front.block({x - 1.67, line(11.4), 0.7}, {x + 1.67, line(15), 2.16}, 0.45, black);
        front.ball({x, line(13.4), 2.1}, {0.84, 0.84, 0.51}, steel);
        front.ball({x, line(4.6), 1.57}, {2, 2.4, 1.8}, black);
        front.ball({x - 0.4, line(4.4), 2.93}, {0.7, 0.8, 0.5}, steel);
    }
    for (double sign : {-1.0, 1.0}) hung_sword(front, sign);
    for (double x : {12.5, 35.5}) {
        // The red collar above the bent strap keeps the hammer from slipping through it.
        front.rod({{{x, line(10.6), 2.62}, 0.75}, {{x, line(19.2), 2.62}, 0.85}}, wood(Box::kWine, 1.1));
        for (double row : {11.4, 14.2}) front.block({x - 1, line(row), 1.66}, {x + 1, line(row + 1.2), 3.59}, 0.4, painted(Box::kEmber, Matter::kVarnish, 1.05));
        const double y = line(15.6);
        front.rod({{{x - 1.19, y, 0.98}, 0.39}, {{x - 1.19, y, 3.6}, 0.39}, {{x + 1.19, y, 3.6}, 0.39}, {{x + 1.19, y, 0.98}, 0.39}}, black);
        front.block({x - 2.6, line(18.4), 1.56}, {x + 2.6, line(20.6), 3.64}, 0.6, steel);
        for (double end : {x - 2.22, x + 2.22}) front.block({end - 0.7, line(17.7), 1.39}, {end + 0.7, line(20.6), 3.87}, 0.5, steel);
    }
}

constexpr VillageBody kStoves[] = {{72, 76, add_plain_fireplace, 16, 25.4, 17.6, 6.4, false}, {76, 76, add_plain_stove, 16, 20, 18, 11, false}, {80, 76, add_cold_range, 24, 15, 25.4, 10.4, false},
                                   {74, 90, add_red_barrel, 8, 17, 9.4, 8, true}, {76, 90, add_old_barrel, 8, 17, 9.4, 8, true}, {78, 90, add_light_barrel, 8, 17, 9.4, 8, true},
                                   {48, 91, add_crate, 8, 10.6, 9.4, 6.4, false},
                                   {81, 88, add_forge, 16, 7.6, 17.6, 8, false}, {81, 86, add_smiths_anvil, 13, 11.2, 11, 5.4, false}, {80, 90, add_tools, 24, 22, 25, 3.6, false}};

constexpr Hearth kHearths[] = {{72, 76, 16, 23.4, 13, RoomFire::kHearth}, {76, 76, 16, 28, 3.4, RoomFire::kStove},
                               {81, 88, 16, 6.8, 9.4, RoomFire::kForge}, {69, 76, 17.2, 19, 19, RoomFire::kCandle}, {116, 62, 16, -3, 2.4, RoomFire::kIron}};

}  // namespace

// Between the middle and upper hoops. A short oak key closes the brass cock.
void add_tapped_keg(Modeller& to, int seed) {
    add_old_barrel(to, seed);
    const Paint brass = painted(Box::kCopper, Matter::kIron, 0.76);
    Modeller front = to.upright({8, 21.76, 14.28});
    front.turned(0, 0, {{1.94, 0}, {1.86, 0.84}, {1.06, 1.08}}, brass);
    to.rod({{{8, 22.72, 14.28}, 1.06}, {{8, 25.73, 14.28}, 0.88}, {{8.58, 26.55, 13.63}, 0.83}, {{8.68, 26.64, 12.02}, 0.74}}, brass);
    to.rod({{{8, 24.7, 14.74}, 0.57}, {{8, 24.7, 16.81}, 0.47}}, brass);
    to.rod({{{6.22, 24.7, 16.81}, 0.56}, {{9.78, 24.7, 16.81}, 0.56}}, wood(Box::kDark, 0.9));
}

// Lumps of coal. Some glow through and through, red or orange, most of all in the middle. The others are black, and a few grey with ash. Below
// all of them one sees how hot it is there.
void add_coals(Modeller& to, const Dot& from, const Dot& till, double z, double size, int seed, PaintBox::Colour black) {
    const auto own = [&](int number, int which) { return chance(seed, number, which); };
    const double wide = till.x - from.x, deep = till.y - from.y;
    to.surface(2, 2, embers(Box::kGlow, 0.8), [&](double across, double below) {
        const double bend = (across - 0.5) * (across - 0.5) + (below - 0.5) * (below - 0.5);
        return Vector{from.x + wide * across, from.y + deep * below, z + 0.6 - bend};
    });
    const double high = size;
    if (!to.is_fine()) size *= 1.4;
    // The outermost lie over the edge of the glow, one beside the other.
    const int rows = std::max(static_cast<int>(deep / size / 1.3), 2), columns = std::max(static_cast<int>(wide / size / 1.55), 2);
    for (int i = 0; i <= rows * (columns + 1) + columns; i++) {
        const int column = i % (columns + 1), row = i / (columns + 1);
        const bool at_side = column == 0 || column == columns;
        const double x = from.x + (column + (at_side ? 0 : 0.5 * (row % 2) - 0.25) + 0.4 * (own(i, 232) - 0.5)) * wide / columns;
        const double y = from.y + (row + 0.4 * (own(i, 233) - 0.5)) * deep / rows;
        const double edge = std::max(std::fabs(2 * (x - from.x) / wide - 1), std::fabs(2 * (y - from.y) / deep - 1));
        // From 0 for what is hot to 1 for what has gone out
        const double cold = std::clamp(0.72 * own(i, 230) + 0.62 * edge * edge * edge, 0.0, 1.0), half = size * (0.66 + 0.34 * own(i, 231));
        if (own(i, 227) < 0.05 && edge < 0.9) continue;
        const Paint paint = cold < 0.07 ? embers(Box::kHottestGlow) : cold < 0.24 ? embers(Box::kHotGlow) : cold < 0.40 ? embers(Box::kGlow)
            : painted(own(i, 228) < 0.12 ? Box::kSoot : black, Matter::kRough, 0.5 + 0.4 * own(i, 228), 0.5);
        add_rock(to, {x, y, z}, {half, half * 0.86, high * (0.8 + 0.6 * own(i, 234))}, paint, seed + 13 * i, true);
    }
}

// It stands on its own foot, and a hammer lies on it.
void add_anvil(Modeller& to, const Vector& at, int) {
    const Paint dark = iron(Box::kDullSteel, 0.85), face = painted(Box::kSteel, Matter::kSteel, 0.8);
    const double x = at.x, y = at.y;
    to.tapered({x + 5, y + 7, x + 21, y + 14.6, 0}, {x + 6.4, y + 8, x + 19.6, y + 13.8, 3}, 0.6, dark);
    to.tapered({x + 8.4, y + 8.6, x + 17.6, y + 13.4, 2.8}, {x + 7, y + 8, x + 19, y + 13.8, 6.4}, 0.8, dark);
    to.rod({{{x + 18, y + 10.8, 7.8}, 2.3}, {{x + 23.4, y + 10.8, 8.6}, 1.9}, {{x + 28.6, y + 10.9, 9.4}, 1}, {{x + 31, y + 11, 9.8}, 0.3}}, face);
    to.block({x + 3, y + 7.2, 6}, {x + 19.4, y + 14.4, 10}, 0.9, face);
    if (!to.is_fine()) return;
    to.rod({{{x + 8.6, y + 12.4, 10.6}, 0.55}, {{x + 14, y + 10, 10.9}, 0.6}}, wood(Box::kOchre));
    to.rod({{{x + 13, y + 8, 11.2}, 1.3}, {{x + 14.2, y + 9.8, 11.3}, 1}, {{x + 15.4, y + 11.8, 11.2}, 1.3}}, iron(Box::kSoot, 1.3));
}

const Hearth* find_hearth(int column, int row) {
    for (const Hearth& hearth : kHearths) {
        if (hearth.column == column && hearth.row == row) return &hearth;
    }
    return nullptr;
}

const VillageBody* find_stove(int column, int row) {
    for (const VillageBody& stove : kStoves) {
        if (stove.column == column && stove.row == row) return &stove;
    }
    return nullptr;
}

}  // namespace beyond
