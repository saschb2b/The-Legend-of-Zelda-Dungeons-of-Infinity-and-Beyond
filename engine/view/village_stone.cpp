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

// Green as in the game's drawings, like copper on an old roof. Moss grows only where it is damp.
Paint stone(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kStone, light, foot); }
Paint damp(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kStone, light, 0.75, kMossy); }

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

// An idol that sits in a basin of two courses, whose upper rim is light. Its helmet is a broad ring with a pointed ear at both corners, out of which
// a face looks with square eyes and a row of teeth. Its shoulders fall away to the sides, and it holds its fists to its belly, where a stone shines.
void add_idol(Modeller& to, int seed) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), light = stone(Box::kLightStone), pale = stone(Box::kPaleStone), hollow = stone(Box::kHollow, 1, 0.9);
    constexpr double kFlat = 0.74, kSide[] = {-1, 1};
    lay_ring(to, {16, 34, kFlat, 15.9, 5, 0, 6, 10, 0.4 * kPi}, damp(Box::kStone), seed);
    lay_ring(to, {16, 34, kFlat, 15.4, 4.4, 5.4, 12.8, 10, 0.4 * kPi}, light, seed + 1);
    std::vector<Modeller::Knot> rim;
    for (int i = 0; i <= 14; i++) {
        const double angle = kPi * (1.06 - 1.12 * i / 14);
        rim.push_back({{16 + std::cos(angle) * 14.2, 34 + std::sin(angle) * 14.2 * kFlat, 12.7}, 1.25});
    }
    to.turned(16, 34, {{12.4, 9.4}, {12.2, 10}, {0.01, 10.1}}, hollow, kFlat);
    to.rod(rim, pale);
    to.turned(16, 32.6, {{10.6, 9.6}, {10.8, 16}, {10.2, 23}, {8.4, 28}}, dark, kFlat);
    for (const double side : kSide) {
        // Its arm goes straight down beside it and comes forward over the rim.
        to.rod({{{16 + side * 12.6, 33.6, 25.4}, 2.9}, {{16 + side * 13.2, 35, 19}, 2.7}, {{16 + side * 12.4, 37.4, 16}, 2.6}, {{16 + side * 10.2, 39.4, 16.4}, 2.3}}, light);
        to.rod({{{16 + side * 8, 33.4, 31.6}, 3.2}, {{16 + side * 12.4, 34.6, 28.4}, 3.3}, {{16 + side * 14.6, 35.4, 24}, 1.3}}, body);
    }
    // Between its fists there is a dark panel with a star, and below that a row of small teeth.
    Modeller belly = to.upright({16, 40.4, 19});
    belly.plate(rounded(-5.6, -6, 5.6, 5.6, 1.4), {0, 0}, -3, 0.4, 0.6, body);
    belly.plate(rounded(-4.2, -4.8, 4.2, 3.2, 1), {0, -0.8}, 0.2, 0.7, 0.1, dark);
    belly.rock({{0, -4.6}, {1.2, -2}, {3.8, -0.8}, {1.2, 0.4}, {0, 3}, {-1.2, 0.4}, {-3.8, -0.8}, {-1.2, -2}}, {0, -0.8, 2.4}, 0.5, 0.9, pale);
    for (int i = 0; i < 5; i++) belly.block({-4.9 + i * 2, 3.6, 0}, {-3.4 + i * 2, 5.4, 1.3}, 0.3, i % 2 ? body : light);
    for (const double side : kSide) {
        to.block({16 + side * 8.8 - 2.8, 37.6, 14}, {16 + side * 8.8 + 2.8, 42.4, 23}, 1.7, body);
        Modeller fist = to.upright({16 + side * 8.8, 42.4, 18.6});
        fist.plate(rounded(-1.5, -2.8, 1.5, -0.2, 0.6), {0, -1.5}, -0.3, 0.25, 0.05, hollow);
        fist.rod({{{-2.2, 0.6, 0}, 0.8}, {{-1.2, 1.9, 0.3}, 1}, {{1.2, 1.9, 0.3}, 1}, {{2.2, 0.6, 0}, 0.8}}, light);
    }
    to.turned(16, 33.4, {{6, 25}, {8, 29}, {10.4, 34}}, dark, 0.8);
    Modeller head = to.leaning({16, 37.8, 41.6}, 0.36);
    const Outline helmet = softened(mirrored({{-6.4, 10.2}, {-10.6, 5}, {-11.6, -3}, {-9.6, -8.6}, {-5.4, -11}}, 0));
    for (const double side : kSide) {
        const Outline ear = side < 0 ? Outline{{-14.6, -13.6}, {-6.2, -11.2}, {-9.8, -2.6}, {-12.8, 1.6}} : Outline{{12.8, 1.6}, {9.8, -2.6}, {6.2, -11.2}, {14.6, -13.6}};
        head.plate(ear, {side * 10.8, -6.8}, -7, -2.6, 1, light);
        const Outline inner = side < 0 ? Outline{{-13, -10.6}, {-9.6, -8.8}, {-11, -3.6}, {-12.4, -1.4}} : Outline{{12.4, -1.4}, {11, -3.6}, {9.6, -8.8}, {13, -10.6}};
        head.plate(inner, {side * 11.4, -6.4}, -3, -2.3, 0.1, dark);
    }
    head.plate(helmet, {0, -0.6}, -7.6, -0.8, 1.8, body);
    head.plate(oval({0, 0}, 9.2, 9, 22), {0, 0}, -3.4, 0.6, 0.8, light);
    head.cord(oval({0, 0}, 8.7, 8.5, 22), 0.5, 1.7, pale);
    head.plate(oval({0, 0}, 7, 6.8, 18), {0, 0}, 0, 0.8, 0.1, hollow);
    head.plate(oval({0, 0.1}, 6.2, 6, 18), {0, 0}, 0.4, 1.1, 0.4, dark);
    for (const double side : kSide) {
        head.block({side * 3 - 1.9, -4, 0.8}, {side * 3 + 1.9, -0.4, 2.1}, 0.5, pale);
        head.block({side * 2.9 - 0.85, -3, 1.6}, {side * 2.9 + 0.85, -1.3, 2.35}, 0.2, hollow);
    }
    for (int i = 0; i < 4; i++) {
        const double x = -4.6 + i * 2.4, high = i == seed % 4 ? 1.8 : 2.6;  // one of them is broken
        head.block({x, 1.5, 1}, {x + 1.9, 1.5 + high, 2.1}, 0.4, pale);
    }
}

// An old slab in a broad frame, on a foot with an opening. Of its words nobody can read more than a few letters.
void add_grave(Modeller& to, int seed) {
    const double own = 0.94 + 0.06 * chance(seed, 0, 31);
    const Paint body = stone(Box::kStone, own), dark = stone(Box::kDarkStone, own), light = stone(Box::kLightStone, own), pale = stone(Box::kPaleStone, own), hollow = stone(Box::kHollow, 1, 0.9);
    const Paint written = painted(Box::kHollow, Matter::kRough, 0.7, 1);
    to.tapered({0.4, 19.6, 31.6, 32, 0}, {0.9, 20, 31.1, 31.4, 3.4}, 0.9, damp(Box::kStone, own));
    to.block({1.2, 20.4, 3.2}, {30.8, 30.4, 5.4}, 0.8, light);
    // The frame behind the slab, whose shoulders one sees on both sides
    const double leans = 0.13 + 0.05 * chance(seed, 0, 32);
    Modeller back = to.leaning({16, 26.4, 4.6}, leans);
    back.plate(softened({{-14.9, 0}, {-15, -13}, {-14.9, -25.4}, {-13.4, -27}, {13.4, -27}, {14.9, -25.4}, {15, -13}, {14.9, 0}}, 1), {0, -13}, -4.6, 0, 1, body);
    for (const double side : {-1.0, 1.0}) back.rod({{{side * 13.6, -1.4, 0.2}, 0.8}, {{side * 13.7, -24.6, 0.2}, 0.8}}, light);
    Modeller slab = to.leaning({16, 28.4, 4.8}, leans);
    const Outline whole = mirrored({{-12.3, 0.2}, {-12.3, -12}, {-12.2, -22.4}, {-10.6, -26.4}, {-6.4, -29.4}, {0, -30.4}}, 0);
    const Outline broken = {{-12.3, 0.2}, {-12.3, -12}, {-12.2, -22.4}, {-10.6, -26.4}, {-6.4, -29.4}, {1.6, -30}, {4.6, -26.6}, {8.8, -25.6}, {11.6, -21.6}, {12.3, -12}, {12.3, 0.2}};
    slab.plate(softened(seed % 3 == 2 ? broken : whole, 1), {0, -13}, -3, 0, 1.2, body);
    // An arch of light stone around the field with the words
    const Outline arch = mirrored({{-9.4, -2.4}, {-9.4, -13}, {-8.4, -17.4}, {-5, -20.6}, {0, -21.8}}, 0);
    slab.plate(arch, {0, -11}, -0.6, 0.2, 0.1, dark);
    slab.cord(arch, 0.2, 1.05, pale);
    if (seed % 3 != 2) {
        for (const double x : {-7.6, 0.0, 7.6}) slab.ball({x, x == 0 ? -26.4 : -23.6, 0}, {1.3, 1.2, 0.8}, x == 0 ? pale : light);
    }
    for (int line = 0; line < 5; line++) {
        for (double x = -6.8 + line % 2; x < 6;) {
            const double wide = 0.9 + 2.2 * chance(seed, line * 16 + static_cast<int>(x + 8), 33), to_x = std::min(x + wide, 6.8);
            if (chance(seed, line * 16 + static_cast<int>(x + 8), 34) < 0.84) slab.block({x, -17.4 + line * 2.7, 0.1}, {to_x, -16 + line * 2.7, 0.42}, 0.12, written);
            x = to_x + 0.8;
        }
    }
    // A crack from one side
    const double side = seed % 2 ? -1 : 1, high = -8 - 8 * chance(seed, 0, 35);
    slab.rod({{{side * 12, high, 0}, 0.36}, {{side * 10.6, high + 1.4, 0.1}, 0.3}, {{side * 10.4, high + 3.4, 0.1}, 0.2}}, hollow);
    // The step before it, with the opening
    to.block({7.2, 27.4, 0}, {24.8, 32.4, 7.4}, 1, light);
    Modeller front = to.upright({16, 32.4, 0});
    front.plate(softened({{-6.2, 0}, {-6.2, -3.6}, {-5, -5.4}, {5, -5.4}, {6.2, -3.6}, {6.2, 0}}, 1), {0, -2.4}, -0.4, 0.25, 0.05, hollow);
    front.plate(rounded(-4.6, -3.6, 4.6, 0, 0.8), {0, -1.8}, 0, 0.5, 0.1, dark);
}

// One of a row of stones, with a light edge and a small arch for the rain
void add_kerbstone(Modeller& to, int seed) {
    const double own = 0.92 + 0.08 * chance(seed, 0, 36), low = 0.9 * chance(seed, 0, 37);
    const Paint body = stone(Box::kStone, own), dark = stone(Box::kDarkStone, own), light = stone(Box::kLightStone, own), hollow = stone(Box::kHollow, 1, 0.9);
    to.block({0.6, 7.4, 0}, {15.4, 15.9, 2.6}, 0.9, damp(Box::kDarkStone, own));
    to.tapered({1.2, 8, 14.8, 15.3, 2.2}, {1.4, 8.1, 14.6, 15, 9}, 0.9, dark);
    to.block({0.5, 7, 8.4}, {15.5, 15.7, 12 - low}, 1.5, body, 0.4);
    to.rod({{{1.6, 15, 11 - low}, 1.15}, {{14.4, 15, 11 - low}, 1.15}}, light);
    Modeller front = to.upright({8, 15.5, 0});
    const Outline arch = mirrored({{-3.4, 0}, {-3.4, -3.4}, {-2.4, -5.6}, {0, -6.4}}, 0);
    front.plate(arch, {0, -2.8}, -0.6, 0.4, 0.05, hollow);
    front.rod({{{-3.9, 0, 0.4}, 0.8}, {{-3.7, -3.8, 0.4}, 0.8}, {{0, -7, 0.4}, 0.9}, {{3.7, -3.8, 0.4}, 0.8}, {{3.9, 0, 0.4}, 0.8}}, body);
}

// A post that holds a ball between two cheeks
void add_ball_post(Modeller& to, int) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), light = stone(Box::kLightStone), pale = stone(Box::kPaleStone), hollow = stone(Box::kHollow, 1, 0.9);
    to.tapered({0.4, 16.4, 15.6, 32, 0}, {1.2, 17, 14.8, 31, 3.4}, 0.9, damp(Box::kStone));
    to.tapered({1.8, 17.6, 14.2, 30.6, 3.2}, {2.2, 18, 13.8, 30.2, 13}, 1, dark);
    Modeller front = to.upright({8, 30.4, 0});
    front.ball({0, -7.6, 0}, {2.7, 2.7, 1.5}, light);
    for (const double x : {-4.4, 4.4}) front.ball({x, -9.4, 0}, {1.2, 1.3, 0.9}, body);
    to.block({0.5, 16.4, 12.6}, {15.5, 31.4, 17}, 1.2, body);
    to.rod({{{1.8, 30.6, 16.2}, 1}, {{14.2, 30.6, 16.2}, 1}}, light);
    to.block({3.4, 18.4, 16.6}, {12.6, 29, 17.4}, 0.3, hollow);
    for (const double x : {0.8, 12.2}) to.block({x, 17.6, 16}, {x + 3, 29.6, 25.4}, 1.1, body);
    to.ball({8, 23.8, 24.4}, {5.9, 5.9, 6.2}, light);
    to.ball({7.2, 23.2, 28.6}, {2.3, 2.2, 1.6}, pale);
}

// Two of these carry the lintel over the way to the square.
void add_gate_post(Modeller& to, int seed) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), pale = stone(Box::kPaleStone), hollow = stone(Box::kDarkStone, 0.6, 0.9);
    lay_ring(to, {16, 18, 0.80, 15.8, 6, 0, 5, 12, 0.2}, damp(Box::kStone), seed);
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
    // Many hands have made it smooth, so it is the lightest stone of the village, and no vein runs over its fields.
    const auto smooth = [](PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kBone, light); };
    const Paint body = stone(Box::kStone), light = smooth(Box::kLightStone, 0.86), pale = smooth(Box::kPaleStone), dark = stone(Box::kDarkStone), hollow = stone(Box::kHollow, 1, 0.9);
    constexpr double kFoot = 56, kLow = 44.6;  // the foot of the columns, and how high they are
    to.tapered({1.6, kFoot - 26, 94.4, kFoot - 3, kLow}, {2.6, kFoot - 25, 93.4, kFoot - 4, kLow + 4.4}, 1, dark);
    const auto block = [&](double left, double right, double back, double front, double high) {
        to.block({left, kFoot + back, kLow + 4}, {right, kFoot + front, kLow + high}, 2.4, pale);
        // A field on it that is worn hollow in a broad light edge
        to.block({left + 4, kFoot + back + 4, kLow + high - 0.4}, {right - 4, kFoot + front - 3.6, kLow + high + 0.4}, 0.4, light);
    };
    // Each of the outer ones has a crest of three lobes behind.
    for (const double middle : {17.0, 79.0}) {
        for (const double side : {-1.0, 1.0, 0.0}) to.ball({middle + side * 6.4, kFoot - 25.4, kLow + 15}, {4.4, 1.9, side == 0 ? 4.4 : 3.2}, pale);
        to.rod({{{middle - 3.4, kFoot - 23.4, kLow + 16.4}, 0.5}, {{middle + 3.4, kFoot - 23.4, kLow + 16.4}, 0.5}}, body);
    }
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
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone), pale = stone(Box::kPaleStone), light = stone(Box::kLightStone);
    const Paint red = painted(Box::kRust, Matter::kIron), rust = painted(Box::kRust, Matter::kIron, 0.8), copper = painted(Box::kCopper, Matter::kIron);
    const Paint rose = painted(Box::kRose, Matter::kIron), iron = painted(Box::kSoot, Matter::kIron, 1, 0.9);
    to.tapered({0.6, 33.4, 31.4, 55.6, 0}, {1.8, 34.4, 30.2, 54.4, 3.6}, 1.1, dark);
    to.tapered({3.4, 35.6, 28.6, 53, 3.4}, {4.2, 36.4, 27.8, 52.4, 13.6}, 1.4, dark);
    Modeller front = to.upright({0, 52.6, 0});
    for (int i = 0; i < 5; i++) front.block({6.5 + i * 4, -11.8, -0.3}, {9.5 + i * 4, -9.4, 0.9}, 0.6, body);
    front.block({6, -7.6, -0.4}, {26, -6.2, 0.6}, 0.5, body);
    for (const double x : {4.4, 27.6}) to.turned(x, 52, {{2.8, 3.2}, {2.2, 5.4}, {1.8, 9}, {2.4, 12.6}, {2.8, 13.8}}, body);
    to.block({1.6, 34, 13.4}, {30.4, 54.8, 17}, 1.5, light);
    to.block({5, 36.8, 16.8}, {27, 52, 18}, 1.1, pale);
    to.turned(16, 44.4, {{9.4, 17.8}, {9.2, 18.2}, {0.01, 18.3}}, body, 0.72);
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

constexpr VillageBody kBodies[] = {{36, 87, add_idol, 16, 36, 19, 13, true}, {46, 85, add_grave, 16, 27, 17, 8, false}, {48, 89, add_kerbstone, 8, 12.5, 9, 5.5, false},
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
