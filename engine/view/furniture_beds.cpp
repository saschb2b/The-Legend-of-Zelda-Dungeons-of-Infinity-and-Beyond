#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
Paint cloth(PaintBox::Colour colour, double light = 1, double foot = 0.85) { return painted(colour, Matter::kCloth, light, foot); }

// Two posts with round heads, and between them a low arch of boards
void add_head(Modeller& to) {
    constexpr double kY = 6.6, kHigh = 24;
    const Paint board = wood(Box::kDark, 1.05), light = wood(Box::kBrown, 1.05), shade = wood(Box::kUmber, 1.05);
    Modeller front = to.upright({16, kY + 0.6, 0});
    Outline outline{{-13.4, -3}, {-13.4, 7 - kHigh}, {-9.4, 5.4 - kHigh}, {-7.6, 2 - kHigh}, {-5, -kHigh}, {5, -kHigh}, {7.6, 2 - kHigh}, {9.4, 5.4 - kHigh}, {13.4, 7 - kHigh}, {13.4, -3}};
    front.plate(outline, {0, 9 - kHigh}, -1.6, 0.4, 0.6, board);
    front.rod({{{-9.6, 5.2 - kHigh, 0}, 0.8}, {{-7.4, 1.8 - kHigh, 0}, 1}, {{-4.8, 0.2 - kHigh, 0}, 1.1}, {{4.8, 0.2 - kHigh, 0}, 1.1}, {{7.4, 1.8 - kHigh, 0}, 1}, {{9.6, 5.2 - kHigh, 0}, 0.8}}, light);
    front.block({-8, 5.4 - kHigh, 0.2}, {8, 7 - kHigh, 0.7}, 0.2, shade);
    for (const double x : {-12.6, 12.6}) {
        to.turned(16 + x, kY + 0.4, {{2, 0}, {2, 12.4}, {1.4, 13.4}, {2.4, 14.6}, {3, 16.6}, {2.9, 18.6}, {2, 20.4}, {0.01, 21.2}}, board);
        to.ball({16 + x - 0.5, kY + 1.6, 19}, {1.7, 1.4, 1.4}, light);
    }
}
// A plain board on two feet, with a light band along it
void add_end(Modeller& to) {
    constexpr double kY = 46.4, kHigh = 12.4;
    Modeller front = to.upright({16, kY, 0});
    for (const double x : {-12.4, 12.4}) front.block({x - 2.4, -5, -1.8}, {x + 2.4, 0, 0.2}, 0.7, wood(Box::kUmber, 1.05));
    front.block({-15, 1 - kHigh, -2}, {15, -3.2, 0.2}, 0.8, wood(Box::kUmber, 1.15));
    front.block({-15.2, -kHigh, -2.2}, {15.2, 5 - kHigh, 0.5}, 0.9, wood(Box::kDark, 1.05));
    front.rod({{{-13.4, 2 - kHigh, 0.4}, 0.75}, {{13.4, 2 - kHigh, 0.4}, 0.75}}, wood(Box::kBrown, 1.1));
}

// Somebody has slept there, and has made it in the morning, more or less. `turned_down` is how far from the wall its blanket begins.
void add_bed(Modeller& to, double turned_down, int seed) {
    const Paint side = wood(Box::kUmber, 1.1), linen = cloth(Box::kGreyLinen, 1), white = cloth(Box::kLinen, 0.92), crease = cloth(Box::kSteel, 0.9), blanket = cloth(Box::kSky, 0.92), edge = cloth(Box::kSea, 0.92);
    constexpr double kFoot = 45.2, kHalf = 14.4, kOver = 0.80;  // the end of the blanket, half as wide as the bed, and the part of it that lies on top
    add_head(to);
    to.block({1.4, 8, 2}, {30.6, 45, 8.4}, 0.7, side);
    to.block({1.8, 8.2, 6}, {30.2, 45, 12.4}, 2, linen, 0.8);
    to.block({3.6, 8.4, 11.4}, {28.4, 42, 12.8}, 0.8, white);
    // A thick pillow. Its button draws two creases to each side.
    const double lean = 0.8 * chance(seed, 0, 191) - 0.4;
    to.plate(softened({{8.6 + lean, 9.4}, {10.6 + lean, 8}, {21.4 + lean, 8}, {23.4 + lean, 9.4}, {24.2 + lean, 14}, {23.4 + lean, 18.4}, {21 + lean, 20}, {11 + lean, 20}, {8.6 + lean, 18.4}, {7.8 + lean, 14}}), {16 + lean, 14}, 11.6, 16.4, 2.4, white, 1.3);
    if (to.is_fine()) {
        const Vector button{16 + lean, 14.2, 17.7};
        for (const double x : {-1.0, 1.0}) {
            to.rod({{{button.x + x * 0.4, button.y, button.z}, 0.34}, {{button.x + x * 2, button.y - 1.6, button.z - 0.1}, 0.26}, {{button.x + x * 3.2, button.y - 1.8, button.z - 0.5}, 0.1}}, crease);
            to.rod({{{button.x + x * 0.4, button.y, button.z}, 0.3}, {{button.x + x * 1.4, button.y + 1.8, button.z - 0.2}, 0.2}, {{button.x + x * 2, button.y + 2.6, button.z - 0.5}, 0.1}}, crease);
        }
        to.ball(button, {0.7, 0.6, 0.3}, crease);
    }
    const double phase = 6 * chance(seed, 1, 192);
    // How high it lies there: over somebody's warm hollow, and in soft folds
    const auto lie = [&](double across, double y, double more) {
        const double aside = across * 2 - 1, over = std::max(std::fabs(aside) - kOver, 0.0) / (1 - kOver), x = std::min(std::fabs(aside), kOver) / kOver * kHalf;
        const double at = aside < 0 ? -x : x, fold = 0.45 * std::sin(at * 0.40 + y * 0.24 + phase) + 0.30 * std::sin(at * 0.17 - y * 0.55 + phase * 2);
        const double hang = std::sin(y * 0.8 + phase + (aside < 0 ? 1.7 : 0)) * 0.35 * over;
        return Vector{16 + at + (aside < 0 ? -1 : 1) * (0.9 * std::min(over * 3, 1.0) + hang), y, 13.6 + more + fold * (1 - over) - 7.2 * over * over};
    };
    const int columns = to.is_fine() ? 18 : 8, rows = to.is_fine() ? 7 : 4;
    to.surface(columns, rows, blanket, [&](double across, double below) { return lie(across, turned_down + 2 + below * (kFoot - turned_down - 2), 0); });
    // Its sides hang down in their own shade.
    for (const double from : {0.0, 0.90}) {
        to.surface(to.is_fine() ? 3 : 1, rows, edge, [&](double across, double below) { return lie(from + across * 0.10, turned_down + 2 + below * (kFoot - turned_down - 2), 0.06); });
    }
    // The sheet is folded over it, and lies higher where somebody is used to lie.
    const auto fold = [&](double across) { return -1.8 * std::max(1 - std::pow(std::fabs(across * 2 - 1) * 1.7, 4), 0.0); };
    to.surface(columns, 4, white, [&](double across, double below) {
        const double y = turned_down + fold(across) + below * (6.8 + 0.4 * std::sin(across * 11 + phase));
        return lie(across, y, below < 0.2 ? -0.8 : below < 0.9 ? 1 : 0.1);
    });
    if (to.is_fine()) {
        for (const double x : {-1.0, 1.0}) to.rod({{{16 + x * 10.4, turned_down + 1.4, 14.6}, 0.12}, {{16 + x * 8, turned_down + 0.9, 14.7}, 0.3}, {{16 + x * 6, turned_down - 0.8, 14.7}, 0.12}}, crease);
    }
    add_end(to);
}
void add_made_bed(Modeller& to, int seed) { add_bed(to, 23.4, seed); }
void add_turned_down_bed(Modeller& to, int seed) { add_bed(to, 30.6, seed); }

// A low box of honey-coloured wood. On its rosy mattress lies a large grey fur with a white belly.
void add_low_bed(Modeller& to, int seed) {
    const Paint board = wood(Box::kOchre, 1.05), light = wood(Box::kHoney, 0.95), dark = wood(Box::kUmber), rosy = cloth(Box::kDarkRosy, 0.98), pale = cloth(Box::kRosy, 1.02), fur = cloth(Box::kSteel, 0.98), tip = cloth(Box::kDullSteel, 1.2), white = cloth(Box::kLinen, 0.92);
    to.block({0.8, 1.6, 0}, {31.2, 38.6, 3.4}, 0.8, dark);
    to.block({0.6, 0.8, 0}, {31.4, 5, 9}, 1, board);
    to.rod({{{1.6, 2.4, 8.8}, 0.9}, {{30.4, 2.4, 8.8}, 0.9}}, light);
    to.block({2, 4.6, 2.6}, {30, 37.4, 7}, 1.6, rosy, 0.6);
    // Its cushions: one on the other
    to.block({3.4, 9.4, 6}, {28.6, 15.6, 8.4}, 1.8, pale, 0.8);
    to.block({4.6, 15.4, 6}, {27.4, 20.4, 8}, 1.6, pale, 0.7);
    to.block({8.8, 4.8, 6.6}, {23.2, 10.6, 10.4}, 2, pale, 1);
    for (const double x : {0.5, 28.9}) {
        to.block({x, 4, 0}, {x + 2.6, 38.8, 7}, 0.9, board);
        to.block({x + 0.4, 36.6, 5}, {x + 2.2, 38.4, 7.6}, 0.6, light);
    }
    to.block({0.5, 36.4, 0}, {31.5, 39, 6.6}, 0.9, board);
    // It has the shape of whom it belonged to, about: four corners where the legs were, and tufts all around.
    const double middle = 28.2;
    const auto hide = [&](double wide, double deep, double corner, double ragged) {
        Outline outline;
        const int dots = to.is_fine() ? 56 : 14;
        for (int i = 0; i < dots; i++) {
            const double angle = 2 * kPi * i / dots, leg = std::pow(std::fabs(std::sin(2 * angle)), 4), tuft = to.is_fine() ? (i % 2) * ragged * (0.5 + 0.8 * chance(i, seed, 193)) : 0;
            outline.push_back({16 + std::cos(angle) * (wide + corner * leg + tuft), middle + std::sin(angle) * (deep + corner * leg + tuft)});
        }
        return outline;
    };
    to.plate(hide(14, 10.2, 3, 0.8), {16, middle}, 6.4, 7.8, 0.6, tip, 0.6);
    to.plate(hide(13.2, 9.4, 2.8, 0.5), {16, middle}, 7, 8.6, 0.8, fur, 0.9);
    to.plate(hide(8.4, 7, 1.4, 1.2), {16, middle}, 8.8, 9.7, 0.5, white, 0.5);
    if (!to.is_fine()) return;
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 6.4, middle - 0.8, 10}, 0.2}, {{16 + side * 5, middle - 0.5, 10.1}, 0.34}, {{16 + side * 4, middle - 0.7, 10.1}, 0.2}}, fur);
        for (int i = 0; i < 5; i++) {
            const double angle = (0.2 + 0.32 * i) * kPi - kPi / 2, far = 11.4 + 0.8 * chance(i, seed, 194);
            to.ball({16 + side * std::cos(angle) * far, middle + std::sin(angle) * far * 0.78, 9}, {0.8, 0.6, 0.3}, i % 2 ? white : tip);
        }
    }
    to.rod({{{13, middle + 0.6, 10.1}, 0.2}, {{16, middle + 0.9, 10.2}, 0.34}, {{19, middle + 0.6, 10.1}, 0.2}}, fur);
}

constexpr VillageBody kBeds[] = {{50, 80, add_made_bed, 16, 28, 17.5, 20, false}, {54, 80, add_turned_down_bed, 16, 28, 17.5, 20, false}, {58, 80, add_low_bed, 16, 20.6, 17.5, 19.4, false}};

}  // namespace

const VillageBody* find_bed(int column, int row) {
    for (const VillageBody& bed : kBeds) {
        if (bed.column == column && bed.row == row) return &bed;
    }
    return nullptr;
}

}  // namespace beyond
