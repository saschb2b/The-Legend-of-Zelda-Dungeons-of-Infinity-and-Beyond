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

// Boards between two posts with round heads
void add_board(Modeller& to, double y, double high, const Paint& board, const Paint& dark) {
    for (const double x : {1.9, 30.1}) {
        to.turned(x, y, {{1.8, 0}, {1.7, high - 3}, {2.3, high - 2}, {1.5, high - 1}, {2.1, high + 1}, {1.2, high + 2.6}, {0.01, high + 2.8}}, dark);
    }
    Modeller front = to.upright({16, y + 0.6, 0});
    Outline outline{{-13.6, -2}, {-13.6, 3 - high}};
    for (int i = -3; i <= 3; i++) outline.push_back({i * 3.6, -high + 0.9 * i * i / 3.0 - 1.4});
    outline.push_back({13.6, 3 - high});
    outline.push_back({13.6, -2});
    front.plate(outline, {0, -high * 0.5}, -1.5, 0.5, 0.6, board);
    if (to.is_fine()) front.rod({{{-12.4, 4.6 - high, 0.6}, 0.35}, {{0, 2.4 - high, 0.6}, 0.45}, {{12.4, 4.6 - high, 0.6}, 0.35}}, dark);
}

// Somebody has slept there, and has made it in the morning, more or less. `turned_down` is how far from the wall its blanket begins.
void add_bed(Modeller& to, double turned_down, int seed) {
    const Paint dark = wood(Box::kUmber, 1.1), board = wood(Box::kDark, 1.1), linen = cloth(Box::kGreyLinen, 1.02), pillow = cloth(Box::kLinen, 0.9), blanket = cloth(Box::kSky, 0.84), stripe = cloth(Box::kSea, 0.95);
    constexpr double kFoot = 45.2, kHalf = 14.6, kOver = 0.80;  // the end of the blanket, half as wide as the bed, and the part of it that lies on top
    add_board(to, 7.8, 19, board, dark);
    to.block({1.4, 8.8, 2}, {30.6, 45, 8.4}, 0.7, board);
    to.block({2.2, 9.2, 6}, {29.8, 45, 12}, 2, linen, 0.8);
    const double lean = 1.6 * chance(seed, 0, 191) - 0.8;
    to.block({6.6 + lean, 9.8, 11.6}, {25.4 + lean, 18.8 + 0.6 * lean, 16}, 2.6, pillow, 1.5);
    if (to.is_fine()) to.rod({{{11 + lean, 14.6, 17}, 0.3}, {{16 + lean, 15.6, 16.9}, 0.55}, {{20 + lean, 14.8, 17}, 0.3}}, linen);
    const double phase = 6 * chance(seed, 1, 192);
    // How high it lies there: over somebody's warm hollow, and in soft folds
    const auto lie = [&](double across, double y, double more) {
        const double side = across * 2 - 1, over = std::max(std::fabs(side) - kOver, 0.0) / (1 - kOver), x = std::min(std::fabs(side), kOver) / kOver * kHalf;
        const double at = side < 0 ? -x : x, fold = 0.55 * std::sin(at * 0.40 + y * 0.24 + phase) + 0.40 * std::sin(at * 0.17 - y * 0.55 + phase * 2);
        const double hang = std::sin(y * 0.8 + phase + (side < 0 ? 1.7 : 0)) * 0.35 * over;
        return Vector{16 + at + (side < 0 ? -1 : 1) * (0.9 * std::min(over * 3, 1.0) + hang), y, 13.2 + more + fold * (1 - over) - 7.2 * over * over};
    };
    const int columns = to.is_fine() ? 18 : 8, rows = to.is_fine() ? 9 : 4;
    to.surface(columns, rows, blanket, [&](double across, double below) { return lie(across, turned_down + below * (kFoot - turned_down), 0); });
    for (const double y : {kFoot - 7.5, kFoot - 4.2}) to.surface(columns, 1, stripe, [&](double across, double below) { return lie(across, y + below * 1.7, 0.12); });
    // The sheet is folded over it.
    to.surface(columns, 3, pillow, [&](double across, double below) {
        const double y = turned_down - 1.6 + below * (6.4 + 0.7 * std::sin(across * 11 + phase));
        return lie(across, y, below < 0.2 ? -0.8 : below < 0.9 ? 0.9 : 0.15);
    });
    add_board(to, 46.2, 11.6, board, dark);
}
void add_made_bed(Modeller& to, int seed) { add_bed(to, 23.5, seed); }
void add_turned_down_bed(Modeller& to, int seed) { add_bed(to, 30.5, seed); }

// A low one with a fur on it
void add_low_bed(Modeller& to, int seed) {
    const Paint board = wood(Box::kSpice, 0.9), dark = wood(Box::kDark), rosy = cloth(Box::kDarkRosy), pillow = cloth(Box::kRosy, 1.04), fur = cloth(Box::kMauve, 1.1), white = cloth(Box::kLinen, 0.86);
    to.block({0.4, 3.6, 0}, {31.6, 7, 9}, 1, board);
    to.block({1, 5.4, 0}, {31, 39.4, 4.4}, 0.8, dark);
    to.block({2.2, 6.6, 2.6}, {29.8, 38, 6.8}, 1.8, rosy, 0.9);
    to.block({5.2, 7, 6.2}, {26.8, 13.8, 10.2}, 2.2, pillow, 1.4);
    for (const double x : {0.3, 29.1}) to.block({x, 6.6, 0}, {x + 2.6, 39.6, 6.8}, 0.9, board);
    to.block({0.3, 37.2, 0}, {31.7, 39.8, 7}, 0.9, board);
    // It has the shape of whom it belonged to, about.
    const auto hide = [&](double size) {
        Outline outline;
        const int dots = to.is_fine() ? 48 : 14;
        for (int i = 0; i < dots; i++) {
            const double angle = 2 * kPi * i / dots, leg = std::pow(std::fabs(std::sin(2 * angle)), 5), tuft = to.is_fine() ? (i % 2) * (0.8 + 0.8 * chance(i, seed, 193)) : 0;
            outline.push_back({16 + std::cos(angle) * (8.4 + 4.6 * leg + tuft) * size, 25 + std::sin(angle) * (8 + 3.4 * leg + tuft) * size});
        }
        return outline;
    };
    to.plate(hide(1), {16, 25}, 6.4, 8, 0.9, fur, 1);
    to.plate(hide(0.66), {16, 25}, 8, 9.1, 0.7, white, 0.7);
}

constexpr VillageBody kBeds[] = {{50, 80, add_made_bed, 16, 28, 17.5, 20, false}, {54, 80, add_turned_down_bed, 16, 28, 17.5, 20, false}, {58, 80, add_low_bed, 16, 22, 17.5, 19, false}};

}  // namespace

const VillageBody* find_bed(int column, int row) {
    for (const VillageBody& bed : kBeds) {
        if (bed.column == column && bed.row == row) return &bed;
    }
    return nullptr;
}

}  // namespace beyond
