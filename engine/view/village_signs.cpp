#include "view/village_signs.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.8); }
Paint metal(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light, 0.8); }

// All signs are carved from wood, in the few tones that the game has for them: what is painted would be the loudest thing in the street. Only the gem
// of the jeweller is red.
enum Tone { kPale, kLight, kMiddle, kDeep, kReddish, kGroove };
Paint carved(Tone tone, double light = 1) {
    constexpr PaintBox::Colour kTones[] = {Box::kWarmCream, Box::kRope, Box::kDarkRope, Box::kDark, Box::kDarkGold, Box::kBark};
    return painted(kTones[tone], tone == kPale ? Matter::kSand : Matter::kWood, tone == kGroove ? 0.5 * light : light, 0.85);
}

// Three boards one below the other, on which the ware lies. Their upper edges are worn light.
void add_boards(Modeller& to, double top = 9.4) {
    constexpr struct { double in, high; } kBoards[] = {{1.6, 3.5}, {0.6, 3.6}, {2.0, 3.0}};
    double y = top;
    for (const auto& board : kBoards) {
        const double left = 0.5 + board.in, right = 31.5 - board.in;
        to.plate(rounded(left, y, right, y + board.high, 1.3), {16, y + board.high / 2}, 0, 1.6, 0.6, carved(kDeep, 0.98));
        to.rod({{{left + 0.8, y + 0.75, 1.35}, 0.5}, {{16, y + 0.7, 1.5}, 0.6}, {{right - 0.8, y + 0.75, 1.35}, 0.5}}, carved(kLight));
        if (to.is_fine()) {
            for (const double x : {left + 1.8, right - 1.8}) to.ball({x, y + board.high * 0.62, 1.6}, {0.45, 0.45, 0.3}, metal(Box::kSoot));
        }
        y += board.high + 0.5;
    }
}

// An apple and a fish
void add_food(Modeller& to) {
    add_boards(to);
    to.ball({5.8, 14.8, 1.8}, {3.4, 4.7, 2.8}, carved(kDeep));
    to.ball({9.2, 14.8, 1.8}, {3.3, 4.7, 2.8}, carved(kDeep));
    to.ball({9.4, 15.0, 3.4}, {1.7, 2.2, 1.3}, carved(kLight));
    to.rod({{{7.5, 12.4, 3}, 0.55}, {{7.6, 9.8, 3.2}, 0.55}}, carved(kMiddle));
    to.rod({{{6.2, 9.6, 3.2}, 0.55}, {{8.9, 9.4, 3.2}, 0.6}}, carved(kLight));
    to.plate(softened({{18.8, 13.8}, {15.4, 10.6}, {17, 14.2}, {15.6, 18.2}}, 1), {17.2, 14.2}, 1.6, 3.2, 0.5, carved(kPale));
    to.ball({23.2, 13.9, 1.8}, {5.7, 3.4, 2.6}, carved(kLight));
    to.ball({21.6, 12.7, 3.0}, {2.9, 1.7, 1.5}, carved(kPale));
    to.rod({{{20.4, 11, 2.6}, 0.6}, {{22.8, 9.8, 2.8}, 0.8}, {{25.2, 11, 2.6}, 0.5}}, carved(kMiddle));
    to.rod({{{21.6, 17.0, 2.6}, 0.6}, {{22.8, 18.6, 2.6}, 0.7}}, carved(kPale));
    to.ball({26.6, 13.3, 3.9}, {0.7, 0.7, 0.5}, carved(kGroove));
    to.rod({{{25, 11.8, 3.9}, 0.28}, {{24.5, 13.8, 4.3}, 0.32}, {{25, 15.8, 3.9}, 0.28}}, carved(kMiddle));
}

void add_weapons(Modeller& to) {
    add_boards(to);
    to.plate({{8.9, 18.4}, {8.9, 5.4}, {10.5, 2.8}, {12.1, 5.4}, {12.1, 18.4}}, {10.5, 11}, 1.6, 3.2, 0.7, carved(kMiddle));
    to.rod({{{10.5, 5.6, 3.4}, 0.4}, {{10.5, 17, 3.4}, 0.55}}, carved(kPale));
    to.rod({{{7.6, 19.2, 2.6}, 0.7}, {{10.5, 19.2, 3}, 0.85}, {{13.4, 19.2, 2.6}, 0.7}}, carved(kLight));
    to.rod({{{10.5, 20, 2.6}, 0.8}, {{10.5, 22.6, 2.6}, 0.75}}, carved(kDeep));
    to.ball({10.5, 23, 2.6}, {1.1, 0.9, 1}, carved(kMiddle));
    const Outline shield = softened({{16, 8.8}, {21, 9.8}, {26, 8.8}, {26, 17}, {24.4, 19.6}, {21, 21.2}, {17.6, 19.6}, {16, 17}}, 1);
    to.plate(shield, {21, 14}, 1.4, 3.2, 0.8, carved(kPale), 0.5);
    Outline inner;
    for (const Dot& dot : shield) inner.push_back({21 + (dot.x - 21) * 0.76, 14.6 + (dot.y - 14) * 0.74});
    to.plate(inner, {21, 14.6}, 3, 3.5, 0.2, carved(kDeep), 0.5);
    // Its field is chequered.
    for (int i = 0; i < 20; i++) {
        const double x = 18.1 + i % 4 * 1.95, y = 12.6 + i / 4 * 1.45, wide = std::fabs(x - 21) + (y > 16.6 ? (y - 16.6) * 1.1 : 0);
        if ((i % 4 + i / 4) % 2 == 0 && wide < 3.2) to.block({x - 0.9, y - 0.7, 3.4}, {x + 0.9, y + 0.7, 4.3}, 0.3, carved(i % 3 ? kLight : kMiddle));
    }
    to.block({17.4, 10.4, 3.2}, {24.6, 11.6, 4.3}, 0.4, carved(kLight));
}

void add_chest(Modeller& to) {
    add_boards(to);
    to.block({8.4, 7.2, 0.8}, {23.6, 22.6, 2.4}, 0.7, carved(kGroove, 1.2));
    constexpr Tone kStaves[] = {kLight, kReddish, kLight, kDeep, kLight};
    for (int i = 0; i < 5; i++) to.block({9 + i * 2.84, 8, 1.8}, {11.64 + i * 2.84, 13.2, 4.6 - 0.2 * std::fabs(i - 2.0)}, 0.8, carved(kStaves[i]));
    to.block({9, 13, 2}, {23, 14.8, 4.9}, 0.5, carved(kMiddle));
    to.block({9, 15.9, 2}, {23, 21.8, 3.6}, 0.4, carved(kDeep));
    for (const double x : {9.0, 21.8}) to.block({x, 15.8, 2}, {x + 1.2, 22, 4.4}, 0.4, carved(kMiddle));
    to.block({9, 20.8, 2}, {23, 22, 4.4}, 0.4, carved(kMiddle));
    to.plate(rounded(13.8, 14.4, 18.2, 18.6, 1), {16, 16.4}, 4, 5.4, 0.5, carved(kLight));
    to.ball({16, 16.6, 5.4}, {0.75, 1, 0.3}, carved(kGroove));
}

void add_potion(Modeller& to) {
    add_boards(to);
    to.ball({16, 17, 2}, {5.8, 5.4, 3.0}, carved(kDeep));
    to.cord(oval({16, 17}, 5.7, 5.3, 18), 2.6, 0.75, carved(kPale));
    to.ball({16.9, 18, 3.4}, {1.8, 2.3, 1.9}, carved(kLight));
    to.block({14.3, 10, 1.4}, {17.7, 13, 3.8}, 0.9, carved(kDeep));
    to.block({13.4, 10.8, 1.4}, {18.6, 12.1, 4.3}, 0.5, carved(kPale));
    to.block({14, 7.8, 1.6}, {18, 10.6, 4}, 0.9, carved(kLight));
    // A spark in the glass
    to.rod({{{16.2, 14.6, 4.9}, 0.4}, {{19, 14.6, 4.8}, 0.4}}, carved(kPale));
    to.rod({{{17.6, 13.2, 4.8}, 0.4}, {{17.6, 16, 5}, 0.4}}, carved(kPale));
}

void add_pub(Modeller& to) {
    const auto board = [](double in) {
        const double aside = 1.2 + in, upper = 8.9 + in, lower = 20.3 - in, slant = in * 0.5;
        return Outline{{aside, 15.2 - slant}, {aside, 12.6 + slant}, {4.8 + slant, upper}, {27.2 - slant, upper}, {32 - aside, 12.6 + slant}, {32 - aside, 15.2 - slant}, {28.2 - slant, lower}, {3.8 + slant, lower}};
    };
    for (const double x : {3.8, 24.4}) to.block({x, 19.8, 0}, {x + 3.8, 22.2, 1.8}, 0.5, carved(kMiddle));
    to.plate(board(0), {16, 14.6}, 0, 1.4, 0.6, carved(kDeep));
    // One carved frame inside of the other
    to.cord(board(0), 1.5, 1.2, carved(kLight));
    to.cord(board(1.7), 1.4, 0.7, carved(kMiddle));
    // Letters of small blocks: left, upper, right and lower edge of each
    constexpr double kLetters[][4] = {{11, 12.6, 12.3, 18}, {12.2, 12.6, 14.4, 13.8}, {12.2, 15, 14.4, 16.2}, {13.2, 13.2, 14.4, 15.8},
                                      {15.2, 12.6, 16.5, 18}, {17.2, 12.6, 18.5, 18}, {15.8, 16.8, 18, 18},
                                      {19.3, 12.6, 20.6, 18}, {20.5, 12.6, 22.2, 13.7}, {20.5, 14.7, 22.2, 15.8}, {20.5, 16.9, 22.2, 18}, {21.6, 13.1, 22.8, 15.1}, {21.6, 15.4, 22.9, 17.5}};
    for (const auto& [left, upper, right, lower] : kLetters) to.block({left, upper, 1}, {right, lower, 2.4}, 0.25, carved(kPale));
}

void add_arcade(Modeller& to) {
    add_boards(to, 7.4);
    to.block({8.4, 2.2, 0.8}, {23.6, 22.8, 3}, 0.8, carved(kMiddle));
    to.block({8.8, 2.6, 2.6}, {23.2, 6.2, 4.6}, 0.6, carved(kLight));
    for (int i = 0; i < 10; i++) to.block({10.2 + i * 1.18, 3.9 + i % 2 * 0.9, 4.3}, {11.1 + i * 1.18, 4.7 + i % 2 * 0.9, 4.9}, 0.2, carved(kDeep));
    for (const double x : {8.8, 21.7}) to.block({x, 6, 2.6}, {x + 1.5, 15, 4.4}, 0.4, carved(kLight));
    to.block({10.4, 6.4, 2.6}, {21.6, 13.8, 3.3}, 0.3, carved(kGroove));
    to.block({11.2, 7.2, 3.2}, {20.8, 13, 3.8}, 0.4, carved(kDeep));
    to.block({12.2, 8.8, 3.7}, {19.8, 11.8, 4.2}, 0.3, carved(kReddish));
    to.block({17.8, 10, 4}, {19.8, 11.8, 4.5}, 0.3, carved(kLight));
    to.block({8.8, 14.8, 2.6}, {23.2, 19.6, 4.6}, 0.5, carved(kMiddle));
    to.rod({{{12.6, 17.4, 4.6}, 0.45}, {{12.4, 14.9, 6}, 0.45}}, carved(kGroove));
    to.ball({12.4, 14.4, 6.2}, {1.1, 1.1, 1}, carved(kGroove, 1.4));
    for (int i = 0; i < 4; i++) to.ball({17.4 + i % 2 * 2.8, 15.9 + i / 2 * 1.9, 4.7}, {0.75, 0.75, 0.5}, carved(kPale));
    to.block({8.8, 20.6, 2.6}, {23.2, 22.8, 4.2}, 0.4, carved(kDeep));
}

void add_book(Modeller& to) {
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double at) { return 16 + side * at; };
        to.block({std::min(x(0.8), x(15.4)), 8.2, 0}, {std::max(x(0.8), x(15.4)), 22.4, 1.4}, 0.8, carved(kDeep));
        // Pages bend down to the fold.
        to.surface(to.is_fine() ? 6 : 2, 1, carved(kMiddle), [&](double across, double below) {
            const double at = side > 0 ? across : 1 - across, high = 1.4 + 1.9 * std::sin(std::min(at * 1.5, 1.0) * kPi / 2) * (1 - 0.25 * at);
            return Vector{x(0.8 + at * 13.6), 9 + 12.4 * below, high};
        });
        to.rod({{{x(2.6), 9.3, 2.6}, 0.55}, {{x(8), 9.3, 3.4}, 0.6}, {{x(14.4), 9.3, 2.9}, 0.55}}, carved(kPale));
        to.rod({{{x(14.4), 9.6, 2.9}, 0.6}, {{x(14.4), 21.2, 2.9}, 0.6}}, carved(kLight));
        if (!to.is_fine()) continue;
        for (int line = 0; line < 4; line++) {
            const double y = 12.4 + line * 2.2;
            to.rod({{{x(4.6), y, 3.25}, 0.34}, {{x(7.6 + line % 2), y, 3.3}, 0.34}}, carved(kGroove));
            to.rod({{{x(9.2 + line % 2), y, 3.2}, 0.34}, {{x(12.2), y, 3.1}, 0.34}}, carved(kGroove));
        }
    }
    // The band that holds it, and a quill
    to.rod({{{12.6, 9.6, 2}, 0.9}, {{13.6, 6.6, 2.4}, 1.0}, {{16, 5.4, 2.6}, 1.1}, {{18.4, 6.6, 2.4}, 1.0}, {{19.4, 9.6, 2}, 0.9}}, carved(kLight));
    to.plate(softened({{13.4, 17.2}, {16.8, 12}, {21.4, 7.4}, {23, 7}, {22.8, 10.4}, {20.6, 15.6}, {15.8, 17}}, 1), {18.6, 12.4}, 3.8, 4.8, 0.4, carved(kPale));
    to.rod({{{10.8, 19.6, 4}, 0.35}, {{14.4, 16.2, 4.9}, 0.4}, {{22.4, 7.6, 5}, 0.3}}, carved(kLight));
}

void add_bombs(Modeller& to) {
    add_boards(to);
    constexpr struct { double x, y, z, size; } kBalls[] = {{10.4, 16, 2, 4.1}, {18.2, 15.8, 2.6, 5}};
    for (const auto& one : kBalls) {
        to.ball({one.x, one.y, one.z}, {one.size, one.size, one.size * 0.75}, carved(kDeep));
        to.ball({one.x - one.size * 0.2, one.y - one.size * 0.25, one.z + one.size * 0.45}, {one.size * 0.55, one.size * 0.5, one.size * 0.36}, carved(kMiddle));
        to.block({one.x - 1.3, one.y - one.size - 0.8, one.z - 0.6}, {one.x + 1.3, one.y - one.size + 1, one.z + 1.6}, 0.5, carved(kLight));
        to.ball({one.x - one.size * 0.38, one.y - one.size * 0.42, one.z + one.size * 0.74}, {0.8, 0.9, 0.4}, carved(kPale));
    }
    to.rod({{{10.4, 11.4, 2.8}, 0.4}, {{11.4, 10, 3.2}, 0.42}, {{13, 11.4, 3}, 0.4}}, carved(kPale));
    to.rod({{{18.2, 10, 3.2}, 0.42}, {{17, 7.6, 3.4}, 0.42}, {{18.4, 6.2, 3.4}, 0.45}, {{20.2, 7.4, 3.4}, 0.42}, {{21.6, 7.4, 3.2}, 0.4}}, carved(kPale));
}

// A pendant on its chain, and a brooch like a sword with wings
void add_jewels(Modeller& to) {
    add_boards(to);
    std::vector<Modeller::Knot> chain;
    for (int i = 0; i <= 14; i++) {
        const double angle = kPi * (1.0 + i / 14.0);
        chain.push_back({{11 - std::cos(angle) * 5.4, 11.6 + std::sin(angle) * 3.4, 2.4}, 0.6});
    }
    to.rod(chain, carved(kMiddle));
    to.rod({{{5.6, 11.6, 2.4}, 0.6}, {{8.6, 14.4, 2.6}, 0.5}}, carved(kLight));
    to.rod({{{16.4, 11.6, 2.4}, 0.6}, {{13.4, 14.4, 2.6}, 0.5}}, carved(kLight));
    to.plate(oval({11, 17.4}, 4.2, 3.9, 18), {11, 17.4}, 1.4, 3, 0.7, carved(kLight));
    to.ball({11.4, 17.4, 2.8}, {2.7, 2.5, 1.5}, carved(kMiddle));
    to.ball({9.6, 16.6, 3.6}, {1.2, 1.6, 0.8}, carved(kPale));
    to.rod({{{23, 7.4, 2.4}, 0.8}, {{23, 9.6, 2.9}, 1.35}, {{23, 12.6, 2.8}, 0.8}, {{23, 20.4, 2.8}, 0.85}}, carved(kLight));
    for (const double side : {-1.0, 1.0}) to.rod({{{23 + side * 4, 11, 2.6}, 0.45}, {{23 + side * 3, 13, 2.8}, 0.7}, {{23 + side * 0.6, 13.8, 3}, 0.9}}, carved(kPale));
    to.ball({23, 13.8, 3.6}, {1.2, 1.2, 0.8}, carved(kPale));
    to.rod({{{21.4, 20.4, 2.8}, 0.7}, {{24.6, 20.4, 2.8}, 0.7}}, carved(kPale));
}

void add_gem(Modeller& to) {
    const Paint red = painted(Box::kRed, Matter::kGlass, 1.1);
    const Outline board = rounded(1.2, 7.8, 30.8, 22, 3);
    to.plate(board, {16, 15}, 0, 1.4, 0.7, carved(kGroove, 1.2));
    to.cord(board, 1.5, 1.05, carved(kLight));
    for (const double x : {10.0, 22.0}) {
        for (const double y : {7.8, 22.0}) to.ball({x, y, 1.6}, {1.9, 1.2, 1.4}, carved(kMiddle));
    }
    // Leaves on both sides
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double at) { return 16 + side * at; };
        to.rod({{{x(7.4), 11.8, 1.8}, 0.55}, {{x(9.4), 10.6, 2.2}, 0.8}, {{x(12), 12.2, 2.3}, 0.9}, {{x(12.4), 15, 2.2}, 0.9}, {{x(11.6), 18.4, 1.9}, 0.6}}, carved(kPale));
        for (int i = 0; i < 3; i++) {
            const double y = 13.4 + i * 2.3;
            to.rod({{{x(12), y - 0.4, 2.2}, 0.7}, {{x(9.6 - i * 0.2), y, 2.4}, 0.6}, {{x(7.4), y + 0.5, 1.9}, 0.35}}, carved(kLight));
        }
    }
    for (int i = 0; i < 6; i++) {
        const double angle = kPi * (0.04 + 0.184 * i);
        to.ball({16 - std::cos(angle) * 6, 15.6 - std::sin(angle) * 5.6, 1.6}, {0.55, 0.75, 0.6}, carved(kLight));
    }
    to.cord(oval({16, 16.2}, 3.9, 3.8, 18), 2.0, 0.8, carved(kLight));
    to.ball({16, 16.2, 1.8}, {3.5, 3.4, 2.4}, red);
    to.ball({15.6, 15.2, 3.9}, {0.9, 0.9, 0.4}, carved(kLight));
}

using Sign = void (*)(Modeller& to);
constexpr Sign kSigns[kStoreSigns] = {add_food, add_weapons, add_chest, add_potion, add_pub, add_arcade, add_book, add_bombs, add_jewels, add_gem};

}  // namespace

void add_store_sign(Modeller& to, int frame) { kSigns[std::clamp(frame, 0, kStoreSigns - 1)](to); }

void add_store_sign_on(const Modeller& roof, int frame) {
    constexpr double kBack = 0.88, kHigh = 24, kOver = 0.8;
    Modeller board = roof.leaning({0, -kHigh * std::sin(kBack), kHigh * std::cos(kBack) + kOver}, kBack);
    for (const double x : {7.0, 23.0}) board.rod({{{x, 14, -4}, 0.7}, {{x, 14, 0.4}, 0.7}}, metal(Box::kSoot));
    add_store_sign(board, frame);
}

// Of upright boards with a heart cut into them, or that of the jeweller in gold and iron
void add_house_door(Modeller& to, int frame) {
    constexpr double kHigh = 19.6, kBehind = 2.0, kPlanks = 17;  // up to the rim of the roof, which throws a dark shade onto its upper end
    Modeller leaf = to.upright({0, -kBehind, 0});
    const bool golden = frame == 1;
    leaf.block({0, -kHigh, -2}, {16, -0.4, -0.5}, 0.2, wood(Box::kBark, 0.6));
    constexpr double kEnds[] = {0.7, 3.0, 5.7, 10.3, 13.0, 15.3};
    for (int i = 0; i < 5; i++) {
        const double light = 0.96 + 0.08 * chance(i, frame, 221), low = i == 0 || i == 4 ? 1.5 : 0;
        leaf.block({kEnds[i] + 0.12, -kPlanks + low, -1}, {kEnds[i + 1] - 0.12, -0.6, i % 2 ? 0.15 : 0}, 0.45,
                   golden ? painted(i % 2 ? Box::kGold : Box::kDullGold, Matter::kVarnish, light) : painted(Box::kDarkRope, Matter::kWood, i % 2 ? 0.80 * light : light, 0.9, kGrownUp));
    }
    const Paint iron = metal(golden ? Box::kIron : Box::kSoot);
    if (golden) {
        for (const double y : {-4.4, -15.6}) leaf.block({0.4, y - 1.1, -0.4}, {15.6, y + 1.1, 0.8}, 0.4, iron);
    }
    // What is cut out of it, with the light on its lower edge
    const auto heart = [](double down) {
        return softened({{8, -10.4 + down}, {4.6, -14 + down}, {4.6, -16.6 + down}, {6.4, -17.6 + down}, {8, -16 + down}, {9.6, -17.6 + down}, {11.4, -16.6 + down}, {11.4, -14 + down}}, 1);
    };
    leaf.plate(heart(2.6), {8, -11.7}, 0, 0.35, 0.1, golden ? painted(Box::kGold, Matter::kGold) : wood(Box::kCream, 0.95));
    leaf.plate(heart(1.5), {8, -12.7}, 0, 0.5, 0.1, painted(Box::kHollow, Matter::kWood, 0.6, 1));
    leaf.plate(rounded(10.6, -8.6, 14, -3.4, 0.6), {12.3, -6}, 0, 0.9, 0.3, iron);
    leaf.ball({12.3, -5.4, 1.1}, {1.0, 1.0, 0.7}, painted(Box::kGold, Matter::kGold));
}

void add_village_thing(ThingShape shape, int frame, bool fine, ShapeFaces& to) {
    Modeller maker(space_on_floor(0, 0, 0, 0, 0), fine, to.seen);
    if (shape == ThingShape::kStoreSign) add_store_sign_on(maker, frame);
    if (shape == ThingShape::kHouseDoor) add_house_door(maker, frame);
}

}  // namespace beyond
