#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint stone(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kStone, light, foot, kMossy); }

// Blocks around an upright line, as masons lay them. Each is worn in its own way, and those behind come first.
struct StoneRing {
    double x, y, flat;                   // its middle, and how much narrower it is from north to south
    double radius, deep, low, high;
    int count;
    double turn;                         // of its first joint
};
void lay_ring(Modeller& to, const StoneRing& ring, const Paint& paint, int seed) {
    std::vector<int> order(static_cast<size_t>(ring.count));
    for (int i = 0; i < ring.count; i++) order[static_cast<size_t>(i)] = i;
    const double wide = 2 * kPi / ring.count;
    const auto south = [&](int i) { return std::sin(ring.turn + (i + 0.5) * wide); };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return south(a) < south(b); });
    for (const int i : order) {
        const double from = ring.turn + i * wide, out = ring.radius - 0.7 * chance(i, seed, 21), top = ring.high - 0.6 * chance(i, seed, 22);
        Paint own = paint;
        own.light *= 0.84 + 0.16 * chance(i, seed, 23);
        const int steps = to.is_fine() ? 4 : 2;
        // From its inner edge over the top and down its front
        to.surface(steps, steps + 1, own, [&](double across, double below) {
            const double end = std::min(across, 1 - across), worn = end < 0.05 ? 0.55 : 0, angle = from + wide * (0.02 + 0.96 * across);
            const double far = below < 0.21 ? ring.radius - ring.deep : below < 0.41 ? out - 0.9 - worn : out - worn * 0.7;
            const double high = below < 0.41 ? top - worn : top - 0.8 - worn - (below - 0.6) / 0.4 * (top - 0.8 - worn - ring.low) * (below > 0.59);
            return Vector{ring.x + std::cos(angle) * far, ring.y + std::sin(angle) * far * ring.flat, high};
        });
    }
}

// A stout figure with a mask, two horns and a round stone on its belly
void add_guardian(Modeller& to, int seed) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), pale = stone(Box::kLightStone), hollow = stone(Box::kHollow, 1, 0.9);
    lay_ring(to, {16, 34, 0.76, 15.6, 5, 0, 4.2, 12, 0.13}, body, seed);
    to.turned(16, 34, {{12.6, 3.2}, {12.4, 4.4}, {0.01, 4.5}}, hollow, 0.76);
    lay_ring(to, {16, 34, 0.76, 13.2, 5, 4.2, 8.6, 10, 0.4}, dark, seed + 1);
    to.turned(16, 34, {{10.2, 8}, {11.4, 11}, {12, 16}, {11.4, 22}, {9, 27.5}, {6.8, 30}, {0.01, 30.4}}, dark, 0.72);
    for (const double side : {-1.0, 1.0}) {
        to.ball({16 + side * 10.4, 33.6, 25}, {3.8, 3.6, 4.2}, body);
        to.rod({{{16 + side * 11.6, 34.8, 23.6}, 2.7}, {{16 + side * 13, 38.6, 18}, 2.5}, {{16 + side * 10.2, 42, 14}, 2.4}, {{16 + side * 6.6, 43.2, 14.6}, 2}}, body);
        to.cord(oval({16 + side * 12.6, 38}, 0.4, 0.4, 6), 20, 2.5, dark);
    }
    Modeller belly = to.leaning({16, 41.8, 19.4}, 0.42);
    belly.plate(oval({0, 0}, 5.4, 5.2, 18), {0, 0}, -2, 1, 0.7, dark);
    belly.cord(oval({0, 0}, 5, 4.8, 18), 0.9, 0.8, body);
    belly.ball({0, 0, 1}, {3, 2.9, 1.7}, pale);
    for (const double side : {-1.0, 1.0}) to.ball({16 + side * 5.6, 43.4, 14.8}, {2.3, 1.9, 2}, body);
    to.turned(16, 33.6, {{8.4, 29}, {9.4, 30.4}, {9.2, 32}, {7.4, 33}, {0.01, 33}}, body, 0.76);
    // Its head
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 7.4, 30.6, 45}, 3.3}, {{16 + side * 11.4, 30, 48.6}, 2.7}, {{16 + side * 14, 29.6, 53.4}, 0.8}}, body);
    }
    to.ball({16, 31.6, 41}, {10.6, 8.8, 9.6}, dark);
    Modeller face = to.leaning({16, 38.4, 44.4}, 0.5);
    face.plate(oval({0, 0}, 8.4, 7.8, 22), {0, 0}, -2.5, 1, 0.6, dark);
    face.cord(oval({0, 0}, 8.6, 8, 22), 0.8, 1.75, body);
    face.plate(oval({0, 0}, 6.6, 6, 18), {0, 0}, 0.6, 1.1, 0.3, hollow);
    face.block({-1, -2.6, 0.8}, {1, 1.2, 2.4}, 0.7, body);
    for (const double side : {-1.0, 1.0}) {
        face.block({side * 3.4 - 1.9, -3.9, 0.8}, {side * 3.4 + 1.9, -0.5, 2.3}, 0.8, pale);
        face.block({side * 3.3 - 0.8, -2.9, 2.1}, {side * 3.3 + 0.8, -1.4, 2.5}, 0.3, hollow);
        face.rod({{{side * 0.8, -4.2, 1.6}, 0.6}, {{side * 3.6, -5.2, 1.6}, 0.8}, {{side * 6, -4, 1.4}, 0.5}}, body);
    }
    for (int i = 0; i < 5; i++) {
        const double x = -4.6 + i * 1.95, high = i == seed % 5 ? 1.3 : 2;
        face.block({x, 2.2, 0.8}, {x + 1.5, 2.2 + high, 2}, 0.5, pale);
    }
}

// An old slab. Of its words nobody can read more than a few letters.
void add_grave(Modeller& to, int seed) {
    const Paint body = stone(Box::kStone, 0.92 + 0.08 * chance(seed, 0, 31)), dark = stone(Box::kDarkStone), pale = stone(Box::kLightStone), hollow = stone(Box::kHollow, 1, 0.9);
    const Paint written = painted(Box::kSoot, Matter::kRough, 0.45, 1);  // no moss grows over that
    to.tapered({0.6, 20.4, 31.4, 32, 0}, {1.4, 21, 30.6, 31, 3.8}, 1.1, dark);
    to.block({2.8, 21.6, 3.8}, {29.2, 29.4, 6.2}, 1, body);
    Modeller slab = to.leaning({16, 27.6, 5.6}, 0.18 + 0.16 * chance(seed, 0, 32));
    const Outline kinds[] = {
        mirrored({{-11.6, 0.4}, {-11.8, -12}, {-11.6, -23.2}, {-9.8, -24}, {-8.8, -28}, {-4.8, -30.8}, {0, -31.6}}, 0),
        mirrored({{-11.4, 0.4}, {-11.6, -12}, {-11.6, -21}, {-10.4, -26.4}, {-6.4, -30.2}, {0, -31.4}}, 0),
        {{-11.6, 0.4}, {-11.8, -12}, {-11.6, -23.2}, {-9.8, -24}, {-8.8, -28}, {-4.8, -30.8}, {1.4, -31.2}, {4.4, -26.6}, {8.4, -25}, {11.4, -20.4}, {11.8, -12}, {11.6, 0.4}},  // broken
    };
    slab.plate(softened(kinds[seed % 3], 1), {0, -13}, -5, 0, 1.3, body);
    const Outline arch = mirrored({{-7.8, -4}, {-7.8, -15.4}, {-6.6, -19.6}, {-3.8, -22.4}, {0, -23.4}}, 0);
    slab.plate(arch, {0, -12}, -0.6, 0.16, 0.12, dark);
    slab.cord(arch, 0.1, 0.85, pale);
    if (seed % 3 != 2) slab.ball({0, -27.2, 0}, {1.7, 1.5, 0.9}, pale);
    for (int line = 0; line < 4; line++) {
        for (double x = -5.8 + line % 2; x < 4.6;) {
            const double wide = 1.2 + 3.4 * chance(seed, line * 16 + static_cast<int>(x + 8), 33), to_x = std::min(x + wide, 5.8);
            if (chance(seed, line * 16 + static_cast<int>(x + 8), 34) < 0.78) slab.block({x, -18.6 + line * 3, 0.1}, {to_x, -17.1 + line * 3, 0.34}, 0.12, written);
            x = to_x + 0.9;
        }
    }
    // A crack from one side
    const double side = seed % 2 ? -1 : 1, high = -8 - 8 * chance(seed, 0, 35);
    slab.rod({{{side * 11.4, high, 0}, 0.42}, {{side * 9.2, high + 1.4, 0.1}, 0.34}, {{side * 8.8, high + 4, 0.1}, 0.25}}, hollow);
    to.block({9.4, 28.6, 0}, {22.6, 32, 2.6}, 0.9, body);
}

// One of a row of stones, with a small arch for the rain
void add_kerbstone(Modeller& to, int seed) {
    const double own = 0.86 + 0.14 * chance(seed, 0, 36), low = 0.9 * chance(seed, 0, 37);
    const Paint body = stone(Box::kStone, own), dark = stone(Box::kDarkStone, own), hollow = stone(Box::kHollow, 1, 0.9);
    to.block({0.8, 7.4, 0}, {15.2, 15.8, 3}, 1, dark);
    to.tapered({1.4, 8, 14.6, 15.2, 2.6}, {1.8, 8.2, 14.2, 14.8, 9}, 1, dark);
    to.block({0.7, 7.2, 8.6}, {15.3, 15.6, 12 - low}, 1.7, body, 0.5);
    Modeller front = to.upright({8, 15.4, 0});
    const Outline arch = mirrored({{-3.4, 0}, {-3.4, -3.4}, {-2.4, -5.6}, {0, -6.4}}, 0);
    front.plate(arch, {0, -2.8}, -0.6, 0.5, 0.05, hollow);
    front.rod({{{-3.9, 0, 0.5}, 0.8}, {{-3.7, -3.8, 0.5}, 0.8}, {{0, -7, 0.5}, 0.9}, {{3.7, -3.8, 0.5}, 0.8}, {{3.9, 0, 0.5}, 0.8}}, body);
}

// A post with a ball on it
void add_ball_post(Modeller& to, int) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), pale = stone(Box::kLightStone);
    to.tapered({0.4, 16.4, 15.6, 32, 0}, {1.2, 17, 14.8, 31, 4}, 1, dark);
    to.tapered({2, 17.8, 14, 30.4, 4}, {2.4, 18.2, 13.6, 30, 19.6}, 1.1, dark);
    Modeller front = to.upright({8, 30.1, 0});
    front.plate(softened({{-3.8, -17.4}, {3.8, -17.4}, {3.8, -10}, {0, -5.6}, {-3.8, -10}}, 1), {0, -12.4}, -0.3, 0.9, 0.6, body);
    front.ball({0, -13, 0.8}, {2, 2.3, 1.1}, pale);
    to.block({0.6, 16.6, 19.4}, {15.4, 31.2, 23.2}, 1.4, body);
    to.turned(8, 24, {{5, 23}, {5.4, 24.2}, {3.8, 25.4}, {3.8, 26.2}}, dark);
    to.ball({8, 24, 31}, {5.8, 5.8, 5.8}, body);
}

// Two of these carry the lintel over the way to the square.
void add_gate_post(Modeller& to, int seed) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), pale = stone(Box::kLightStone, 0.9), hollow = stone(Box::kDarkStone, 0.6, 0.9);
    lay_ring(to, {16, 18, 0.80, 15.8, 6, 0, 5, 12, 0.2}, body, seed);
    to.turned(16, 18, {{13.6, 3.6}, {14, 5.4}, {13.2, 7.4}, {11, 8.4}, {9.4, 9.4}}, dark, 0.80);
    // Its shaft with flutes
    to.turned(16, 18, {{8.6, 9}, {8.8, 18}, {9.4, 27}}, hollow, 0.80);
    for (int i = 0; i <= 8; i++) {
        const double angle = kPi * i / 8, x = 16 + std::cos(angle) * 8.8, y = 18 + std::sin(angle) * 8.8 * 0.8;
        to.rod({{{x, y, 9}, 1.45}, {{x, y, 18}, 1.45}, {{16 + (x - 16) * 1.06, 18 + (y - 18) * 1.06, 27}, 1.45}}, body);
    }
    to.turned(16, 18, {{10.4, 26}, {13, 27.4}, {13.8, 29.6}, {13, 31.8}, {10.4, 33}}, body, 0.80);
    to.turned(16, 18, {{9.6, 32}, {9.8, 36}, {12.4, 41}, {14.6, 44}, {14.6, 45}}, dark, 0.80);
    for (int i = 0; i <= 6; i++) {
        const double angle = kPi * i / 6, x = std::cos(angle), y = std::sin(angle) * 0.8;
        to.rod({{{16 + x * 10, 18 + y * 10, 34}, 1.1}, {{16 + x * 12.4, 18 + y * 12.4, 39}, 1.9}, {{16 + x * 15, 18 + y * 15, 43.6}, 1.2}}, pale);
    }
}

// The lintel, of three old blocks. Its picture is the left half of it, and the room has the mirrored one beside that.
void add_lintel(Modeller& to, int) {
    const Paint body = stone(Box::kStone, 0.84), pale = stone(Box::kLightStone, 0.9), dark = stone(Box::kDarkStone), hollow = stone(Box::kHollow, 1, 0.9);
    constexpr double kFoot = 56, kLow = 44.6;  // the foot of the columns, and how high they are
    to.tapered({1.6, kFoot - 26, 94.4, kFoot - 3, kLow}, {2.6, kFoot - 25, 93.4, kFoot - 4, kLow + 4.4}, 1, dark);
    const auto block = [&](double left, double right, double back, double front, double high) {
        to.block({left, kFoot + back, kLow + 4}, {right, kFoot + front, kLow + high}, 2.4, body, 1);
        // Two slabs lie on it, and one of them has sunk.
        for (int i = 0; i < 2; i++) {
            const double wide = (right - left - 5) / 2, x = left + 2.5 + i * wide, own = chance(static_cast<int>(left) + i, 0, 38), low = kLow + high + 0.3;
            Paint one = body;
            one.light *= 0.92 + 0.10 * own;
            to.block({x + 0.25, kFoot + back + 3 + own, low - 0.6}, {x + wide - 0.25, kFoot + front - 2.8 - own, low + 0.3 + 0.6 * own}, 0.7, one, 0.5);
        }
    };
    block(0.4, 33.4, -26, -2, 15.4);
    block(62.8, 95.6, -26, -2, 14.8);
    block(32, 64.2, -28, -1, 17.6);
    Modeller front = to.upright({0, kFoot - 2, kLow});
    for (const double x : {8.0, 17.0, 26.0, 70.0, 79.0, 88.0}) {
        front.ball({x, -9.6, 0}, {2.5, 2.7, 1.1}, dark);
        front.ball({x, -9.6, 0.7}, {1.3, 1.4, 0.7}, pale);
    }
    front.plate(rounded(38, -14.4, 58.2, -6.6, 2), {48, -10.4}, 0.6, 1.8, 0.6, dark);
    front.ball({48.1, -10.4, 1.6}, {3, 2.8, 1.2}, pale);
    for (const double side : {-1.0, 1.0}) front.rod({{{48.1 + side * 4, -10.4, 1.8}, 0.7}, {{48.1 + side * 6, -12, 1.8}, 0.8}, {{48.1 + side * 8, -10, 1.8}, 0.5}}, body);
    front.rod({{{30, -14.6, 0.1}, 0.4}, {{28.6, -11, 0.1}, 0.35}, {{29.6, -8.4, 0.1}, 0.3}, {{28.4, -5, 0.1}, 0.25}}, hollow);
}

// A cock of old copper that turns over its pedestal
void add_weathercock(Modeller& to, int) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), pale = stone(Box::kLightStone);
    const Paint red = painted(Box::kRust, Matter::kIron), rust = painted(Box::kRust, Matter::kIron, 0.8), copper = painted(Box::kCopper, Matter::kIron);
    const Paint rose = painted(Box::kRose, Matter::kIron), iron = painted(Box::kSoot, Matter::kIron, 1, 0.9);
    to.tapered({0.6, 33.4, 31.4, 55.6, 0}, {1.8, 34.4, 30.2, 54.4, 3.6}, 1.1, dark);
    to.tapered({3.4, 35.6, 28.6, 53, 3.4}, {4.2, 36.4, 27.8, 52.4, 13.6}, 1.4, dark);
    Modeller front = to.upright({0, 52.6, 0});
    for (int i = 0; i < 5; i++) front.block({6.5 + i * 4, -11.8, -0.3}, {9.5 + i * 4, -9.4, 0.9}, 0.6, body);
    front.block({6, -7.6, -0.4}, {26, -6.2, 0.6}, 0.5, body);
    for (const double x : {4.4, 27.6}) to.turned(x, 52, {{2.8, 3.2}, {2.2, 5.4}, {1.8, 9}, {2.4, 12.6}, {2.8, 13.8}}, body);
    to.block({1.6, 34, 13.4}, {30.4, 54.8, 17}, 1.5, body);
    to.block({5, 36.8, 16.8}, {27, 52, 18}, 1.1, pale);
    to.turned(16, 44, {{7.6, 17.6}, {7.8, 19.2}, {6.4, 20.4}, {5, 20.6}, {4.4, 23}, {2.4, 24.4}, {1.4, 24.6}}, dark, 0.8);
    to.rod({{{16, 44, 23}, 1.15}, {{16, 44, 40}, 0.9}}, iron);
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16, 44, 31}, 0.45}, {{16 + side * 7.6, 44, 31}, 0.45}}, iron);
        to.ball({16 + side * 8.2, 44, 31}, {1.3, 1.3, 1.3}, copper);
    }
    to.ball({16, 44, 31}, {1.7, 1.7, 1.7}, rose);
    // It looks to the west.
    Modeller bird = to.leaning({16, 44, 40}, 0.34);
    constexpr struct {
        Dot from, over, end;
        double thick;
        bool light;
    } kTail[] = {{{1, -11}, {3.4, -17}, {7.4, -20.4}, 1.6, true}, {{1.6, -10}, {5, -15}, {9, -16.4}, 1.6, false}, {{2, -9}, {5.6, -11.8}, {9.4, -11.6}, 1.5, true}, {{1.6, -7.6}, {4.8, -8.2}, {8, -6.6}, 1.3, false}};
    for (const auto& feather : kTail) {
        bird.rod({{{feather.from.x, feather.from.y, 0}, feather.thick}, {{feather.over.x, feather.over.y, 0.2}, feather.thick}, {{feather.end.x, feather.end.y, 0}, 0.5}}, feather.light ? copper : red);
    }
    const Outline shape = softened({{-10.6, -12.6}, {-8.6, -16.4}, {-5, -16.6}, {-2.6, -12.8}, {2, -13}, {4, -10.4}, {1.4, -5.6}, {-3, -2.8}, {-7, -4.4}, {-10, -8.4}}, 2);
    bird.plate(shape, {-4, -9.4}, -1.4, 1.4, 1.2, red, 1.2);
    bird.rod({{{-4.6, -10.6, 2}, 1.1}, {{-1.4, -8.6, 2.6}, 1.9}, {{3, -9.6, 1.8}, 0.6}}, copper);
    bird.rod({{{-4.2, -8.4, 2}, 0.9}, {{-1.4, -6.6, 2.4}, 1.4}, {{2.2, -7.2, 1.6}, 0.5}}, rust);
    bird.ball({-8.8, -16, 0}, {3.2, 3, 2.1}, red);
    for (const Dot& at : {Dot{-10.8, -18.6}, {-8.8, -19.6}, {-6.6, -18.8}}) bird.ball({at.x, at.y, 0}, {1.2, 1.5, 0.9}, copper);
    bird.rod({{{-11, -15.8, 0}, 1.1}, {{-14.4, -14.4, 0}, 0.25}}, copper);
    bird.ball({-11, -12.6, 0.2}, {1, 1.7, 0.9}, rose);
    bird.ball({-9.6, -16.4, 1.7}, {0.8, 0.8, 0.6}, rose);
    bird.rod({{{-1, -3.4, 0}, 0.9}, {{0, 0.4, 0}, 0.9}}, copper);
}

constexpr VillageBody kBodies[] = {{36, 87, add_guardian, 16, 36, 19, 13, true}, {46, 85, add_grave, 16, 27, 17, 8, false}, {48, 89, add_kerbstone, 8, 12.5, 9, 5.5, false},
                                   {34, 89, add_ball_post, 8, 25, 10, 9.5, false}, {30, 89, add_gate_post, 16, 20, 19, 14, true}, {30, 86, add_lintel, 0, 0, 0, 0, false},
                                   {40, 86, add_weathercock, 16, 46, 18, 13, false}};

}  // namespace

const VillageBody* find_stone_body(int column, int row) {
    for (const VillageBody& one : kBodies) {
        if (one.column == column && one.row == row) return &one;
    }
    return nullptr;
}

const VillageBody* find_village_body(int column, int row) {
    for (const auto find : {find_stone_body, find_wooden_body, find_table, find_bed, find_shelf, find_stove, find_heavy}) {
        if (const VillageBody* const body = find(column, row)) return body;
    }
    return nullptr;
}

}  // namespace beyond
