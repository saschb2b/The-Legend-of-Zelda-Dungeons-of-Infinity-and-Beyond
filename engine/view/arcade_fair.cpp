#include "view/arcade_fair.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/arcade_joinery.h"
#include "view/all_around.h"
#include "view/arcade_scenes.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Joinery::Paint;
using Picture = Joinery::Picture;
constexpr Matter::Kind kGlaze = Matter::kGlaze, kFire = Matter::kFire, kGold = Matter::kGold, kWood = Matter::kVarnish, kPainted = Matter::kClay;
constexpr double kPi = 3.14159265358979323846;

double mix(double a, double b, double part) { return a + (b - a) * part; }

// The colour of one pixel of the flat picture
Paint pixel(double column, double row, Matter::Kind matter = kGlaze, double light = 1, double foot = 0.75) { return {column, row, matter, light, foot, 0}; }
Paint brass() { return painted(PaintBox::kGold, kGold); }
Paint black() { return painted(PaintBox::kSoot, kGlaze, 0.5); }

// --- The tower -------------------------------------------------------------------------------------------------------
// Its picture is a tray (arcade_fair.py): the sign in its upper left corner, beside that every lamp, below them the four fields one over the other, and
// at their right the paints of the figures and those of the wood.

enum Wood { kRed, kBrass, kTurquoise, kLeather, kCream, kBrown };
Paint wood(Wood what, int shade, Matter::Kind matter = kGlaze, double light = 1, double foot = 0.75) {  // from 0, dark, to 5
    return pixel(24 + what % 2 * 12 + 2 * shade, 18 + what / 2 * 2, matter, light, foot);
}
constexpr int kFields = 4, kLamps = 5;
constexpr double kLowest = 20.4, kFieldHigh = 14, kFace = -15.9;  // where the lowest field begins, how high each is, and the board on which they are

// A half of one of these fields, with places of its own: x from its left edge, y from its upper one, and z to whoever stands before it
constexpr double kHalfWide = 11.4;
struct Half {
    Modeller board;
    int field;
    // The paints of a field are in the order of PAINTS in that script. The last one is that of the ground.
    Paint of(int paint) const { return pixel(24 + 2 * paint, 8 + 2 * field, kPainted); }

    void cut(const Outline& outline, const Dot& middle, double from, double to, int paint, double bulge = 0) { board.plate(outline, middle, from, to, 0.45, of(paint), bulge); }
    void round(const Dot& middle, double wide, double high, double from, double to, int paint, double bulge = 0.6) {
        cut(oval(middle, wide, high, board.is_fine() ? 14 : 8), middle, from, to, paint, bulge);
    }
    void dot(double x, double y, double z, double radius, int paint, double high = 0.5) { Joinery::dome(board, x, y, z, radius, high, of(paint), 6); }
    void bar(double left, double top, double right, double bottom, double from, double to, int paint) { Joinery::bar(board, {left, top, right, bottom}, from, to, of(paint)); }
};

void add_chicken(Half to) {
    enum { kWhite, kGrey, kComb, kBeak, kEye };
    for (const double x : {3.2, 4.9}) to.bar(x, 10.8, x + 0.8, 12.8, 0, 0.9, kBeak);
    to.cut({{0.3, 4.0}, {1.8, 4.6}, {2.8, 6.4}, {3.6, 8}, {2.4, 10.2}, {0.9, 8.6}}, {2, 7.4}, 0, 1, kWhite);
    to.round({4, 8.7}, 3.5, 3, 0.1, 1.5, kWhite, 0.9);
    to.round({5.8, 5.2}, 2.1, 2.7, 0.3, 1.9, kWhite, 0.7);
    for (const double x : {4.7, 5.8, 6.8}) to.dot(x, 2.4 + 0.5 * std::fabs(x - 5.8), 0.9, 0.85, kComb, 0.9);
    to.cut({{7.4, 4.3}, {9.8, 5.5}, {7.4, 6.3}}, {8.1, 5.4}, 0.7, 1.7, kBeak);
    to.dot(7.1, 7.1, 1.4, 0.75, kComb, 0.8);
    to.dot(6.6, 4.5, 2.2, 0.5, kEye, 0.3);
    to.round({3.3, 9}, 2.1, 1.4, 1.8, 2.8, kGrey, 0.3);
}

void add_egg(Half to) {
    enum { kWhite, kGrey, kComb, kBeak, kEye, kShade, kNest };
    to.bar(1.2, 10.2, 10, 12.4, 0, 1.6, kNest);
    to.cut(softened({{5.6, 2}, {7.6, 4}, {8.6, 7}, {8, 10}, {5.6, 11.4}, {3.2, 10}, {2.6, 7}, {3.6, 4}}), {5.6, 7.2}, 0.2, 1.6, kWhite, 1.7);
    Modeller& board = to.board;
    for (int i = 0; i < 5; i++) {
        const double x = 0.8 + i * 1.9, up = i % 2 ? 0.6 : -0.5;
        board.rod({{{x, 11.2 - up, 2}, 0.42}, {{x + 1.4, 11.3 + up, 2.5}, 0.42}, {{x + 2.6, 11.2 - up, 1.9}, 0.42}}, to.of(kNest));
    }
}

void add_soldier(Half to) {
    enum { kBlue, kPale, kDark, kYellow, kSkin, kEye };
    to.cut({{0.3, 13}, {0.5, 11.4}, {2, 10.2}, {5.4, 9.8}, {8.8, 10.2}, {10.3, 11.4}, {10.5, 13}}, {5.4, 12}, 0, 1.3, kBlue, 0.7);
    to.cut({{3.6, 10}, {7.2, 10}, {5.4, 12.8}}, {5.4, 10.9}, 1.1, 2, kYellow);
    to.bar(2.2, 6.6, 8.6, 10.2, 0.2, 1.9, kSkin);
    to.cut({{1.7, 6.6}, {1.8, 4.4}, {3.2, 2.5}, {5.4, 1.8}, {7.6, 2.5}, {9, 4.4}, {9.1, 6.6}}, {5.4, 5}, 0.2, 2, kBlue, 0.9);
    to.cut({{3, 5.6}, {3.2, 4.2}, {4.6, 3.1}, {4.4, 5.6}}, {3.8, 4.7}, 2.2, 2.9, kPale);
    to.bar(1.4, 6, 9.4, 7.2, 2.3, 3.2, kYellow);
    to.dot(5.4, 1.6, 0.9, 0.95, kYellow, 1.1);
    for (const double x : {4.0, 6.9}) to.bar(x - 0.45, 7.9, x + 0.45, 9, 1.6, 2.2, kEye);
}

void add_flag(Half to) {
    enum { kBlue, kPale, kDark, kYellow, kSkin, kEye, kFlag, kLight, kPole };
    to.bar(1, 11.6, 4.4, 12.8, 0, 1.4, kPole);
    to.board.rod({{{2.7, 12, 0.9}, 0.5}, {{2.7, 1.6, 0.9}, 0.5}}, to.of(kPole));
    to.dot(2.7, 1.6, 0.9, 0.9, kYellow, 1);
    // Its cloth lies in two waves
    const auto cloth = [](double across, double below) {
        const double x = 3.1 + across * 7.4;
        return Vector{x, 2.4 + below * 6 + 0.5 * std::sin(across * 6), 1.5 + 0.8 * std::sin(across * 6 + 0.8) * across + 0.3};
    };
    to.board.surface(6, 1, to.of(kFlag), cloth);
    to.board.surface(3, 1, to.of(kLight), [&](double across, double below) { return cloth(0.06 + across * 0.3, 0.14 + below * 0.2) + Vector{0, 0, 0.12}; });
    to.dot(6.6, 5.6, 2, 1.2, kYellow, 0.6);
}

void add_knight(Half to) {
    enum { kSteel, kPale, kDark, kPlume, kSlit };
    to.cut({{0.2, 13}, {0.6, 11.4}, {2.4, 10}, {5.2, 9.8}, {8.6, 10.2}, {10.2, 11.6}, {10.6, 13}}, {5.4, 11.8}, 0, 1.3, kSteel, 0.7);
    to.board.rod({{{8, 7, 0.7}, 0.6}, {{8.8, 4, 0.9}, 1}, {{7.4, 1.8, 1}, 1.35}, {{4.6, 1.7, 1}, 1}, {{3.2, 2.6, 0.9}, 0.5}}, to.of(kPlume));
    to.cut({{1.2, 9.4}, {1, 6}, {2.2, 3.8}, {4.4, 2.8}, {6.6, 3.6}, {7.8, 5.8}, {7.6, 8.8}, {6.2, 10.6}, {3.4, 11}}, {4.4, 7}, 0.2, 1.9, kSteel, 1.2);
    to.cut({{2.2, 5.4}, {2.8, 4.2}, {4.2, 3.6}, {4, 5.2}}, {3.2, 4.7}, 2.4, 3, kPale);
    to.bar(2.9, 7.2, 3.9, 10.2, 2.4, 3.2, kSlit);
    to.bar(1.1, 6, 6.2, 7.3, 2.6, 3.4, kSlit);
}

void add_shield(Half to) {
    enum { kSteel, kPale, kDark, kRedPart, kSlit, kYellowPart };
    to.cut({{1, 2.2}, {3.4, 1.8}, {5.5, 2.6}, {7.6, 1.8}, {10, 2.2}, {10.2, 7}, {8.6, 10.4}, {5.5, 12.8}, {2.4, 10.4}, {0.8, 7}}, {5.5, 6.6}, 0, 1.2, kSteel, 0.5);
    to.cut({{1.9, 3.1}, {3.6, 2.8}, {5.1, 3.4}, {5.1, 6.6}, {1.8, 6.6}}, {3.5, 4.8}, 1.2, 2.2, kRedPart, 0.2);
    to.cut({{5.9, 3.4}, {7.4, 2.8}, {9.1, 3.1}, {9.2, 6.6}, {5.9, 6.6}}, {7.5, 4.8}, 1.2, 2.2, kYellowPart, 0.2);
    to.cut({{1.8, 7.4}, {5.1, 7.4}, {5.1, 11.4}, {3.2, 9.9}}, {3.9, 8.7}, 1.2, 2.2, kYellowPart, 0.2);
    to.cut({{5.9, 7.4}, {9.2, 7.4}, {7.8, 9.9}, {5.9, 11.4}}, {7.1, 8.7}, 1.2, 2.2, kRedPart, 0.2);
    to.dot(5.5, 7, 1.6, 1.1, kPale, 1);
}

void add_princess(Half to) {
    enum { kCrown, kHair, kSkin, kEye, kDress, kPale, kDark };
    to.cut(softened({{5.4, 2.6}, {9, 4.4}, {10.6, 9}, {9.6, 12}, {5.4, 12.6}, {1.2, 12}, {0.2, 9}, {1.8, 4.4}}), {5.4, 8}, 0, 0.9, kHair, 0.4);
    to.cut({{3.4, 10}, {7.4, 10}, {8.6, 13}, {2.2, 13}}, {5.4, 11.8}, 0.6, 1.7, kDress, 0.5);
    to.cut({{4.2, 10}, {6.6, 10}, {5.4, 11.8}}, {5.4, 10.6}, 1.6, 2.2, kPale);
    to.round({5.4, 7.6}, 2.9, 2.9, 0.5, 1.8, kSkin, 0.6);
    to.cut({{2.2, 7.6}, {2, 5.4}, {3.6, 3.8}, {7.2, 3.8}, {8.8, 5.4}, {8.6, 7.6}, {7.4, 5.8}, {3.4, 5.8}}, {5.4, 5}, 0.9, 2.4, kHair, 0.2);
    to.cut({{2.2, 1}, {3.8, 2.4}, {5.4, 0.6}, {7, 2.4}, {8.6, 1}, {8.2, 4.2}, {2.6, 4.2}}, {5.4, 3.2}, 1.2, 2.6, kCrown);
    for (const double x : {2.2, 5.4, 8.6}) to.dot(x, x == 5.4 ? 0.7 : 1.1, 1.8, 0.6, kCrown, 0.8);
    to.dot(5.4, 3.3, 2.5, 0.6, kDress, 0.5);
    for (const double x : {4.2, 6.6}) to.bar(x - 0.4, 7.2, x + 0.4, 8.4, 1.8, 2.6, kEye);
}

void add_heart(Half to) {
    enum { kCrown, kHair, kSkin, kEye, kDress, kPale, kDark, kHeart, kLight };
    to.cut({{5.6, 11.8}, {2.4, 8.8}, {1, 6}, {1.6, 3.4}, {3.6, 2.4}, {5.6, 4}, {7.6, 2.4}, {9.6, 3.4}, {10.2, 6}, {8.8, 8.8}}, {5.6, 6.6}, 0.1, 1.6, kHeart, 1.7);
    to.round({3.6, 4.8}, 1.1, 0.8, 2.2, 3, kLight, 0.2);
}

// A board with a ground of its own, and what is painted on it. In the better qualities that is cut out of thin wood.
void add_field(Joinery& make, int field) {
    using Add = void (*)(Half);
    constexpr Add kFigures[kFields][2] = {{add_chicken, add_egg}, {add_soldier, add_flag}, {add_knight, add_shield}, {add_princess, add_heart}};
    const double foot = kLowest + field * kFieldHigh, row = 41 - 11 * field;
    for (const int side : {0, 1}) {
        Half half{make.on(side ? 26.4 : 10.2, {kFace, foot + kFieldHigh}, {kFace, foot}), field};
        const Picture all{0, 0, kHalfWide, kFieldHigh};
        if (!make.fine()) {
            Joinery::show(half.board, {11.0 * side, row, 11.0 * side + 11, row + 11}, all, 0, 0, pixel(12, row, kPainted));
            continue;
        }
        Joinery::glass(half.board, all, 0, 0, half.of(11));
        Joinery::bar(half.board, {0, kFieldHigh - 0.9, kHalfWide, kFieldHigh}, 0, 1.8, brass());  // on which they stand
        kFigures[field][side](half);
    }
}

void add_plate(Joinery& make) {
    // Leather in a frame of brass, on which he strikes, and at both sides the lamps that say how hard
    constexpr double kLeft = 3, kWide = 42;
    const Dot upper{-15.2, 9.8}, lower{-2.6, 4.9};
    const double long_ = Joinery::length(upper, lower);
    const Side side = make.fine() ? Side{{-15.8, 9.9}, upper, lower, {-1.7, 4.3}, {-1.5, 3.2}} : Side{upper, lower, {-1.5, 3.2}};
    make.board(side, kLeft, kLeft + kWide, -20.2, wood(kRed, 3, kGlaze, 1, 0.6));
    make.edge(side, kLeft, kLeft + kWide, -20.2, wood(kRed, 3));
    Modeller top = make.on(kLeft, upper, lower);
    for (const bool east : {false, true}) {
        const double left = east ? kWide - 9 : 1.4;
        Joinery::bar(top, {left, 0.7, left + 7.6, long_ - 0.7}, 0, 0.45, wood(kRed, 1));
        for (int k = 0; k < kLamps; k++) {
            const double y = long_ - 1.3 - (k + 1) * 2.3;
            const Paint glass = pixel(36 + 2 * k, 0, kFire);
            if (make.fine()) top.plate(rounded(left + 0.9, y, left + 6.7, y + 1.8, 0.85), {left + 3.8, y + 0.9}, 0.3, 1.2, 0.6, glass, 0.35);
            else Joinery::glass(top, {left + 0.9, y, left + 6.7, y + 1.8}, 0.8, 0, glass);
        }
    }
    constexpr double kFrom = 10.6, kTo = kWide - kFrom;
    top.block({kFrom, 0.7, 0}, {kTo, long_ - 0.7, 1}, 0.5, brass());
    top.block({kFrom + 1.2, 1.9, 0.4}, {kTo - 1.2, long_ - 1.9, 1.7}, 0.8, wood(kLeather, 1), 0.9);
    const Dot middle{kWide / 2, long_ / 2};
    const int dots = make.fine() ? 22 : 12;
    top.plate(oval(middle, 7.6, 4, dots), middle, 1.6, 2.5, 0.4, wood(kLeather, 3), 0.4);
    top.plate(oval(middle, 4.4, 2.6, dots), middle, 2.6, 3.1, 0.3, wood(kLeather, 4), 0.2);
    if (!make.fine()) return;
    top.plate(oval(middle, 1.7, 1.2, 12), middle, 3, 3.6, 0.3, brass(), 0.3);
    for (int i = 0; i < 8; i++) {
        for (const double y : {2.6, long_ - 2.6}) Joinery::dome(top, kFrom + 2.3 + i * (kTo - kFrom - 4.6) / 7, y, 1.6, 0.5, 0.45, brass(), 5);
    }
    for (const double x : {kFrom + 0.6, kTo - 0.6}) {
        for (const double y : {1.3, long_ - 1.3}) Joinery::dome(top, x, y, 0.9, 0.7, 0.6, brass(), 6);
    }
}

void add_sign(Joinery& make) {
    const Dot top{-16.8, 19.8}, foot{-14.2, 10.4};
    make.room().block({5, -20.6, 9}, {43, -17.4, 20}, 0.6, wood(kRed, 2));
    constexpr double kWide = 38;
    const double high = Joinery::length(top, foot);
    Modeller sign = make.on(5, top, foot);
    sign.block({0, 0, -2.4}, {kWide, high, 0.4}, 0.6, brass());
    Joinery::bar(sign, {1, 1, kWide - 1, high - 1}, 0.2, 0.6, black());
    Joinery::show(sign, ArcadeScenes::front(ArcadeScenes::kWord, {0, 0, 34, 7}), {2, 1.35, kWide - 2, high - 1.35}, 0.7, 0, pixel(1, 1, kFire));
}

void add_bell_tower(Joinery& make) {
    Modeller& room = make.room();
    make.foot(24, -10.2, 22.6, 10.4);
    make.shade(3.4, 44.6, -19, 9.4);
    make.shade(6.8, 41.2, -18.6, 77);
    // The box on which it stands, with a slot for the rupee
    room.tapered({2, -20.6, 46, -0.4, 0}, {2.4, -20.2, 45.6, -0.9, 3.5}, 0.7, wood(kRed, 2, kGlaze, 1, 0.6));
    if (make.fine()) {
        room.rod({{{3.2, -1.1, 3.6}, 0.5}, {{44.8, -1.1, 3.6}, 0.5}}, brass());
        Modeller low = make.on(0, {-0.9, 3.4}, {-0.4, 0});
        Joinery::bar(low, {31, 0.6, 38, 3}, -0.1, 0.4, brass());
        Joinery::bar(low, {34.1, 0.9, 34.9, 2.7}, 0.2, 0.55, black());
        for (const double x : {6, 42}) Joinery::dome(low, x, 1.8, 0, 0.7, 0.5, brass(), 6);
    }
    add_plate(make);

    // The shaft: a board between two posts, on it the fields, and between those the slot in which the puck runs
    constexpr double kTop = kLowest + kFields * kFieldHigh;
    const auto add_posts = [&](double back, double front) {
        for (const double left : {6.2, 37.8}) room.block({left, back, 19.8}, {left + 4, front, kTop + 1.6}, 0.6, wood(kRed, 3, kGlaze, 1, 0.8));  // they stand on the sign
    };
    room.block({9.4, -20.8, 9}, {38.6, kFace - 0.1, kTop + 0.4}, 0.5, wood(kBrown, 2, kWood));
    add_sign(make);
    add_posts(-21.4, kFace);
    for (int field = 0; field < kFields; field++) add_field(make, field);
    Modeller slot = make.on(21.6, {kFace, kTop}, {kFace, kLowest});
    Joinery::glass(slot, {0, 0, 4.8, kTop - kLowest}, 0.1, 0, painted(PaintBox::kBlack, kPainted, 0.4));
    if (make.fine()) Joinery::bar(slot, {0.5, kTop - kLowest - 4.1, 4.3, kTop - kLowest - 2.7}, 0.1, 1.4, brass());  // on which the puck rests
    for (const double x : {21.6, 26.4}) room.rod({{{x, kFace + 0.8, kLowest}, 0.55}, {{x, kFace + 0.8, kTop}, 0.55}}, brass());
    add_posts(kFace, -14.9);
    Modeller front = room.upright({0, -14.9, 0});
    for (const double x : {8.2, 39.8}) {
        for (int k = 0; k < 2 * kFields; k++) {
            const double y = -(kLowest + 3.6 + k * kFieldHigh / 2);
            if (make.fine()) Joinery::dome(front, x, y, 0, 1.8, 0.5, brass(), 7);
            Joinery::dome(front, x, y, 0.4, 1.25, 1.1, pixel(36 + k / 2 * 2, 3, kFire), 8);
        }
    }
    room.block({5, -22, kTop + 0.8}, {43, -13.6, kTop + 3}, 0.7, wood(kRed, 3));
    if (make.fine()) room.rod({{{5.8, -13.5, kTop + 1.9}, 0.5}, {{42.2, -13.5, kTop + 1.9}, 0.5}}, brass());
}

// The board at its top with a sun of painted rays, and the bell before that. The picture of that thing has the same paints (arcade_fair.py). Its lamps run
// when the bell has rung.
constexpr double kHangs = 92.8;
void add_bell(Joinery& make) {
    Modeller& room = make.room();
    enum { kSun, kPosts, kMetal, kBeams };
    const auto of = [](int what, int shade, Matter::Kind matter = kGlaze, double light = 1, double foot = 0.75) { return pixel(2 * shade, 2 * what, matter, light, foot); };
    const bool fine = make.fine();
    // Its outline: two short legs, and an arch over them. The rays come from a place between those
    constexpr double kMiddle = 8, kFront = -20.8, kFoot = 79.4, kLegs = 86, kWide = 16.6, kArch = 17.4, kFrom = 85;
    const auto edge = [&](double turn, double in) {  // from its left end, 0, to the right one, 1
        const double angle = kPi * (1.108 - 1.216 * turn), x = std::cos(angle), z = std::sin(angle), wide = kWide - in, high = kArch - in;
        double far = wide / std::max(std::fabs(x), 1e-6);
        if (kFrom + far * z > kLegs) {
            const double a = x * x / (wide * wide) + z * z / (high * high), b = z * (kFrom - kLegs) / (high * high), c = (kFrom - kLegs) * (kFrom - kLegs) / (high * high) - 1;
            far = (-b + std::sqrt(b * b - a * c)) / a;
        } else if (z < 0) {
            far = std::min(far, (kFoot - kFrom) / z);
        }
        return Dot{kMiddle + far * x, kFrom + far * z};
    };
    const int steps = fine ? 27 : 9;
    Outline outline;
    for (int i = 0; i <= steps; i++) {
        const Dot at = edge(static_cast<double>(i) / steps, 0);
        outline.push_back({at.x, -at.y});
    }
    Modeller board = room.upright({0, kFront, 0});
    room.surface(9, 1, of(kBeams, 1, kWood), [&](double across, double below) {  // its back
        const Dot at = edge(1 - across, 0);
        return Vector{mix(at.x, kMiddle, below), kFront - 1.6, mix(at.y, kFrom, below)};
    });
    board.plate(outline, {kMiddle, -kFrom}, -1.6, 0, 0.4, of(kBeams, 2, kWood));
    const int rays = fine ? 13 : 9;
    for (int i = 0; i < rays; i++) {
        const int bends = fine ? 2 : 1;
        room.surface(bends, 1, i % 2 ? of(kPosts, 4, kPainted) : of(kSun, 3, kPainted), [&](double across, double below) {
            const Dot out = edge((i + across) / rays, 1.2);
            return Vector{mix(out.x, kMiddle, below), kFront + 0.15, mix(out.y, kFrom, below)};
        });
    }
    std::vector<Modeller::Knot> knots;
    for (int i = 0; i <= steps; i++) {
        const Dot at = edge(static_cast<double>(i) / steps, 0.7);
        knots.push_back({{at.x, kFront + 0.3, at.y}, 0.95});
    }
    room.rod(knots, brass());
    const int lamps = fine ? 13 : 7;
    for (int i = 0; i < lamps; i++) {
        const Dot at = edge((i + 0.5) / lamps, 0.7);
        Joinery::dome(board, at.x, -at.y, 0.9, 1.15, 1.1, pixel(13 + 2 * (i % 2), 1, kFire), 8);
    }
    // A small crown sits on it
    const double top = kLegs + kArch;
    room.turned(kMiddle, kFront - 0.6, {{2.1, top - 0.8}, {2.4, top}, {2.2, top + 1}, {2.7, top + 1.6}, {2.6, top + 2.2}, {1.8, top + 2.2}}, brass());
    if (fine) {
        for (const Dot& at : {Dot{-2.4, 0}, Dot{0, -2.2}, Dot{2.4, 0}, Dot{0, 2.2}}) {
            room.rod({{{kMiddle + at.x, kFront - 0.6 + at.y, top + 2}, 0.75}, {{kMiddle + at.x * 1.1, kFront - 0.6 + at.y * 1.1, top + 4}, 0.3}}, brass());
            Joinery::puff(room, {kMiddle + at.x * 1.1, kFront - 0.6 + at.y * 1.1, top + 4.4}, {0.6, 0.6, 0.6}, of(kSun, 5), 6);
        }
    }
    // An arm of iron holds the bell
    constexpr double kDeep = -15.2;
    room.rod({{{kMiddle, kFront, kHangs + 3}, 0.9}, {{kMiddle, kDeep - 2, kHangs + 3.2}, 0.8}, {{kMiddle, kDeep, kHangs + 1.6}, 0.8}, {{kMiddle, kDeep, kHangs}, 0.7}}, painted(PaintBox::kSoot, Matter::kIron));
    Modeller bell = room.moving(Motion::kRocks);
    const Paint gold = of(kMetal, 4, kGold), dark = of(kMetal, 2, kGold);
    Joinery::puff(bell, {kMiddle, kDeep, 80.9}, {1.4, 1.4, 1.5}, dark);
    bell.turned(kMiddle, kDeep, {{5.1, 81.4}, {5.8, 81.6}, {5.7, 82.6}, {4.5, 84}, {3.8, 86.2}, {3.4, 88.4}, {2.3, 90.2}, {0.9, 91}, {0, 91.1}}, gold);
    if (fine) {
        bell.turned(kMiddle, kDeep, {{4.5, 84.2}, {4.55, 84.4}, {4.4, 84.7}}, dark);
    }
    bell.rod({{{kMiddle - 1.2, kDeep, 90.6}, 0.5}, {{kMiddle, kDeep, kHangs}, 0.55}, {{kMiddle + 1.2, kDeep, 90.6}, 0.5}}, dark);
}

// A disc of brass with a red middle, whose axle runs in the slot. It rests on a stop in there, so high that it leaves the letters of the sign free
constexpr double kRests = kLowest + 7.6, kClimbs = kFields * kFieldHigh - 9;
void add_puck(Joinery& make) {
    Modeller disc = make.room().moving(Motion::kRises).upright({4, kFace + 1, kRests});
    disc.turned(0, 0, {{2, -1}, {3.2, -0.6}, {3.6, 0.2}, {3.6, 1.2}, {3.1, 1.8}, {2.5, 1.8}, {2.4, 1.3}}, brass());
    if (AllAround::is_on()) disc.turned(0, 0, {{0, -1}, {2, -1}}, brass());  // Else that side lies in the slot.
    Joinery::dome(disc, 0, 0, 1.6, 2.4, 0.9, pixel(2, 2), 10);
    if (make.fine()) Joinery::dome(disc, 0, 0, 2.4, 0.9, 0.6, brass(), 7);
}

// --- The cucco -------------------------------------------------------------------------------------------------------

// Its picture has these paints (arcade_fair.py).
Paint white(double light = 1) { return pixel(13, 4, kGlaze, light, 0.7); }
Paint worn() { return pixel(13, 17, kWood); }  // where its paint has gone, one sees the wood
Paint scarlet() { return pixel(13, 1); }
Paint yellow() { return pixel(7, 7); }

constexpr double kMiddle = 22, kDeep = -9.8, kFlat = 0.53;  // the middle of its box, and how much narrower that is from north to south
constexpr double kPivot = 9;                                // so high is what it rocks around

// Its body is one curve from the tail over the belly and the breast into the head. These are slices through it: the middle of each, and half of how wide and
// how high it is there, across that curve.
struct Slice {
    double x, z, wide, high;
};
constexpr Slice kSlices[] = {{35.6, 37.6, 0.3, 0.4}, {33.8, 34.4, 3, 3}, {30.8, 29.6, 5.6, 5.2}, {26.6, 24.6, 7.4, 6.8}, {21.4, 22.4, 8, 7.4}, {16.8, 24, 7.4, 7.4}, {13.8, 28.4, 5.6, 6},
                             {12.8, 33, 4.5, 4.8}, {12, 37.6, 4.7, 4.9}, {11.6, 41.2, 3.9, 4.1}, {11.6, 44, 0.3, 0.3}};
constexpr int kLast = static_cast<int>(std::size(kSlices)) - 1;

double through(double before, double from, double to, double after, double t) {
    return 0.5 * (2 * from + (to - before) * t + (2 * before - 5 * from + 4 * to - after) * t * t + (3 * from - before - 3 * to + after) * t * t * t);
}

// A place on it, or so far outside of it: `along` counts these slices, and `around` goes from its back, 0, over the south side to the belly, 1, and on
Vector on_body(double along, double around, double out = 0) {
    along = std::clamp(along, 0.0, static_cast<double>(kLast));
    const int from = std::min(static_cast<int>(along), kLast - 1);
    const auto of = [&](int i) -> const Slice& { return kSlices[std::clamp(from + i, 0, kLast)]; };
    const auto curve = [&](double part, auto&& pick) { return through(pick(of(-1)), pick(of(0)), pick(of(1)), pick(of(2)), part); };
    const auto x_of = [&](double part) { return curve(part, [](const Slice& one) { return one.x; }); };
    const auto z_of = [&](double part) { return curve(part, [](const Slice& one) { return one.z; }); };
    const double part = along - from, wide = curve(part, [](const Slice& one) { return one.wide; }), high = curve(part, [](const Slice& one) { return one.high; });
    // Its way there, and across that to the back
    constexpr double kNear = 0.05;
    const double across = x_of(part + kNear) - x_of(part - kNear), up = z_of(part + kNear) - z_of(part - kNear), size = std::max(std::hypot(across, up), 1e-6);
    const double turn = kPi * around, back = std::cos(turn) * (high + out);
    return {x_of(part) + up / size * back, kDeep + std::sin(turn) * (wide + out), z_of(part) - across / size * back};
}

// The same by its x. Seen from above these slices lie close to each other on its back, because that is hollow, and far from each other below
Vector over_body(double x, double around, double out) {
    double from = 1, to = 7;
    for (int i = 0; i < 12; i++) {
        const double middle = (from + to) / 2;
        (on_body(middle, around).x > x ? from : to) = middle;
    }
    return on_body((from + to) / 2, around, out);
}

// Something flat and oval on it, half as long and half as high as this
void add_spot(Modeller& to, double along, double around, double half_long, double half_high, const Paint& paint, double out = 0.12) {
    to.surface(to.is_fine() ? 6 : 4, 2, paint, [&](double across, double below) {
        const double a = across * 2 - 1, b = (below * 2 - 1) * std::sqrt(std::max(1 - a * a, 0.0));
        return on_body(along - a * half_long, around + b * half_high, out * (1.6 - a * a - b * b));
    });
}

// One of the feathers of its tail, which are cloth: from its root it goes up to the right by this angle.
void add_feather(Modeller& to, const Vector& root, double angle, double length, double wide, const Paint& paint) {
    const int steps = to.is_fine() ? 6 : 3;
    Outline outline;
    const Dot along{std::cos(angle), -std::sin(angle)};
    const auto add = [&](int i, double side) {
        const double part = static_cast<double>(i) / steps, half = wide * std::pow(std::sin(kPi * std::pow(part, 1.35) * 0.94 + 0.1), 0.8) * side, bend = -3 * part * part;
        outline.push_back({along.x * length * part - along.y * (half + bend), along.y * length * part + along.x * (half + bend)});
    };
    for (int i = 0; i <= steps; i++) add(i, -1);
    for (int i = steps; i >= 0; i--) add(i, 1);
    Dot middle{0, 0};
    for (const Dot& dot : outline) middle.x += dot.x / static_cast<double>(outline.size()), middle.y += dot.y / static_cast<double>(outline.size());
    to.upright(root).plate(outline, middle, -0.5, 0.5, 0.4, paint, 0.4);
}

void add_ride(Joinery& make) {
    Modeller& room = make.room();
    const bool fine = make.fine();
    const auto on_rim = [](double part, double radius, double z) {  // from its west end over the south, all the way around
        const double angle = kPi * (1 - 2 * part);
        return Vector{kMiddle + std::cos(angle) * radius, kDeep + std::sin(angle) * radius * kFlat, z};
    };
    make.foot(kMiddle, kDeep, 18.6, 18.6 * kFlat, true);
    make.shade(5, 39, kDeep, 4.4);
    make.shade(15, 27, kDeep, 29, 19);
    // A round box in stripes, with a deck of red cloth and lamps on its rim of brass
    room.turned(kMiddle, kDeep, {{18.4, 0}, {18.4, 0.8}, {18, 1}}, pixel(5, 36), kFlat);
    const int stripes = fine ? 32 : 16;
    for (int i = 0; i < stripes; i++) {
        room.surface(1, 1, i % 2 ? pixel(38, 36, kGlaze, 1, 0.7) : pixel(36, 33, kGlaze, 0.85, 0.7), [&](double across, double below) {
            return on_rim((i + across) / stripes, 18, below < 0.5 ? 3.8 : 0.9);
        });
    }
    room.turned(kMiddle, kDeep, {{18, 3.4}, {18.9, 3.8}, {19, 4.6}, {18.4, 5.2}, {16.8, 5.2}, {16.4, 4.8}}, brass(), kFlat);
    room.turned(kMiddle, kDeep, {{16.6, 4.7}, {16, 5}, {0, 5}}, pixel(36, 33, Matter::kCloth), kFlat);
    room.turned(kMiddle, kDeep, {{14.6, 5}, {14.2, 5.1}, {0, 5.1}}, pixel(15, 30, Matter::kCloth, 1.2), kFlat);
    // Nine lamps are in the picture. As many go around its far side.
    constexpr int kBulbs = 9;
    constexpr Dot kPixels[kBulbs] = {{4, 34}, {6, 36}, {10, 37}, {15, 38}, {21, 38}, {27, 38}, {32, 37}, {36, 36}, {38, 34}};
    const auto add_bulbs = [&](bool south) {
        for (int k = south ? 1 : kBulbs; k < (south ? kBulbs : 2 * kBulbs - 1); k++) {  // the first and the last would be in the box for the rupee
            const Vector at = on_rim((k + 0.5) / (2 * kBulbs), 17.7, 5);
            const Dot& own = kPixels[k % kBulbs];
            Joinery::dome(room, at.x, at.y, at.z, 1.25, 1.4, pixel(own.x + 1, own.y, kFire), 8);
        }
    };
    add_bulbs(false);

    // That box, from which its song comes as well
    room.block({4.2, -12.6, 4.8}, {10.8, -6.6, 16.6}, 0.8, pixel(6, 28));
    room.block({3.8, -13, 16.2}, {11.2, -6.2, 17.6}, 0.6, pixel(6, 22));
    Modeller face = make.on(4.2, {-6.6, 16.6}, {-6.6, 4.8});
    Joinery::bar(face, {1, 1.4, 5.6, 5.2}, 0, 0.5, brass());
    Joinery::bar(face, {2.9, 1.9, 3.7, 4.7}, 0.3, 0.6, black());
    if (fine) {
        for (int i = 0; i < 4; i++) Joinery::bar(face, {1.2, 6.6 + i * 1.1, 5.4, 7.2 + i * 1.1}, 0, 0.35, black());
    }

    // Its foot is a thick spring of brass
    const auto add_spring = [&] {
        room.turned(kMiddle, kDeep, {{4.4, 5}, {4.4, 5.8}, {3, 6.6}}, brass());
        if (!fine) return room.turned(kMiddle, kDeep, {{2.4, 6}, {2.4, 18}}, brass());
        for (int i = 0; i < 6; i++) {
            const double z = 6.2 + i * 1.7;
            room.turned(kMiddle, kDeep, {{1.8, z}, {2.7, z + 0.4}, {2.7, z + 1.1}, {1.8, z + 1.6}}, i % 2 ? pixel(5, 35, kGold) : brass());
        }
    };
    add_spring();

    Modeller bird = room.moving(Motion::kRocks);
    // Its tail is a fan of cloth. The half of it that is further away comes before the body
    const struct {
        double x, y, z, angle, length, wide;
        Paint paint;
    } kFeathers[] = {{34.2, -12.4, 34.4, 0.42, 8.4, 2, scarlet()}, {33.8, -11.6, 34.8, 0.86, 10.8, 2.5, pixel(35, 4)}, {32.8, -10.6, 34.4, 1.3, 11, 2.6, pixel(31, 6)},
                      {34.8, -8.4, 35.4, 0.58, 8.6, 2.2, pixel(35, 4)}, {33.8, -7.8, 35.6, 1, 9.2, 2.3, scarlet()}, {32.4, -7.6, 35, 1.42, 8.6, 2.4, pixel(31, 6)}};
    const auto add_tail = [&](bool south) {
        for (const auto& feather : kFeathers) {
            if ((feather.y > kDeep) == south) add_feather(bird, {feather.x, feather.y, feather.z}, feather.angle, feather.length, feather.wide, feather.paint);
        }
    };
    add_tail(false);
    // Something to hold on to goes through its neck. One end of it is behind that
    const auto add_handle = [&](double side) {
        bird.rod({{{15.4, kDeep + side * 3, 35.4}, 0.7}, {{15.4, kDeep + side * 7.4, 35.4}, 0.7}}, brass());
        Joinery::puff(bird, {15.4, kDeep + side * 7.8, 35.4}, {1.4, 1.4, 1.4}, scarlet());
    };
    add_handle(-1);
    // Its beak and what hangs below that
    const auto add_wattle = [&](double side) { Joinery::puff(bird, {7.4, kDeep + side * 1.3, 33}, {1.2, 1, 2.4}, scarlet()); };
    bird.rod({{{9.4, kDeep, 36.4}, 1.6}, {{4, kDeep, 34.8}, 0.4}}, pixel(7, 9));
    bird.rod({{{9.6, kDeep, 38.2}, 2.6}, {{5, kDeep, 37.8}, 1.8}, {{1.6, kDeep, 36}, 0.4}}, yellow());
    add_wattle(-1);
    bird.shell(fine ? 20 : 10, fine ? 30 : 14, white(), [&](double across, double along) { return on_body(along * kLast, 2 * across); });
    add_wattle(1);
    add_tail(true);
    constexpr double kWorn[][4] = {{5.2, 0.80, 0.42, 0.06}, {2.5, 0.62, 0.3, 0.05}, {8.4, 0.16, 0.24, 0.09}, {6.2, 0.62, 0.24, 0.09}};
    for (const auto& [along, around, half_long, half_high] : kWorn) add_spot(bird, along, around, half_long, half_high, worn());
    // Its head
    for (const Slice& lobe : {Slice{14.8, 43.4, 1.5, 2}, Slice{12.2, 45, 1.7, 2.6}, Slice{9.4, 43.8, 1.5, 2.1}}) Joinery::puff(bird, {lobe.x, kDeep, lobe.z}, {lobe.wide, 1.2, lobe.high}, scarlet());
    add_spot(bird, 8.55, 0.44, 0.34, 0.09, painted(PaintBox::kBlack, Matter::kGlass), 0.3);
    if (fine) add_spot(bird, 8.7, 0.40, 0.11, 0.03, white(), 0.55);
    // The saddle of red leather. Both its ends are higher, so that nobody falls off, and nails of brass run along its flap
    const auto on_saddle = [](double across, double around, double out) {
        const double a = across * 2 - 1, side = std::min(std::fabs(around) / 0.42, 1.0), high = std::pow(std::fabs(a), 3) * std::max(1 - 1.7 * side, 0.0);
        return over_body(22.6 + mix(5.4, 3.4, side) * a, around, out + 2 * high);
    };
    bird.surface(fine ? 10 : 5, fine ? 10 : 6, pixel(22, 11, Matter::kGlaze, 1, 0.8), [&](double across, double below) {
        const double a = across * 2 - 1;
        return on_saddle(across, (below * 2 - 1) * (0.42 - 0.08 * a * a), 0.7);
    });
    if (fine) {
        for (int i = 0; i < 8; i++) {
            const double across = 0.1 + i * 0.8 / 7, a = across * 2 - 1;
            Joinery::puff(bird, on_saddle(across, 0.39 - 0.08 * a * a, 0.9), {0.5, 0.5, 0.5}, brass(), 6);
        }
    }
    // The reins, from its beak past the neck
    bird.rod({{on_body(8, 0.62, 0.2), 0.4}, {on_body(7, 0.52, 0.4), 0.4}, {on_body(6, 0.36, 0.5), 0.4}, {on_body(5.2, 0.2, 1), 0.4}}, pixel(23, 13));
    add_handle(1);

    add_bulbs(true);
}

// Whoever rides has his legs behind it.
void add_wing(Joinery& make) {
    const bool fine = make.fine();
    // It is a thing of its own, whose foot is three rows further to the front. Its picture has other pixels than that of the bird
    Modeller bird = make.room().moving(Motion::kRocks);
    const auto plume = [](double light) { return pixel(24, 14, kGlaze, light, 0.7); };
    const auto on_wing = [](double x, double around, double out) { return over_body(x, around, out) + Vector{0, -3, 0}; };
    // A feather, or all that lies over them: from its round end in the west to the other one it bends down a little
    const auto add_part = [&](const Dot& from, const Dot& to, double half, double least, double thick, const Paint& paint) {
        const int columns = fine ? 8 : 4, rows = fine ? 4 : 2;
        const auto place = [&](double across, double below, double high) {
            const double a = across * 2 - 1, b = below * 2 - 1, wide = std::sqrt(std::max(1 - std::pow(std::fabs(a), 2.6), 0.0));
            return on_wing(mix(from.x, to.x, across), mix(from.y, to.y, across * across) + b * wide * half, (1 - std::pow(std::max(std::fabs(a), std::fabs(b)), 3)) * high + least);
        };
        // It lies on the bird, so only an eye that goes around sees its other side, which is as round. That comes first: where two lie in one place, the later one is seen.
        if (AllAround::is_on()) bird.surface(columns, rows, paint, [&](double across, double below) { return place(1 - across, below, -0.9 * least); });
        bird.surface(columns, rows, paint, [&](double across, double below) { return place(across, below, thick); });
    };
    add_part({21, 0.52}, {30.5, 0.58}, 0.055, 0.9, 0.8, plume(0.84));
    add_part({20, 0.45}, {31.6, 0.50}, 0.055, 1.2, 0.8, plume(0.9));
    add_part({19, 0.39}, {32, 0.41}, 0.055, 1.5, 0.8, plume(0.95));
    add_part({16, 0.41}, {27.6, 0.43}, 0.115, 1.9, 1.6, plume(1));
    struct Mark {
        double x, around, wide, high;
        Paint paint;
    };
    for (const Mark& mark : {Mark{19.6, 0.37, 1.9, 0.035, pixel(20, 14)}, Mark{23.8, 0.45, 1.6, 0.03, pixel(20, 15)}}) {
        const auto place = [&](double across, double below) {
            const double a = across * 2 - 1, b = (below * 2 - 1) * std::sqrt(std::max(1 - a * a, 0.0));
            return on_wing(mark.x + a * mark.wide, mark.around + b * mark.high, 3.5 - 0.3 * (a * a + b * b));
        };
        if (AllAround::is_on()) bird.surface(fine ? 6 : 4, 2, mark.paint, [&](double across, double below) { return place(1 - across, below); });
        bird.surface(fine ? 6 : 4, 2, mark.paint, place);
    }
}

}  // namespace

bool is_fair(ThingShape shape) {
    switch (shape) {
        case ThingShape::kBellTower:
        case ThingShape::kTowerBell:
        case ThingShape::kTowerPuck:
        case ThingShape::kCuccoRide:
        case ThingShape::kCuccoWing: return true;
        default: return false;
    }
}

void add_fair(ThingShape shape, const SolidPlace& place, bool fine, ShapeFaces& to) {
    ShapeFaces rough;
    const auto build = [&](Joinery make) {
        switch (shape) {
            case ThingShape::kBellTower: add_bell_tower(make); break;
            case ThingShape::kTowerBell: add_bell(make); break;
            case ThingShape::kTowerPuck: add_puck(make); break;
            case ThingShape::kCuccoRide: add_ride(make); break;
            case ThingShape::kCuccoWing: add_wing(make); break;
            default: break;
        }
    };
    build(Joinery(place, false, rough));
    build(Joinery(place, fine, to));
    // When it rocks one sees more of its sides.
    finish_joinery(rough, to, kNoShadow, std::fabs(motion_of(shape, 1).turned));
}

Motion motion_of(ThingShape shape, float moved) {
    constexpr float kSwings = 0.42f, kLeans = 0.18f;
    switch (shape) {
        case ThingShape::kTowerBell: return {8, static_cast<float>(kHangs), moved * kSwings, 0};
        case ThingShape::kTowerPuck: return {0, 0, 0, moved * static_cast<float>(kClimbs)};
        case ThingShape::kCuccoRide:
        case ThingShape::kCuccoWing: return {static_cast<float>(kMiddle), static_cast<float>(kPivot), moved * kLeans, 0};
        default: return {};
    }
}

}  // namespace beyond
