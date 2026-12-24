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
// Paint on wood that has seen many summers
Paint paint(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kVarnish, light, 0.8); }
Paint metal(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light, 0.8); }

// Three boards one below the other, on which the ware lies
void add_boards(Modeller& to, double top = 6.6, double left = 0.8, double right = 31.2) {
    constexpr struct {
        double in, high;
        PaintBox::Colour colour;
        double light;
    } kBoards[] = {{1.2, 3.7, Box::kBrown, 0.92}, {0, 3.8, Box::kTan, 0.74}, {2.4, 3.3, Box::kBrown, 0.82}};
    double y = top;
    for (const auto& board : kBoards) {
        const Outline outline = rounded(left + board.in, y, right - board.in, y + board.high, 1.3);
        to.plate(outline, {16, y + board.high / 2}, 0, 1.7, 0.6, wood(board.colour, board.light));
        if (to.is_fine()) {
            for (const double x : {left + board.in + 2, right - board.in - 2}) to.ball({x, y + board.high / 2, 1.7}, {0.5, 0.5, 0.35}, metal(Box::kSoot));
        }
        y += board.high + 0.25;
    }
}

void add_food(Modeller& to) {
    add_boards(to);
    const Paint red = paint(Box::kRed), silver = paint(Box::kPaleIron), blue = paint(Box::kSlate), pale = paint(Box::kCream);
    to.ball({6.1, 13.2, 2}, {3.5, 4.5, 2.6}, red);
    to.ball({9.5, 13.2, 2}, {3.5, 4.5, 2.6}, red);
    to.rod({{{7.8, 10, 2.6}, 0.55}, {{8, 7.6, 2.9}, 0.5}, {{8.8, 6, 2.8}, 0.4}}, wood(Box::kBark));
    to.plate({{8.4, 7.8}, {10.6, 5.8}, {13, 6}, {11.4, 8}}, {10.8, 7}, 2.2, 3, 0.4, paint(Box::kGreen));
    to.plate(softened({{17.6, 12}, {14.4, 7.6}, {16, 11.6}, {14.6, 16}}, 1), {16.2, 11.8}, 1.6, 3, 0.4, blue);
    to.ball({22.2, 11.6, 1.8}, {6.2, 3.7, 2.4}, silver);
    to.rod({{{18.8, 9, 3}, 0.9}, {{22, 7.6, 3}, 1.1}, {{25.4, 9.4, 3}, 0.6}}, blue);
    to.rod({{{21, 15, 2.6}, 0.8}, {{23, 16.2, 2.6}, 0.5}}, blue);
    to.ball({26, 10.8, 3.4}, {0.75, 0.75, 0.6}, paint(Box::kSoot));
    to.rod({{{24.2, 9.4, 3.6}, 0.25}, {{23.6, 11.6, 4}, 0.3}, {{24.2, 13.6, 3.6}, 0.25}}, pale);
}

void add_weapons(Modeller& to) {
    add_boards(to);
    const Paint steel = metal(Box::kPaleIron), gold = painted(Box::kGold, Matter::kGold, 0.9), blue = paint(Box::kSlate);
    to.plate({{9, 16}, {9, 3.4}, {10.5, 0.8}, {12, 3.4}, {12, 16}}, {10.5, 9}, 1.8, 3.2, 0.7, steel);
    to.rod({{{10.5, 3, 3.2}, 0.3}, {{10.5, 15, 3.2}, 0.3}}, metal(Box::kIron));
    to.rod({{{7.2, 16.4, 2.6}, 0.9}, {{10.5, 16, 2.9}, 1}, {{13.8, 16.4, 2.6}, 0.9}}, gold);
    to.rod({{{10.5, 17, 2.6}, 0.8}, {{10.5, 21, 2.6}, 0.8}}, wood(Box::kDark));
    to.ball({10.5, 21.8, 2.6}, {1.3, 1.3, 1.2}, gold);
    const Outline shield = softened({{15.8, 6.4}, {21, 7.4}, {26.2, 6.4}, {26, 13.4}, {23.4, 17}, {21, 18.4}, {18.6, 17}, {16, 13.4}}, 1);
    to.plate(shield, {21, 12}, 1.6, 3.2, 0.8, steel, 0.6);
    Outline inner;
    for (const Dot& dot : shield) inner.push_back({21 + (dot.x - 21) * 0.74, 12 + (dot.y - 12) * 0.76});
    to.plate(inner, {21, 12}, 3, 3.7, 0.3, blue, 0.6);
    to.rod({{{17.8, 15.2, 4}, 0.75}, {{21, 11.8, 4.5}, 0.8}, {{24.2, 8.4, 4}, 0.75}}, gold);
}

void add_chest(Modeller& to) {
    add_boards(to);
    const Paint gold = painted(Box::kGold, Matter::kGold, 0.9);
    to.block({8.6, 12, 1}, {23.4, 20.4, 4.2}, 0.7, wood(Box::kBrown));
    for (int i = 0; i < 4; i++) to.block({8.4 + i * 3.8, 4.6, 1}, {12 + i * 3.8, 12, 4.8}, 1.3, i % 2 ? paint(Box::kDarkRed) : wood(Box::kTan));
    to.block({8.1, 11.2, 1.4}, {23.9, 12.8, 5.1}, 0.5, gold);
    for (const double x : {8.2, 22.4}) to.block({x, 12.4, 1.4}, {x + 1.5, 20.6, 4.8}, 0.4, gold);
    to.block({8.2, 19.4, 1.4}, {23.8, 20.8, 4.8}, 0.4, gold);
    to.plate(rounded(13.6, 10.8, 18.4, 15.6, 1.1), {16, 13.2}, 4.6, 5.8, 0.5, gold);
    to.ball({16, 13.2, 5.8}, {0.8, 1.1, 0.3}, paint(Box::kSoot));
}

void add_potion(Modeller& to) {
    add_boards(to);
    const Paint glass = painted(Box::kPaleIron, Matter::kGlass, 0.95), red = painted(Box::kRed, Matter::kGlass, 1.1);
    to.ball({16.4, 14.6, 2.4}, {5.9, 5.7, 3.2}, glass);
    to.ball({16.4, 15.4, 3}, {4.8, 4.4, 3.2}, red);
    to.cord(oval({16.4, 14.6}, 5.6, 5.4, 18), 3, 0.55, glass);
    to.block({14.6, 5.8, 1.4}, {18.2, 10, 4}, 1, glass);
    to.block({13.8, 6.4, 1.4}, {19, 7.6, 4.4}, 0.5, glass);
    to.block({14.9, 3.4, 1.8}, {17.9, 6.4, 3.8}, 0.8, wood(Box::kStraw));
    to.ball({14, 12.6, 5.4}, {1, 1.5, 0.5}, paint(Box::kPaleStone));
    to.ball({18.4, 16.6, 5.7}, {0.7, 0.7, 0.4}, paint(Box::kPink));
}

// Letters of rods. Each is 5 high and begins at 0.
void add_letter(Modeller& to, char letter, double x, double y, double z, const Paint& ink) {
    const auto line = [&](std::initializer_list<Dot> dots) {
        std::vector<Modeller::Knot> knots;
        for (const Dot& dot : dots) knots.push_back({{x + dot.x, y + dot.y, z}, 0.52});
        to.rod(knots, ink);
    };
    if (letter == 'U') {
        line({{0, 0}, {0, 3.8}, {0.7, 4.8}, {1.9, 4.8}, {2.6, 3.8}, {2.6, 0}});
        return;
    }
    line({{0, 5}, {0, 0}});
    line({{0, 0}, {1.7, 0}, {2.6, 0.8}, {2.4, 2}, {1.5, 2.5}, {0, 2.5}});
    if (letter == 'B') line({{1.5, 2.5}, {2.6, 3.1}, {2.7, 4.2}, {1.8, 5}, {0, 5}});
}

void add_pub(Modeller& to) {
    const Outline board = {{1, 11.6}, {1.4, 10.4}, {5, 5}, {6, 4.6}, {26, 4.6}, {27, 5}, {30.6, 10.4}, {31, 11.6}, {29.6, 17.8}, {28.8, 18.6}, {3.2, 18.6}, {2.4, 17.8}};
    to.plate(board, {16, 12}, 0, 1.9, 0.7, wood(Box::kDark));
    to.cord(board, 1.8, 1.15, wood(Box::kTan));
    const Paint ink = painted(Box::kGold, Matter::kGold);
    add_letter(to, 'P', 10.2, 9.2, 2.3, ink);
    add_letter(to, 'U', 14.8, 9.2, 2.3, ink);
    add_letter(to, 'B', 19.4, 9.2, 2.3, ink);
    for (const double x : {6.4, 25.6}) to.ball({x, 12, 2}, {1, 1, 0.8}, ink);
    for (const double x : {5.0, 24.0}) to.block({x, 18.2, 0}, {x + 3, 20.4, 1.8}, 0.6, wood(Box::kBark));
}

void add_arcade(Modeller& to) {
    add_boards(to, 7);
    const Paint case_of = paint(Box::kSlate, 0.95), dark = paint(Box::kDarkSlate);
    to.block({8.6, 0.8, 1}, {23.4, 21.6, 4}, 0.8, case_of);
    to.block({9.2, 1.4, 3.6}, {22.8, 4.2, 4.9}, 0.5, paint(Box::kDullGold));
    to.block({9.6, 4.8, 3.4}, {22.4, 11.8, 4.5}, 0.4, dark);
    to.block({10.8, 5.6, 4.2}, {21.2, 10.9, 4.7}, 0.3, painted(Box::kTeal, Matter::kGlass, 1.1));
    to.block({9.4, 13, 3.6}, {22.6, 17.2, 5.2}, 0.5, dark);
    to.rod({{{12, 15.4, 5}, 0.45}, {{11.8, 13.4, 6.2}, 0.45}}, metal(Box::kSoot));
    to.ball({11.8, 13, 6.4}, {1, 1, 1}, paint(Box::kRed));
    for (int i = 0; i < 4; i++) to.ball({17.4 + i % 2 * 2.8, 14.1 + i / 2 * 1.9, 5.3}, {0.7, 0.7, 0.4}, paint(i % 3 ? Box::kGold : Box::kRed));
    to.block({9.4, 18.6, 3.6}, {22.6, 20.8, 4.6}, 0.4, paint(Box::kDarkRed));
    // It is the only one that shines: tubes of glass on its boards and around the machine
    const Paint pink = painted(Box::kNeonPink, Matter::kFire, 1, 1), teal = painted(Box::kNeonTeal, Matter::kFire, 1, 1);
    for (const double y : {8.8, 12.9, 16.8}) {
        const double in = y < 10 || y > 16 ? 4.4 : 3.2;
        to.rod({{{in, y, 2.5}, 0.5}, {{8, y, 2.5}, 0.5}}, pink);
        to.rod({{{24, y, 2.5}, 0.5}, {{32 - in, y, 2.5}, 0.5}}, teal);
    }
    to.cord(rounded(8, 0.2, 24, 22.2, 1.2), 3.4, 0.5, pink);
}

void add_book(Modeller& to) {
    const Paint leather = paint(Box::kDarkRed), page = paint(Box::kCream), ink = paint(Box::kBark), quill = paint(Box::kPaleStone);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double at) { return 16 + side * at; };
        to.block({std::min(x(0.6), x(15.2)), 5.4, 0}, {std::max(x(0.6), x(15.2)), 21, 1.4}, 0.8, leather);
        // Pages bend down to the fold.
        to.surface(to.is_fine() ? 6 : 2, 1, page, [&](double across, double below) {
            const double at = side > 0 ? across : 1 - across, high = 1.4 + 1.9 * std::sin(std::min(at * 1.5, 1.0) * kPi / 2) * (1 - 0.25 * at);
            return Vector{x(0.4 + at * 13.6), 6 + 13.6 * below, high};
        });
        if (!to.is_fine()) continue;
        for (int line = 0; line < 4; line++) {
            const double y = 9 + line * 2.5;
            to.rod({{{x(4.2), y, 3.2}, 0.28}, {{x(7.6 + line % 2), y, 3.15}, 0.28}}, ink);
            to.rod({{{x(9.4 + line % 2), y, 3.05}, 0.28}, {{x(12.4), y, 2.9}, 0.28}}, ink);
        }
    }
    to.rod({{{13.4, 5.8, 1.8}, 0.7}, {{16, 2.6, 2.2}, 0.8}, {{18.6, 5.8, 1.8}, 0.7}}, paint(Box::kGold));
    to.plate(softened({{12.8, 15.6}, {17.2, 9}, {22, 3.4}, {23.6, 3}, {23, 5.6}, {19.6, 12.4}, {15, 15.4}}, 1), {18.6, 9.6}, 4, 4.8, 0.4, quill);
    to.rod({{{10.4, 18, 4}, 0.3}, {{14.6, 13.8, 5}, 0.38}, {{22.8, 3.6, 5}, 0.3}}, wood(Box::kStraw));
}

void add_bombs(Modeller& to) {
    add_boards(to);
    const Paint iron = metal(Box::kDarkSlate, 1.1), brass = painted(Box::kGold, Matter::kGold, 0.85);
    constexpr struct {
        double x, y, z, size;
    } kBalls[] = {{16.2, 8.4, 1.6, 3.4}, {11.6, 13, 2.2, 3.9}, {18, 14, 3, 4.3}};
    for (const auto& one : kBalls) {
        to.ball({one.x, one.y, one.z}, {one.size, one.size, one.size * 0.8}, iron);
        to.block({one.x - 1.1, one.y - one.size - 0.7, one.z - 0.6}, {one.x + 1.1, one.y - one.size + 1, one.z + 1.4}, 0.5, brass);
        to.ball({one.x - 1.4, one.y - 1.5, one.z + one.size * 0.66}, {0.8, 0.9, 0.4}, metal(Box::kPaleIron));
    }
    to.rod({{{16.2, 4.8, 2}, 0.35}, {{17, 2.6, 2.6}, 0.35}, {{19, 2, 2.6}, 0.35}, {{20.8, 3.4, 2.4}, 0.35}}, wood(Box::kStraw));
    to.ball({21.2, 3.6, 2.4}, {0.9, 0.9, 0.9}, painted(Box::kGold, Matter::kFire));
}

void add_jewels(Modeller& to) {
    add_boards(to);
    const Paint gold = painted(Box::kGold, Matter::kGold), gem = painted(Box::kTeal, Matter::kGlass, 1.1), red = painted(Box::kRed, Matter::kGlass, 1.1);
    std::vector<Modeller::Knot> chain;
    for (int i = 0; i <= 14; i++) {
        const double angle = kPi * (1.0 + i / 14.0);
        chain.push_back({{10.4 - std::cos(angle) * 5.2, 7 - std::sin(angle) * 5.4, 2.4}, 0.55});
    }
    to.rod(chain, gold);
    to.plate(oval({10.4, 15.6}, 4.1, 4.1, 18), {10.4, 15.6}, 1.6, 3.2, 0.7, gold);
    to.ball({10.4, 15.6, 3.2}, {2.7, 2.7, 1.5}, gem);
    to.rod({{{23.2, 3.6, 2.4}, 0.4}, {{23.2, 8, 2.8}, 0.95}, {{23.2, 18.4, 2.8}, 0.8}}, gold);
    to.rod({{{19.8, 6.8, 2.6}, 0.5}, {{20.6, 9.2, 2.8}, 0.7}, {{23.2, 10, 3}, 0.9}, {{25.8, 9.2, 2.8}, 0.7}, {{26.6, 6.8, 2.6}, 0.5}}, gold);
    to.ball({23.2, 10, 3.6}, {1.5, 1.5, 1}, red);
    to.ball({23.2, 18.8, 2.8}, {1.3, 1.1, 1.2}, gold);
}

void add_gem(Modeller& to) {
    const Paint gold = painted(Box::kDullGold, Matter::kGold), red = painted(Box::kRed, Matter::kGlass, 1.2);
    const Outline board = rounded(0.9, 4.6, 31.1, 19.4, 3);
    to.plate(board, {16, 12}, 0, 1.8, 0.7, wood(Box::kDark));
    to.cord(board, 1.8, 1.2, wood(Box::kTan));
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double at) { return 16 + side * at; };
        for (int i = 0; i < 3; i++) {
            const double y = 8.4 + i * 2.7;
            to.rod({{{x(12.6), y - 1, 2}, 0.75}, {{x(9.6 - i * 0.3), y, 2.6}, 0.8}, {{x(6.6), y + 1.4, 2.2}, 0.4}}, gold);
        }
    }
    for (int i = 0; i < 5; i++) {
        const double angle = kPi * (0.14 + 0.18 * i);
        to.rod({{{16 - std::cos(angle) * 5, 14 - std::sin(angle) * 5, 2.2}, 0.4}, {{16 - std::cos(angle) * 7, 14 - std::sin(angle) * 7, 2}, 0.3}}, gold);
    }
    to.cord(oval({16, 14}, 3.9, 3.9, 18), 2.2, 0.8, gold);
    to.ball({16, 14, 2.2}, {3.5, 3.5, 2.6}, red);
}

using Sign = void (*)(Modeller& to);
constexpr Sign kSigns[kStoreSigns] = {add_food, add_weapons, add_chest, add_potion, add_pub, add_arcade, add_book, add_bombs, add_jewels, add_gem};

}  // namespace

void add_store_sign(Modeller& to, int frame) { kSigns[std::clamp(frame, 0, kStoreSigns - 1)](to); }

void add_store_sign_on(const Modeller& roof, int frame) {
    constexpr double kBack = 0.88, kHigh = 24, kOver = 0.8;
    Modeller board = roof.leaning({0, -kHigh * std::sin(kBack), kHigh * std::cos(kBack) + kOver}, kBack);
    for (const double x : {7.0, 23.0}) board.rod({{{x, 9, -4}, 0.7}, {{x, 9, 0.4}, 0.7}}, metal(Box::kSoot));
    add_store_sign(board, frame);
}

// Of boards with a heart cut into them, or that of the jeweller in gold and iron
void add_house_door(Modeller& to, int frame) {
    constexpr double kHigh = 20.4, kBehind = 3.2;
    Modeller leaf = to.upright({0, -kBehind, 0});
    const bool golden = frame == 1;
    for (int i = 0; i < 4; i++) {
        const double left = 0.3 + i * 3.85, light = 0.86 + 0.14 * chance(i, frame, 221);
        leaf.block({left, -kHigh, -1.6}, {left + 3.75, -0.6, 0.1 * (i % 2)}, 0.45, golden ? painted(i % 2 ? Box::kGold : Box::kDullGold, Matter::kVarnish, light) : painted(i % 2 ? Box::kBrown : Box::kTan, Matter::kWood, light * 0.86, 0.8, kGrownUp));
    }
    const Paint iron = metal(golden ? Box::kIron : Box::kSoot), band = golden ? iron : wood(Box::kBark);
    for (const double y : {-4.4, -16.8}) leaf.block({0.4, y - 1.1, -0.4}, {15.6, y + 1.1, 0.8}, 0.4, band);
    // What is cut out of it
    leaf.plate(softened({{8, -8.6}, {5, -11.4}, {5, -13.4}, {6.6, -14.2}, {8, -13}, {9.4, -14.2}, {11, -13.4}, {11, -11.4}}, 1), {8, -11.8}, 0, 0.45, 0.1, painted(Box::kHollow, Matter::kWood, 0.8, 1));
    leaf.plate(rounded(10.6, -9.4, 13.8, -5.4, 0.8), {12.2, -7.4}, 0, 1.3, 0.4, iron);
    leaf.ball({12.2, -8, 1.6}, {0.8, 0.8, 0.8}, painted(Box::kGold, Matter::kGold, 0.9));
}

void add_village_thing(ThingShape shape, int frame, bool fine, ShapeFaces& to) {
    Modeller maker(space_on_floor(0, 0, 0, 0, 0), fine, to.seen);
    if (shape == ThingShape::kStoreSign) add_store_sign_on(maker, frame);
    if (shape == ThingShape::kHouseDoor) add_house_door(maker, frame);
}

}  // namespace beyond
