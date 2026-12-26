#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/furniture.h"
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
// The steel of a smith. It is painted cooler than it is, so that it is grey in the light of his fires: what he has worn bright, and what is black
// from the forge.
Paint cold(double light) { return painted(Box::kQuartz, Matter::kSteel, light); }
Paint forged(double light) { return painted(Box::kPaleIron, Matter::kIron, light); }

// Where the front of a piece has a row of its drawing, as seen from the front (Modeller::upright), if its foot is on this row
double front_line(double row, double foot) { return (row - foot) / 0.559; }

// A hearth of olive stones below a broad frame of pale ones, which goes around it like an arch. Its hood has teeth along its edge, and a kettle
// hangs in it from a bar, by a handle as tall as itself. The fire is so near that all of it is painted much darker and cooler than it is seen.
void add_fireplace(Modeller& to, int seed) {
    constexpr double kBack = 21.4, kFront = 28.8, kFoot = 29.4;
    const auto line = [](double row) { return front_line(row, kFoot); };
    const Paint soot = stone(Box::kCoal, 0.16), sand = stone(Box::kQuartz, 0.36), cream = stone(Box::kQuartz, 0.52), olive = stone(Box::kMossyStone, 0.62), shade = stone(Box::kMossyStone, 0.3), iron_dark = iron(Box::kCoal);
    if (AllAround::is_on()) {
        // Its chimney, from behind and from both sides
        constexpr double kEnd = 16.6, kDeep = kBack + 0.4 - kEnd;
        const Paint own = stone(Box::kMossyStone, 0.52), pale = stone(Box::kQuartz, 0.33);
        close_with_stones(to, {1.8, kEnd, 28.4, kDeep, -line(12.4)}, {own, stone(Box::kMossyStone, 0.6), shade, 6.2, 9}, seed);
        for (const double x : {1.8, 25.8}) to.block({x, kBack - 0.4, 0}, {x + 4.4, kFront - 4, -line(12.4)}, 0.5, own);
        close_with_stones(to, {2.2, kEnd + 0.4, 27.6, kDeep, -line(2.8), -line(11)}, {pale, stone(Box::kQuartz, 0.4), stone(Box::kQuartz, 0.16), 6.4, 11}, seed + 1);
        for (const double x : {2.2, 25.4}) to.block({x, kBack - 0.4, -line(12)}, {x + 4.4, kFront - 5, -line(2.8)}, 0.5, pale);
        to.block({0.3, kEnd - 1, -line(12.8)}, {31.7, kBack + 0.5, -line(10.8)}, 0.9, sand);
        to.block({-0.2, kEnd - 0.6, -line(4)}, {32.2, kFront + 0.6, -line(1.6)}, 0.9, sand);
    }
    to.surface(1, 2, soot, [&](double across, double below) { return Vector{6 + 20 * across, kBack + 0.6, 40 * (1 - below)}; });
    to.block({6, kBack + 0.4, 0}, {26, kFront - 0.4, 1.2}, 0.4, shade);
    add_coals(to, {9.4, kBack + 1.4}, {22.6, kFront - 1}, 1, 1.4, seed);
    Modeller front = to.upright({0, kFront, 0});
    // The hood, and the stones that carry it
    to.surface(1, 1, olive, [&](double across, double below) { return Vector{6 + 20 * across, 24.4 + 3 * below, -line(3.4 + 4.8 * below)}; });
    for (int i = 0; i < 8; i++) front.block({8.6 + i * 2, line(7.8), -2.6}, {9.7 + i * 2, line(9.2), -1.2}, 0.3, olive);
    for (const double side : {-1.0, 1.0}) {
        front.block({16 + side * 6 - 2, line(9.8), -4}, {16 + side * 6 + 2, line(11.2), -1.4}, 0.5, shade);
        front.block({16 + side * 6.6 - 1.4, line(11), -4}, {16 + side * 6.6 + 1.4, line(12.2), -1.8}, 0.5, shade);
    }
    front.block({6.4, line(12.8), -4}, {25.6, line(15), -2}, 0.6, olive);
    front.rod({{{6.8, line(13.3), -2}, 0.6}, {{25.2, line(13.3), -2}, 0.6}}, sand);
    // The kettle: open, black inside, and with a pale rim
    const double kettle = 24.6;
    to.turned(16, kettle, {{3.4, 3.6}, {5, 5.4}, {5.6, 8.2}, {5.5, 9.8}}, iron(Box::kMossyStone, 0.6), 0.8);
    to.turned(16, kettle, {{5.5, 9.6}, {5.9, 10.2}, {5.6, 10.8}, {4.9, 10.6}, {4.5, 9.2}}, painted(Box::kSandStone, Matter::kSteel, 0.66), 0.8);
    to.plate(oval({16, kettle}, 4.8, 3.8, to.is_fine() ? 16 : 10), {16, kettle}, 8.8, 9.4, 0.1, iron_dark);
    const auto handle = [&](double x, double row, double thick) { return Modeller::Knot{{x, kettle + 3.2, (kettle * 0.829 + 5.5 + 2.65 - row) / 0.559}, thick}; };
    to.rod({handle(13.4, 23.6, 0.6), handle(13.4, 14.4, 0.6), handle(14.4, 12.8, 0.65), handle(16, 12.2, 0.7), handle(17.6, 12.8, 0.65), handle(18.6, 14.4, 0.6), handle(18.6, 23.6, 0.6)}, painted(Box::kCreamStone, Matter::kSteel, 0.95));
    // Its two sides get narrower towards the floor, and each stone is worn pale along its upper edge.
    struct Course {
        double left, top, bottom;
    };
    for (const double side : {-1.0, 1.0}) {
        front.block({16 + side * 11.8 - 3.6, line(13), -5}, {16 + side * 11.8 + 3.6, 0, -1.4}, 0.6, stone(Box::kMossyStone, AllAround::is_on() ? 0.5 : 0.14));
        int number = 0;
        for (const Course& course : {Course{0.9, 13, 17.8}, {1.8, 18.8, 21.8}, {2.2, 22.8, 25.8}, {3, 26.8, 29.4}}) {
            const double inner = 6.9, own = 0.56 + 0.12 * chance(seed + (side > 0 ? 40 : 0), number++, 222);
            const double left = side < 0 ? course.left : 32 - inner, right = side < 0 ? inner : 32 - course.left;
            front.block({left, line(course.top), -5}, {right, line(course.bottom) - 0.3, 0.2}, 0.9, stone(Box::kMossyStone, own));
            front.rod({{{left + 0.6, line(course.top) + 0.7, 0}, 0.62}, {{right - 0.6, line(course.top) + 0.7, 0}, 0.62}}, sand);
        }
    }
    // The frame: its two sides, and the beam over them
    for (const double side : {-1.0, 1.0}) {
        const double left = side < 0 ? 0.3 : 24.9, right = left + 6.8;
        front.block({left, line(2.6), -6}, {right, line(12.6), 1}, 1.2, sand);
        const double from = line(3.4), till = line(11.9);
        front.cord(rounded(left + 0.7, from, right - 0.7, till, 1.4), 1, 0.62, cream);
        front.plate(rounded(left + (side < 0 ? 2 : 3), line(5), left + (side < 0 ? 3.8 : 4.8), line(7.6), 0.6), {left + (side < 0 ? 2.9 : 3.9), line(6.3)}, 0.9, 1.1, 0.1, olive);
        front.block({left + (side < 0 ? 3 : 0.8), line(9.2), 0.8}, {left + (side < 0 ? 6 : 3.8), line(10), 1.12}, 0.1, olive);
    }
    front.plate(softened({{-0.4, line(3)}, {1.2, line(1.7)}, {30.8, line(1.7)}, {32.4, line(3)}, {32.2, line(4.2)}, {-0.2, line(4.2)}}), {16, line(3)}, -1.8, 1.4, 0.8, sand);
    front.rod({{{0.4, line(2.2), -0.8}, 0.6}, {{31.6, line(2.2), -0.8}, 0.6}}, cream);
    front.rod({{{0.8, line(3.6), 1.4}, 0.55}, {{31.2, line(3.6), 1.4}, 0.55}}, cream);
}

// Two walls of brick with pale plates on them, and between them the lower stone on which somebody cooks. The fire is below that.
void add_stove(Modeller& to, int seed) {
    constexpr double kFront = 27.4, kPlate = 10, kWall = 19.4;
    const Paint cream = stone(Box::kCreamStone, 0.9), pale = stone(Box::kCreamStone, 1.06), olive = stone(Box::kMossyStone, 0.8), dark = stone(Box::kMossyStone, 0.24), sand = stone(Box::kSandStone, 0.6), hollow = stone(Box::kCoal, 0.8);
    const auto brick = [&](Modeller& front, double left, double top, double right, double bottom, int number) {
        front.block({left + 0.12, top + 0.15, -1.6}, {right - 0.12, bottom - 0.15, 0.3}, 0.5, stone(Box::kMossyStone, 0.5 + 0.12 * chance(seed, number, 222)));
        if (to.is_fine()) front.rod({{{left + 0.6, top + 0.5, 0.2}, 0.32}, {{right - 0.6, top + 0.5, 0.2}, 0.32}}, number % 2 ? olive : sand);
    };
    // What is behind the plate, with a board of stone on it
    to.block({6.4, 10.4, 0}, {25.6, 13.6, 17}, 0.5, dark);
    to.block({6.2, 9.8, 16.4}, {25.8, 13.4, 18.4}, 0.7, pale);
    to.block({6.8, 13, 0}, {25.2, kFront - 0.6, 9}, 0.5, dark);
    Modeller below = to.upright({0, kFront, 0});
    brick(below, 6.8, -8.6, 25.2, -6.4, 1);
    brick(below, 6.8, -6.4, 11, 0, 2);
    brick(below, 21, -6.4, 25.2, 0, 3);
    below.plate(rounded(11, -6.6, 21, 0.2, 2.2), {16, -3}, 0.3, 0.45, 0.05, hollow);
    if (to.is_fine()) {
        for (int i = 0; i < 5; i++) to.ball({12.6 + i * 1.7, kFront - 0.4 + 0.3 * (i % 2), 0.9}, {1.1, 0.7, 0.8}, i % 2 ? embers(Box::kHotGlow, 0.9) : painted(Box::kSoot, Matter::kRough, 0.7));
    }
    to.block({7, 12.6, 8.6}, {25, kFront + 0.5, kPlate}, 0.7, sand);
    to.rod({{{7.6, kFront + 0.1, kPlate - 0.2}, 0.55}, {{24.4, kFront + 0.1, kPlate - 0.2}, 0.55}}, cream);
    // Somebody's meal is nearly done. The spoon is still in it.
    const double line = 20.4;
    to.plate(oval({16, line + 0.7}, 5.8, 5, to.is_fine() ? 18 : 10), {16, line + 0.7}, kPlate - 0.1, kPlate + 0.24, 0.1, painted(Box::kDarkRed, Matter::kRough, 0.8));
    to.turned(16, line, {{3.2, 10.6}, {4.8, 12}, {5.5, 14}, {5.2, 14.5}, {4.5, 13.7}, {4.1, 12.8}, {0.01, 12.7}}, painted(Box::kSteel, Matter::kSteel, 0.95), 0.9);
    to.plate(oval({16, line}, 4.2, 3.7, to.is_fine() ? 16 : 8), {16, line}, 12.6, 13.1, 0.1, painted(Box::kDark, Matter::kGlaze, 0.9));
    to.ball({14.8, line + 0.8, 13.2}, {1.6, 1.3, 0.7}, painted(Box::kEmber, Matter::kGlaze, 0.95));
    to.ball({17.6, line - 0.8, 13.2}, {1.2, 1, 0.6}, painted(Box::kMeat, Matter::kGlaze));
    to.rod({{{16.2, line + 0.4, 13.4}, 0.5}, {{18.6, line - 2.4, 15}, 0.5}, {{20.8, line - 5, 16.6}, 0.75}}, wood(Box::kHoney, 0.95));
    for (const double side : {-1.0, 1.0}) {
        const double left = side < 0 ? 0.6 : 24.8, right = left + 6.6;
        to.block({left + 0.2, 11, 0}, {right - 0.2, 27.6, 18}, 0.5, dark);
        Modeller front = to.upright({0, 28, 0});
        const double joint = left + (side < 0 ? 3 : 3.4);
        brick(front, left, -17.8, joint, -13.8, 10);
        brick(front, joint, -17.8, right, -13.8, 12);
        brick(front, left, -13.8, right, -9.2, 14);
        brick(front, left, -9.2, joint + 0.9, -4.6, 11);
        brick(front, joint + 0.9, -9.2, right, -4.6, 13);
        brick(front, left, -4.6, right, 0, 15);
        to.block({left - 0.5, 10.6, 17.4}, {right + 0.5, 28.9, kWall}, 0.8, cream);
        to.cord(rounded(left + 0.3, 11.6, right - 0.3, 28, 0.8), kWall - 0.1, 0.5, pale);
    }
}

// Pale bricks under a plate of steel. In its middle is a round black hearth, with four claws that carry a pan.
void add_kitchen(Modeller& to, int seed) {
    constexpr double kBack = 5.8, kFront = 23.2, kHigh = 14.2, kX = 24, kY = 14.6;
    const Paint steel = painted(Box::kSteel, Matter::kSteel, 0.95), pale = painted(Box::kPaleSteel, Matter::kSteel, 0.95), dull = iron(Box::kDullSteel), black = iron(Box::kBlack, 1.15);
    to.block({0.6, kBack + 1, 0}, {47.4, kFront - 0.8, 12.6}, 0.4, stone(Box::kBlack, 0.8));
    Modeller front = to.upright({0, kFront, 0});
    // The joints of a row. Both lists have names, because a list without one may be gone before the loop reads it.
    const std::initializer_list<double> straight{7.6, 15.6, 24, 32.4, 40.4, 47.6}, shifted{11.4, 19.6, 28.4, 36.6, 47.6};
    int number = 0;
    for (int row = 0; row < 3; row++) {
        const double top = -12.4 + row * 4.15;
        double left = 0.4;
        for (const double right : row % 2 ? shifted : straight) {
            const double own = chance(seed, number++, 222);
            front.block({left + 0.2, top + 0.2, -1.6}, {right - 0.2, top + 3.95, 0.2}, 0.7, stone(Box::kOldStone, 0.9 + 0.16 * own));
            if (row < 2) front.block({left + 0.3, top + 0.1, -1}, {right - 0.3, top + 1.9, 0.5}, 0.6, stone(Box::kCreamStone, 0.98 + 0.1 * own));
            left = right;
        }
    }
    to.block({0, kBack, 12.2}, {48, kFront + 0.7, kHigh}, 0.7, steel);
    for (const double y : {kBack + 0.7, kFront}) to.block({0.7, y - 0.6, kHigh - 0.4}, {47.3, y + 0.7, kHigh + 0.4}, 0.35, pale);
    if (to.is_fine()) {
        for (const double x : {4.5, 12.5, 35.5, 43.5}) {
            for (const double y : {9.0, 19.8}) to.ball({x, y, kHigh}, {0.7, 0.65, 0.4}, dull);
        }
    }
    const auto ring = [&](double radius) { return oval({kX, kY}, radius, radius * 0.96, to.is_fine() ? 24 : 12); };
    to.plate(ring(7.4), {kX, kY}, kHigh - 0.2, kHigh + 1.2, 0.5, black);
    to.cord(ring(4.5), kHigh + 1.3, 0.5, dull);
    to.plate(ring(3.9), {kX, kY}, kHigh + 0.9, kHigh + 1.28, 0.1, stone(Box::kBlack, 0.6));
    for (const double side : {-1.0, 1.0}) {
        // A grip on each side, and the claws
        to.rod({{{kX + side * 6.2, kY - 2.6, kHigh + 1.4}, 0.45}, {{kX + side * 6.8, kY, kHigh + 1.8}, 0.5}, {{kX + side * 6.2, kY + 2.6, kHigh + 1.4}, 0.45}}, steel);
        for (const double end : {-1.0, 1.0}) to.rod({{{kX + side * 6.8, kY + end * 6.2, kHigh + 0.4}, 0.9}, {{kX + side * 6, kY + end * 5.4, kHigh + 1.3}, 0.9}, {{kX + side * 5, kY + end * 4.6, kHigh + 1.5}, 0.5}}, end > 0 ? pale : steel);
    }
}

// How far a hoop goes around a barrel: half of it is all that one sees from the south.
struct Hoop {
    double from = AllAround::is_on() ? 1.5 : 1.08, turn = AllAround::is_on() ? 2 : 1.16;
    double angle(double across) const { return 3.14159 * (from - turn * across); }
    int pieces(int half) const { return AllAround::is_on() ? half * 7 / 4 : half; }
};

// Staves between broad wooden hoops, a rim of the same wood, and a lid of upright boards that lies a little deeper
struct StaveTones {
    Paint stave, hoop, foot, board, gap;
};
void add_staved(Modeller& to, const StaveTones& tones, int seed) {
    constexpr double kX = 8, kY = 16.2, kFlat = 0.88;
    const auto around = [&](double radius) { return oval({kX, kY}, radius, radius * kFlat, to.is_fine() ? 22 : 10); };
    to.turned(kX, kY, {{5.8, 0}, {6.4, 2.6}, {6.7, 4.4}}, tones.foot, kFlat);
    to.turned(kX, kY, {{6.7, 4}, {7.1, 8.6}, {6.9, 14}, {6.4, 18.6}}, tones.stave, kFlat);
    if (to.is_fine()) {
        for (int i = 0; i < (AllAround::is_on() ? 16 : 8); i++) {
            const double angle = 3.14159 * (0.05 + 0.9 * i / 7.0), side = std::cos(angle), out = std::sin(angle) * kFlat;
            to.rod({{{kX + side * 6, kY + out * 6, 0.4}, 0.13}, {{kX + side * 7.14, kY + out * 7.14, 8.8}, 0.17}, {{kX + side * 6.5, kY + out * 6.5, 18.6}, 0.13}}, tones.gap);
        }
    }
    const Hoop hoop;
    const auto add_hoop = [&](double z, double radius, double high) {
        to.surface(hoop.pieces(to.is_fine() ? 16 : 6), to.is_fine() ? 3 : 1, tones.hoop, [&](double across, double below) {
            const double angle = hoop.angle(across), out = radius + 0.55 * std::sin(below * 3.14159);
            return Vector{kX + std::cos(angle) * out, kY + std::sin(angle) * out * kFlat, z + high * (0.5 - below)};
        });
    };
    add_hoop(4.4, 6.75, 2);
    add_hoop(10.6, 7.1, 2);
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

// Somebody has painted this one rose red, down to a wavy edge. Its two hoops have pale clasps.
void add_red_barrel(Modeller& to, int seed) {
    constexpr double kX = 8, kY = 16.2, kFlat = 0.88;
    const Paint rose = painted(Box::kRed, Matter::kVarnish, 1.08), deep = painted(Box::kDarkRed, Matter::kVarnish, 1), bare = upright(Box::kDark, 0.95), clasp = painted(Box::kCream, Matter::kGold, 0.95), hollow = wood(Box::kUmber, 0.55);
    to.turned(kX, kY, {{5.6, 0}, {6.4, 2.6}, {7, 7}}, bare, kFlat);
    // The paint: it has run down between the staves, and stopped.
    const Hoop hoop;
    to.surface(hoop.pieces(to.is_fine() ? 28 : 8), to.is_fine() ? 4 : 2, deep, [&](double part, double below) {
        const double angle = hoop.angle(part), across = (1.08 - angle / 3.14159) / 1.16, low = 4.6 + 1.3 * std::cos(across * 3.14159 * 7) + 1.4 * std::fabs(across - 0.5), z = 18.6 + (low - 18.6) * below;
        const double radius = 6.5 + 0.75 * std::sin(std::clamp((18.6 - z) / 16, 0.0, 1.0) * 2.6) + 0.12;
        return Vector{kX + std::cos(angle) * radius, kY + std::sin(angle) * radius * kFlat, z};
    });
    for (const double z : {7.6, 13.6}) {
        const double radius = z < 10 ? 7.2 : 7.15;
        to.surface(hoop.pieces(to.is_fine() ? 16 : 6), to.is_fine() ? 3 : 1, rose, [&](double across, double below) {
            const double angle = hoop.angle(across), out = radius + 0.55 * std::sin(below * 3.14159);
            return Vector{kX + std::cos(angle) * out, kY + std::sin(angle) * out * kFlat, z + 2.4 * (0.5 - below)};
        });
        to.block({kX - 1.2, kY + radius * kFlat - 0.4, z - 0.9}, {kX + 1.2, kY + radius * kFlat + 0.95, z + 1}, 0.35, clasp);
    }
    // A broad rim around its opening, in which boards lie across
    to.turned(kX, kY, {{6.5, 16.6}, {7.1, 17.8}, {7.1, 19.4}, {6.4, 20.3}, {4.9, 20.3}, {4.4, 19.4}, {4.4, 17.6}}, rose, kFlat);
    to.plate(oval({kX, kY}, 4.5, 4, to.is_fine() ? 18 : 10), {kX, kY}, 17, 17.8, 0.1, hollow);
    for (int i = 0; i < 3; i++) {
        const double y = kY - 2.5 + i * 2.5, half = i == 1 ? 4.2 : 3.4;
        to.block({kX - half, y - 1.05, 17.6}, {kX + half, y + 1.05, 18.7 + 0.2 * chance(seed, i, 230)}, 0.35, wood(i == 1 ? Box::kOlive : Box::kBrown, 1));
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
    for (const double x : {2.6, 23.4}) to.block({x, kFront - 5, 0}, {x + 6, kFront - 0.2, 3}, 0.5, rim);
    to.block({0.8, kBack + 0.4, 2.4}, {31.2, kFront - 0.4, 7.4}, 0.8, forged(0.23));
    to.block({0.4, kBack, 6.8}, {31.6, kFront, kHigh}, 0.7, plate);
    // Its bed: bright yellow in the middle, orange at the edge, and white where it is hottest
    const double back = 3.2, front = 10.2, middle = (back + front) / 2;
    to.plate(rounded(3.4, back - 0.6, 28.6, front + 0.6, 1.6), {16, middle}, kHigh - 0.3, kHigh + 0.2, 0.1, iron(Box::kBlack, 0.8));
    to.plate(rounded(4, back, 28, front, 1.4), {16, middle}, kHigh, kHigh + 0.3, 0.1, embers(Box::kGlow));
    const int columns = to.is_fine() ? 13 : 6, rows = to.is_fine() ? 4 : 2;
    for (int i = 0; i < columns * rows; i++) {
        const auto own = [&](int which) { return chance(seed, i, which); };
        const double across = (i % columns + 0.3 + 0.4 * own(232)) / columns, below = (i / columns + 0.3 + 0.4 * own(233)) / rows, edge = std::max(std::fabs(2 * across - 1), std::fabs(2 * below - 1));
        const Paint paint = own(230) < 0.05 ? painted(Box::kSoot, Matter::kRough, 0.6) : edge > 0.76 ? embers(Box::kHotGlow, 0.8) : own(231) < 0.62 ? embers(Box::kHottestGlow, 1.1) : embers(Box::kHotGlow, 1.05);
        const double half = (to.is_fine() ? 1 : 1.9) * (0.8 + 0.4 * own(234));
        add_rock(to, {4.6 + 22.8 * across, back + 0.5 + (front - back - 1) * below, kHigh + 0.1}, {half, half * 0.86, half * 1.1}, paint, seed + 13 * i, true);
    }
    for (const double x : {0.2, 30.0}) to.block({x, kBack - 0.2, kHigh - 1}, {x + 1.8, kFront + 0.2, kHigh + 0.8}, 0.5, rim);
    to.block({0.2, kFront - 0.7, kHigh - 0.4}, {31.8, kFront + 0.2, kHigh + 0.7}, 0.4, rim);
    for (const double x : {1.4, 30.6}) to.block({x - 1.4, kFront - 1.8, kHigh - 0.9}, {x + 1.4, kFront + 0.6, kHigh + 1}, 0.5, pale);
}
// It is as large as his forge, bright along its edges and dull where he strikes. His hammer lies on it.
void add_smiths_anvil(Modeller& to, int) {
    constexpr double kHigh = 10;
    const Paint dark = forged(0.3), face = cold(0.62), worn = cold(0.42);
    to.tapered({4, 6, 22, 15.4, 0}, {5.6, 7, 20.4, 14.4, 3}, 0.6, dark);
    to.tapered({7.6, 7.6, 18.4, 14, 2.8}, {5, 6.4, 20, 15, 6.2}, 0.8, dark);
    to.rod({{{17.4, 10.4, 7}, 2.9}, {{23.4, 10.4, 7.8}, 2.5}, {{28.6, 10.5, 8.8}, 1.4}, {{31, 10.6, 9.3}, 0.5}}, face);
    to.block({1.2, 4.8, 5.8}, {19.4, 15.8, kHigh}, 0.9, face);
    to.plate(rounded(3.2, 6.6, 17, 14, 1), {10, 10.3}, kHigh - 0.3, kHigh + 0.1, 0.05, worn);
    to.rod({{{5.8, 13, kHigh + 0.8}, 0.75}, {{9.8, 9.6, kHigh + 1.3}, 0.75}}, wood(Box::kOchre, 1.05));
    to.rod({{{7.4, 6.8, kHigh + 1.6}, 1.7}, {{9.4, 8.4, kHigh + 1.6}, 1.3}, {{11, 9.6, kHigh + 1.6}, 1.3}, {{13.2, 11.4, kHigh + 1.6}, 1.7}}, iron(Box::kSoot, 1.5));
}

// What a smith sells and works with, on a wall of steel between two iron posts: two crossed swords, and two hammers with their heads down
void add_tools(Modeller& to, int) {
    constexpr double kFront = 23.2, kFoot = 23.4;
    const auto line = [](double row) { return front_line(row, kFoot); };
    const Paint dull = forged(0.32), steel = cold(0.55), pale = painted(Box::kPaleSteel, Matter::kSteel, 1.1), black = iron(Box::kBlack, 1), shade = iron(Box::kBlack, 0.5);
    to.block({0.6, 19.4, 0}, {47.4, kFront + 0.4, 2.6}, 0.5, black);
    Modeller front = to.upright({0, kFront, 0});
    front.block({0.6, line(11), -1.8}, {47.4, line(22.6), -0.4}, 0.5, dull);
    // Worn bright at both ends and along its upper edge
    if (to.is_fine()) {
        for (const double side : {-1.0, 1.0}) {
            for (const auto& [x, from, till] : std::initializer_list<std::array<double, 3>>{{21.6, 12.6, 19}, {20.4, 14.6, 21.6}, {19.4, 17, 21}}) front.rod({{{24 + side * x, line(from), -0.5}, 0.3}, {{24 + side * (x - 0.5), line(till), -0.5}, 0.5}}, steel);
            for (const auto& [x, row] : std::initializer_list<std::array<double, 2>>{{14.6, 12.6}, {7.6, 14.6}, {16.6, 17.2}}) front.block({24 + side * x - 1, line(row), -0.6}, {24 + side * x + 1, line(row + 0.7), -0.3}, 0.1, steel);
        }
    }
    front.block({0.2, line(9), -2.4}, {47.8, line(11.6), 0.2}, 0.6, steel);
    front.rod({{{1, line(10.2), 0.1}, 0.75}, {{47, line(10.2), 0.1}, 0.75}}, pale);
    for (const double x : {5.5, 42.5}) {
        front.rod({{{x, line(6), 0.2}, 0.8}, {{x, line(12), 0.2}, 0.8}}, black);
        front.block({x - 1.7, line(11.4), -0.4}, {x + 1.7, line(15), 0.6}, 0.4, black);
        front.ball({x, line(13.4), 0.7}, {0.8, 0.8, 0.5}, steel);
        front.ball({x, line(4.6), 0.2}, {2, 2.4, 1.8}, black);
        front.ball({x - 0.4, line(4.4), 1.7}, {0.7, 0.8, 0.5}, pale);
    }
    // The shade of the swords, and then the swords: their points are up.
    for (const double over : {0.0, 1.0}) {
        for (const double side : {-1.0, 1.0}) {
            const double down = over > 0 ? 0 : 0.9, z = over > 0 ? 0.8 : -0.2;
            front.rod({{{24 + side * 4.9, line(12.2) + down, z}, over > 0 ? 0.3 : 0.7}, {{24 + side * 2.4, line(16) + down, z + 0.1}, over > 0 ? 0.85 : 1.2}, {{24 - side * 1.6, line(20) + down, z}, over > 0 ? 0.85 : 1.2}}, over > 0 ? pale : shade);
            if (over == 0) continue;
            front.rod({{{24 - side * 0.2, line(20.2), 1.2}, 0.5}, {{24 - side * 3.4, line(18.6), 1.2}, 0.5}}, steel);
            front.rod({{{24 - side * 1.8, line(20.2), 1.1}, 0.6}, {{24 - side * 3, line(22.2), 1.1}, 0.75}}, steel);
        }
    }
    for (const double x : {12.5, 35.5}) {
        front.block({x - 2.8, line(17.8), -0.6}, {x + 2.8, line(21.2), 0.4}, 0.5, shade);
        front.rod({{{x, line(10.6), 0.7}, 0.75}, {{x, line(18.4), 0.7}, 0.85}}, wood(Box::kWine, 1.1));
        for (const double row : {11.4, 14.2}) front.block({x - 1, line(row), 0}, {x + 1, line(row + 1.2), 1.7}, 0.4, painted(Box::kEmber, Matter::kVarnish, 1.05));
        front.block({x - 2.6, line(18.4), 0}, {x + 2.6, line(20.6), 2}, 0.6, steel);
        for (const double side : {-1.0, 1.0}) front.block({x + side * 2.2 - 0.7, line(17.7), 0}, {x + side * 2.2 + 0.7, line(20.6), 2.1}, 0.5, steel);
    }
}

constexpr VillageBody kStoves[] = {{72, 76, add_fireplace, 16, 25.4, 17.6, 6.4, false}, {76, 76, add_stove, 16, 20, 18, 11, false}, {80, 76, add_kitchen, 24, 15, 25.4, 10.4, false},
                                   {74, 90, add_red_barrel, 8, 17, 9.4, 8, true}, {76, 90, add_old_barrel, 8, 17, 9.4, 8, true}, {78, 90, add_light_barrel, 8, 17, 9.4, 8, true},
                                   {48, 91, add_crate, 8, 10.6, 9.4, 6.4, false},
                                   {81, 88, add_forge, 16, 7.6, 17.6, 8, false}, {81, 86, add_smiths_anvil, 13, 11.2, 11, 5.4, false}, {80, 90, add_tools, 24, 22, 25, 3.6, false}};

constexpr Hearth kHearths[] = {{72, 76, 16, 27.6, 13, RoomFire::kHearth}, {76, 76, 16, 28, 3.4, RoomFire::kStove}, {80, 76, 24, 14.6, 15.8, RoomFire::kPlate},
                               {81, 88, 16, 6.8, 9.4, RoomFire::kForge}, {69, 76, 17.2, 19, 19, RoomFire::kCandle}, {116, 62, 16, -3, 2.4, RoomFire::kIron}};

}  // namespace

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
