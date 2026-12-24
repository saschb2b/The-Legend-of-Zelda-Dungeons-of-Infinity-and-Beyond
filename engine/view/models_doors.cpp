// The frames of a dungeon's doors (door_frames.h). Several kinds of dungeon share a form, each in the tones of its own drawing.
#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/chance.h"
#include "view/door_frames.h"
#include "view/paint_box.h"
#include "view/posts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct Tones {
    Paint dark, shade, mid, light, gem, shine;
    Paint edge = {};  // between the last two of the stones
};

enum class Over : uint8_t { kJewels, kGrille, kArches, kWaves, kEyes, kLog, kClaws, kLeaves, kTimbers, kRocks, kPegs, kSign, kBroken };
enum class Beside : uint8_t { kPile, kQuoins, kBones, kStakes, kSquared, kBoulders, kRagged };

constexpr double kWide = 32, kMiddle = 16;
constexpr double kFromMiddle = 12;  // to the middle of a pier
constexpr double kLintel = 22.6;    // where it begins, over the floor

// --- Lintels: 32 wide, 10 down, and 3 out of the wall ------------------------------------------------------------------------------------

constexpr double kDown = 10, kOut = 3;

void add_stone(Modeller& to, const Paint& paint) { to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown, kOut}, 1, paint); }
// The slab that lies on it
void add_ledge(Modeller& to, const Paint& paint) { to.block({-1.4, -0.5, -kOut}, {kWide + 1.4, 1.9, kOut + 1.4}, 0.8, paint); }

// The pale moulding of the wall bends down at both ends, and hangs lower in the middle. In its three hollows there are gems.
void add_jewels(Modeller& to, const Tones& tones) {
    Paint gem = tones.gem, deep = tones.gem, shine = tones.shine;
    gem.matter = deep.matter = shine.matter = Matter::kCrystal;
    deep.light = 0.7;
    add_stone(to, tones.dark);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.ball(at(9.7, 5.6, 2.8), {2.3, 1.5, 1.5}, deep);
        to.ball(at(9.7 + side * 0.7, 5, 4.1), {0.7, 0.4, 0.25}, shine);
        to.rod({{at(12.8, 7.9, 3.1), 0.7}, {at(9.6, 8.5, 3.6), 0.95}, {at(6.4, 7.8, 3.3), 0.7}}, tones.edge);
        to.rod({{at(6.4, 3.9, 3.2), 0.8}, {at(9.6, 3, 3.7), 0.9}, {at(12.6, 3.6, 3.7), 0.9}}, tones.edge);
        to.rod({{at(14.8, 8.8, 2.8), 0.7}, {at(14.9, 5.6, 3.6), 1.25}, {at(13.4, 2.9, 4), 1.4}, {at(9.6, 1.9, 4), 1.2}, {at(6.6, 1.9, 3.8), 0.9}}, tones.light);
    }
    const auto cut = [](double more) {
        return Outline{{12.6, 3.4 - more}, {19.4, 3.4 - more}, {20.9 + more, 4.9}, {20.9 + more, 6.7}, {19.4, 8.2 + more}, {12.6, 8.2 + more}, {11.1 - more, 6.7}, {11.1 - more, 4.9}};
    };
    to.plate(cut(1.5), {kMiddle, 5.8}, 1, 3.9, 0.6, tones.mid);
    to.cord(cut(0.9), 4, 0.75, tones.edge);
    to.plate(cut(0.1), {kMiddle, 5.8}, 3.4, 4.7, 1.2, gem, 0.4);
    to.ball({14.6, 4.7, 4.9}, {1.7, 0.6, 0.3}, shine);
    add_ledge(to, tones.light);
}

// Bars behind a plate whose corners are cut
void add_grille(Modeller& to, const Tones& tones) {
    add_stone(to, tones.shade);
    const auto plate = [](double less) {
        return Outline{{6, 2.6 + less}, {26, 2.6 + less}, {30.6 - less * 1.4, 5.1}, {30.6 - less * 1.4, 6.9}, {26, 9.4 - less}, {6, 9.4 - less}, {1.4 + less * 1.4, 6.9}, {1.4 + less * 1.4, 5.1}};
    };
    to.plate(plate(0), {kMiddle, 6}, 2.6, 4, 0.7, tones.light);
    to.plate(plate(1.2), {kMiddle, 6}, 3.8, 4.05, 0.2, tones.dark);
    for (int i = 0; i < 9; i++) {
        const double x = 5.6 + i * 2.6, half = i == 0 || i == 8 ? 1.2 : 2;
        to.rod({{{x, 6 - half, 4.2}, 0.75}, {{x, 6 + half, 4.2}, 0.75}}, tones.mid);
    }
    add_ledge(to, tones.mid);
}

// A row of arches on knobs
void add_arches(Modeller& to, const Tones& tones) {
    add_stone(to, tones.shade);
    constexpr double kArch = 8, kFoot = 9;
    for (double x = kArch / 2; x < kWide; x += kArch) {
        Outline hollow{{x - 3, kFoot}};
        for (int i = 0; i <= 8; i++) {
            const double angle = i / 8.0 * 3.14159265;
            hollow.push_back({x - std::cos(angle) * 3, 6.2 - std::sin(angle) * 3});
        }
        hollow.push_back({x + 3, kFoot});
        to.plate(hollow, {x, 6.4}, 2.8, 3.05, 0.3, tones.dark);
        to.rod({{{x - 3.3, kFoot, 3.3}, 0.9}, {{x - 2.9, 5.2, 3.5}, 0.9}, {{x, 3, 3.6}, 1}, {{x + 2.9, 5.2, 3.5}, 0.9}, {{x + 3.3, kFoot, 3.3}, 0.9}}, tones.light);
    }
    for (double x = 0; x <= kWide; x += kArch) to.ball({std::clamp(x, 0.8, kWide - 0.8), 8.6, 3.4}, {1.5, 1.5, 1.4}, tones.light);
    add_ledge(to, tones.mid);
}

// The wavy crown of the temple's walls goes on over a door (wall_fringes.cpp).
void add_waves(Modeller& to, const Tones& tones) {
    constexpr double kWave = 8, kRound = 2.8;
    to.block({-0.4, -0.3, -kOut}, {kWide + 0.4, 8, 1.4}, 0.6, tones.mid);
    const auto wave = [&](double x, double foot) {
        Outline outline{{x - kWave / 2, -0.4}, {x + kWave / 2, -0.4}};
        const int pieces = to.is_fine() ? 8 : 4;
        for (int i = 0; i <= pieces; i++) {
            const double angle = i * 3.14159265 / pieces;
            outline.push_back({x + std::cos(angle) * kWave / 2, foot - kRound + std::sin(angle) * kRound});
        }
        return outline;
    };
    const auto row = [&](double foot, double out, const Paint& paint) {
        for (double x = kWave / 2; x < kWide; x += kWave) to.plate(wave(x, foot), {x, foot * 0.45}, 0.8, out, 0.9, paint, 1.1);
    };
    row(11.6, 2.2, tones.edge);
    row(8, 3.4, tones.light);
}

// The crown of the wall goes on over a door: two of its blocks, each with a square eye (wall_friezes.cpp).
void add_eyes(Modeller& to, const Tones& tones) {
    constexpr double kBlock = 16, kGround = 1.6;
    to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown, kGround}, 0.8, tones.shade);
    for (const double x : {kBlock * 0.5, kBlock * 1.5}) {
        for (const double side : {-1.0, 1.0}) {
            to.block({x + side * 4.9 - 0.9, 4.6, 0}, {x + side * 4.9 + 0.9, 8, kGround + 1}, 0.4, tones.mid);
            to.block({x + side * 7 - 0.9, 1.6, 0}, {x + side * 7 + 0.9, kDown, kGround + 1.6}, 0.5, tones.edge);
        }
        to.plate(rounded(x - 3, 3.5, x + 3, 9, 1.2), {x, 6.25}, 0, kGround + 1.7, 0.6, tones.edge);
        to.plate(rounded(x - 1.4, 5, x + 1.4, 7.5, 0.4), {x, 6.25}, kGround + 1.5, kGround + 1.75, 0.1, tones.dark);
    }
    to.block({-1.2, -0.5, -kOut}, {kWide + 1.2, 2, kOut + 1.4}, 0.7, tones.light);
}

// Two claws beside a gem that a pale ring holds. It cuts into the pale edge above.
void add_claws(Modeller& to, const Tones& tones) {
    Paint gem = tones.gem, shine = tones.shine;
    gem.matter = shine.matter = Matter::kCrystal;
    add_stone(to, tones.mid);
    to.plate({{7.6, 1.6}, {24.4, 1.6}, {28.4, 5.6}, {28.8, 10}, {3.2, 10}, {3.6, 5.6}}, {kMiddle, 6.4}, 2.6, 3.05, 0.2, tones.dark);
    add_ledge(to, tones.light);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.rod({{at(5.4, 9.6, 3), 1.7}, {at(7.6, 7.8, 4), 2}, {at(8.7, 4.8, 4.8), 1.5}, {at(7.6, 1.8, 5.2), 0.35}}, tones.mid);
        to.rod({{at(6.8, 7.6, 5.7), 0.4}, {at(7.8, 5.2, 6.1), 0.65}, {at(7.5, 2.6, 5.7), 0.3}}, tones.light);
    }
    to.plate(oval({kMiddle, 4}, 4, 4.2, 18), {kMiddle, 4}, 2.6, 4.7, 0.5, tones.dark);
    to.cord(oval({kMiddle, 4}, 3.7, 3.9, 18), 4.8, 0.9, tones.light);
    to.ball({kMiddle, 4, 4.4}, {2.9, 3, 2.2}, gem);
    to.ball({kMiddle - 0.9, 2.9, 6.2}, {0.9, 0.6, 0.35}, shine);
}

// Leaves of stone hang down below a broad pale ledge. The one in the middle is the widest.
void add_leaves(Modeller& to, const Tones& tones) {
    struct Leaf { double middle, half; };
    constexpr Leaf kLeaves[] = {{0.9, 2.1}, {5.5, 1.9}, {10, 1.9}, {kMiddle, 3.9}, {22, 1.9}, {26.5, 1.9}, {31.1, 2.1}};
    to.block({-0.2, 0, -kOut}, {kWide + 0.2, kDown - 0.6, 1.2}, 0.6, tones.dark);
    to.block({-0.4, 3.4, -kOut}, {kWide + 0.4, 5.6, 2.2}, 0.6, tones.shade);
    for (const Leaf& leaf : kLeaves) {
        const double left = leaf.middle - leaf.half, right = leaf.middle + leaf.half, cut = leaf.half * 0.45;
        to.plate({{left, 5}, {right, 5}, {right, 8.2}, {right - cut, 9.7}, {left + cut, 9.7}, {left, 8.2}}, {leaf.middle, 7}, 0.8, 3.1, 0.7, tones.mid, 0.6);
    }
    to.block({-1.4, -0.5, -kOut}, {kWide + 1.4, 3.4, kOut + 1.4}, 1, tones.light);
}

// Two boards one above the other, held by iron
void add_timbers(Modeller& to, const Tones& tones, bool has_iron) {
    Paint iron = tones.gem, bolt = tones.shine;
    iron.matter = bolt.matter = Matter::kIron;
    to.block({-0.2, 5.2, -kOut}, {kWide + 0.2, kDown + 0.2, 2.8}, 0.8, tones.mid);
    to.block({-1.2, -0.2, -kOut}, {kWide + 1.2, 5.4, 3.6}, 0.9, tones.mid);
    for (const double y : {1.6, 3.4, 7.8}) to.block({1.2, y, y < 5 ? 3.5 : 2.7}, {kWide - 1.2, y + 0.45, y < 5 ? 3.7 : 2.9}, 0.2, tones.shade);
    if (!has_iron) iron = bolt = tones.shade;
    for (const double x : {5.6, 23.6}) {
        to.block({x, -0.5, 2.6}, {x + 2.8, kDown + 0.4, 4.2}, 0.5, iron);
        for (const double y : {2.4, 7.6}) to.ball({x + 1.4, y, 4.3}, {0.8, 0.8, 0.6}, bolt);
    }
}

// Rocks that lie over the door, no two of the same size
void add_rocks(Modeller& to, const Tones& tones, int seed) {
    constexpr int kRocks = 4;
    const double ends[kRocks + 1] = {-1.4, 6.8, 16.6, 24.4, 33.4};
    for (const int i : {0, 3, 1, 2}) {
        const auto by = [&](int which) { return chance(seed, i, which); };
        const double left = ends[i] - 0.5, right = ends[i + 1] + 0.5, top = -0.8 + by(1) * 1.4, foot = kDown + 1 - by(2) * 1.6, cut = 1.4 + by(3) * 1.6;
        const Outline rock{{left + cut, top}, {right - cut * 0.8, top + 0.6}, {right, top + 2.6 + by(4) * 1.5}, {right - 0.6, foot - 2}, {right - 2.6, foot}, {left + 1.8, foot - 0.5}, {left, foot - 3}};
        to.rock(rock, {left + (right - left) * (0.3 + 0.4 * by(5)), top + (foot - top) * (0.35 + 0.3 * by(6)), 3.6 + by(7) * 1.6}, -kOut, 1.2 + by(8), i % 2 ? tones.light : tones.mid);
    }
}

// A row of blocks that stand out below a plain band
void add_pegs(Modeller& to, const Tones& tones) {
    add_stone(to, tones.shade);
    to.block({0.2, 4.4, 2.6}, {kWide - 0.2, 4.9, 3.1}, 0.2, tones.dark);
    for (int i = 0; i < 7; i++) {
        const double x = 0.9 + i * 4.4;
        to.block({x, 5.3, 2.4}, {x + 3.6, 9.2, 4.2}, 0.7, tones.mid);
    }
    add_ledge(to, tones.light);
}

// The sign over stairs that lead down: a wedge points at them, between two panels.
void add_sign(Modeller& to, const Tones& tones) {
    Paint panel = tones.gem, wedge = tones.shine;
    add_stone(to, tones.shade);
    const auto half = [](double less) {
        return Outline{{0.6 + less, 9.4 - less}, {0.6 + less, 4.2 + less * 0.4}, {4 + less * 0.6, 0.8 + less}, {kMiddle, 0.8 + less}};
    };
    to.plate(mirrored(half(0), kMiddle), {kMiddle, 5.4}, 2.6, 4, 0.8, tones.mid);
    to.plate(mirrored(half(1), kMiddle), {kMiddle, 5.4}, 3.8, 4.1, 0.2, tones.dark);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y) { return Dot{kMiddle + side * x, y}; };
        Outline outline{at(13.2, 8), at(13.2, 5.2), at(10.8, 2.9), at(4.6, 2.9), at(4.6, 8)};
        if (side > 0) std::reverse(outline.begin(), outline.end());
        to.plate(outline, at(8.8, 5.6), 3.9, 4.5, 0.4, panel, 0.2);
    }
    to.plate({{12.4, -0.6}, {19.6, -0.6}, {19.6, 4.2}, {21.4, 4.8}, {17.2, 10.4}, {14.8, 10.4}, {10.6, 4.8}, {12.4, 4.2}}, {kMiddle, 4.4}, 2.6, 5.6, 1.1, wedge, 0.4);
}

// What has stayed over a hole. The lower ends of the stones have come off.
void add_broken(Modeller& to, const Tones& tones, int seed) {
    struct Stone { double left, right, foot, out; };
    constexpr Stone kStones[] = {{-0.8, 6.4, 11, 2.6}, {25.4, 32.8, 10.4, 2.2}, {6, 12.6, 8, 2}, {18.8, 25.8, 7.4, 2.8}, {12.2, 19.2, 5.4, 2.4}};
    int number = 0;
    for (const Stone& stone : kStones) {
        const auto by = [&](int which) { return chance(seed, number, which); };
        const double wide = stone.right - stone.left, tip = stone.left + wide * (0.3 + 0.4 * by(1));
        to.plate({{stone.left + 0.6, 0.2}, {stone.right - 0.5, 0.2 + by(2) * 0.5}, {stone.right, stone.foot - 2.4 - by(3)}, {tip + 1.4, stone.foot - 0.4}, {tip, stone.foot}, {stone.left + 0.2, stone.foot - 1.6 - by(4)}},
                 {stone.left + wide / 2, stone.foot * 0.4}, -kOut, stone.out, 0.9, number % 2 ? tones.mid : tones.shade, 0.5);
        number++;
    }
}

// A thick log and the ropes that hold it
void add_log(Modeller& to, const Tones& tones) {
    to.rod({{{-1, 5, -0.4}, 4.4}, {{kWide + 1, 5, -0.4}, 4.6}}, tones.mid);
    for (const double x : {3.4, 4.8, 27.2, 28.6}) {
        std::vector<Modeller::Knot> rope;
        for (int i = 0; i <= 6; i++) {
            const double angle = (i / 6.0 - 0.5) * 3.4;
            rope.push_back({{x, 5 + std::sin(angle) * 4.8, -0.4 + std::cos(angle) * 4.8}, 0.6});
        }
        to.rod(rope, tones.light);
    }
}

// --- Piers -------------------------------------------------------------------------------------------------------------------------------

constexpr double kBehind = -3;

// Hewn stones on each other, each with a worn light edge
void add_pile(Modeller& to, const Tones& tones, double middle) {
    struct Stone { double low, high, half, out; };
    constexpr Stone kStones[] = {{0, 5.2, 4.3, 4.2}, {5.2, 10.8, 3.8, 3.4}, {10.8, 16.6, 4.1, 3.8}, {16.6, 22.8, 4.4, 4.3}};
    for (const Stone& stone : kStones) {
        to.block({middle - stone.half, kBehind, stone.low}, {middle + stone.half, stone.out, stone.high - 0.8}, 0.8, stone.low > 0 ? tones.mid : tones.shade);
        to.block({middle - stone.half + 0.2, kBehind, stone.high - 1.7}, {middle + stone.half - 0.2, stone.out + 0.1, stone.high}, 0.8, tones.edge);
    }
}

// Two long bones beside each other
void add_bones(Modeller& to, const Tones& tones, double middle) {
    to.block({middle - 4.2, kBehind, 0}, {middle + 4.2, 4.2, 2.6}, 0.9, tones.shade);
    for (const double side : {-1.0, 1.0}) {
        const double x = middle + side * 1.95;
        to.rod({{{x + side * 0.3, 1.2, 4.6}, 1.7}, {{x - side * 0.1, 1.4, 9}, 1.25}, {{x, 1.4, 14}, 1.2}, {{x + side * 0.3, 1.3, 19}, 1.7}}, tones.light);
        for (const double z : {4.0, 20.2}) {
            for (const double beside : {-0.95, 0.95}) to.ball({x + side * 0.2 + beside, 1.8, z}, {1.35, 1.7, 1.6}, tones.light);
        }
    }
}

// Stones that reach into the wall by turns, each with a worn light edge
void add_quoins(Modeller& to, const Tones& tones, double middle) {
    constexpr double kToWay = 3.9;
    struct Quoin { double low, high, reach, out; };
    constexpr Quoin kQuoins[] = {{0, 5.2, 4.6, 3.6}, {5.2, 11, 2.0, 2.9}, {11, 16.8, 4.2, 3.2}, {16.8, 22.8, 1.8, 2.7}};
    const double side = middle < kMiddle ? 1 : -1;
    Paint narrow = tones.mid, its_edge = tones.edge;
    narrow.light *= 0.74;
    its_edge.light *= 0.88;
    for (const Quoin& stone : kQuoins) {
        const double way = middle + side * kToWay, back = middle - side * stone.reach, left = std::min(way, back), right = std::max(way, back);
        const bool wide = stone.reach > 2;
        to.block({left, kBehind, stone.low}, {right, stone.out, stone.high - 0.7}, 0.8, wide ? tones.mid : narrow);
        to.block({left + 0.2, kBehind, stone.high - 1.7}, {right - 0.2, stone.out + 0.1, stone.high}, 0.8, wide ? tones.light : its_edge);
    }
}

// Rocks on each other. In a low wall there are only the first ones.
void add_boulders(Modeller& to, const Tones& tones, double middle, int seed, int count = 4) {
    constexpr double kEnds[] = {0, 6.6, 12.4, 18, 23.4};
    for (int i = 0; i < count; i++) {
        const auto by = [&](int which) { return chance(seed, i, which) - 0.5; };
        const double x = middle + by(1) * 1.4, half = 4.3 - i * 0.1 + by(2) * 0.8, out = 3.8 + by(3), high = kEnds[i + 1] - kEnds[i];
        Modeller front = to.upright({x, 0, kEnds[i + 1] + 0.4});
        front.rock({{-half + 1.6, 0}, {half - 1.2 + by(4), 0.3}, {half, high * 0.4}, {half - 0.3 + by(5), high}, {-half + 0.4, high + 0.4}, {-half - 0.2 + by(6), high * 0.5}},
                   {by(7) * 4, high * (0.45 + by(8) * 0.3), out + 0.8}, kBehind, out - 1.8, i % 2 ? tones.light : tones.mid);
    }
}

// Stakes that were driven in beside each other
void add_stakes(Modeller& to, const Tones& tones, double middle) {
    for (const double side : {-1.0, 1.0}) {
        const double x = middle + side * 1.95;
        to.rod({{{x + side * 0.3, 1, 0.4}, 2.1}, {{x, 1, 22}, 1.9}}, tones.mid);
    }
    for (const double z : {5.0, 6.3}) to.rod({{{middle - 4.2, 1.2, z}, 0.6}, {{middle - 2, 3.2, z - 0.3}, 0.6}, {{middle, 2.6, z}, 0.6}, {{middle + 2, 3.2, z + 0.3}, 0.6}, {{middle + 4.2, 1.2, z}, 0.6}}, tones.light);
}

// A squared post with a band of iron
void add_squared(Modeller& to, const Tones& tones, double middle, bool has_iron) {
    Paint iron = has_iron ? tones.gem : tones.shade;
    if (has_iron) iron.matter = Matter::kIron;
    to.block({middle - 3.6, kBehind, 0}, {middle + 3.6, 3.4, 22.8}, 0.8, tones.mid);
    for (const double beside : {-1.3, 1.1}) to.block({middle + beside, 3, 1}, {middle + beside + 0.4, 3.55, 22}, 0.2, tones.shade);
    for (const double z : {3.4, 17.0}) to.block({middle - 4, kBehind, z}, {middle + 4, 4, z + 2.4}, 0.6, iron);
}

// Stones of the wall that have stayed beside a hole, and what has fallen out of it
void add_ragged(Modeller& to, const Tones& tones, double middle, int seed) {
    const double side = middle < kMiddle ? 1 : -1;  // to the hole
    constexpr double kEnds[] = {0, 5.8, 11.4, 17.4, 23};
    for (int i = 0; i < 4; i++) {
        const auto by = [&](int which) { return chance(seed, i, which); };
        const double outer = middle - side * 4.6, inner = middle + side * (1.2 + by(1) * 3.2), left = std::min(outer, inner), right = std::max(outer, inner);
        const double cut = 0.4 + by(2) * 1.6;
        to.tapered({left, kBehind, right, 2.6 + by(3), kEnds[i]}, {left + (side < 0 ? cut : 0), kBehind, right - (side > 0 ? cut : 0), 1.8 + by(4), kEnds[i + 1] + 0.2}, 0.8, i % 2 ? tones.mid : tones.shade);
    }
    for (int i = 0; i < 3; i++) {
        const auto by = [&](int which) { return chance(seed + 7, i, which); };
        const double size = 0.8 + by(1), x = middle + side * (2.4 - i * 2.2 + by(2)), y = 3.6 + by(3) * 1.6;
        to.tapered({x - size, y - size, x + size, y + size * 0.8, 0}, {x - size * 0.6, y - size * 0.7, x + size * 0.5, y + size * 0.4, size * 1.2}, 0.4, i % 2 ? tones.shade : tones.mid);
    }
}

// --- In a low wall ---

// The sides of the way. At its near end stands what is left of the pier.
void add_low_pier(Modeller& to, const Tones& tones, double middle, PostForm form, int seed) {
    to.block({middle - 3.6, -18, 0}, {middle + 3.6, -5, 10.2}, 0.8, tones.shade);
    add_post(to, form, {middle, -3.2, 0}, {tones.shade, tones.shade, tones.mid}, seed);
}

// --- What each kind has ------------------------------------------------------------------------------------------------------------------

// Pixels of a beam's drawing as seen from the front
struct Dye {
    uint8_t along, down;
};
struct Dyes {
    Dye dark, shade, mid, light, gem, shine;
};
constexpr Dyes kGemDyes{{11, 3}, {2, 2}, {9, 2}, {1, 0}, {14, 5}, {15, 4}}, kGrilleDyes{{10, 2}, {1, 5}, {10, 1}, {10, 0}, {10, 1}, {10, 0}}, kArchDyes{{3, 7}, {1, 3}, {3, 0}, {7, 0}, {3, 0}, {7, 0}},
    kRingDyes{{4, 2}, {0, 0}, {0, 1}, {3, 0}, {0, 1}, {3, 0}}, kLogDyes{{5, 6}, {0, 0}, {5, 0}, {5, 1}, {5, 0}, {5, 1}}, kClawDyes{{6, 7}, {6, 3}, {2, 4}, {0, 0}, {15, 3}, {16, 2}},
    kBeadDyes{{0, 3}, {0, 4}, {0, 5}, {0, 2}, {0, 2}, {0, 0}}, kBoardDyes{{6, 0}, {8, 1}, {9, 1}, {9, 4}, {0, 1}, {0, 2}}, kRockDyes{{6, 0}, {5, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 0}},
    kPegDyes{{0, 0}, {0, 1}, {1, 5}, {5, 5}, {1, 5}, {5, 5}}, kRubbleDyes{{11, 0}, {0, 0}, {0, 3}, {4, 2}, {0, 3}, {4, 2}}, kLowBoardDyes{{6, 0}, {0, 0}, {3, 1}, {9, 4}, {0, 0}, {9, 4}},
    kSignDyes{{0, 3}, {3, 3}, {3, 1}, {4, 0}, {6, 3}, {16, 4}};
// Of those that a bomb has opened, and at last of the hole in the castle's southern wall
constexpr Dyes kOpenGemDyes{{0, 3}, {0, 4}, {2, 2}, {0, 0}, {0, 2}, {0, 0}}, kOpenGrilleDyes{{10, 2}, {4, 5}, {3, 5}, {10, 0}, {3, 5}, {10, 0}}, kOpenArchDyes{{2, 7}, {1, 5}, {4, 5}, {0, 0}, {4, 5}, {0, 0}},
    kOpenRingDyes{{3, 2}, {0, 3}, {0, 0}, {3, 0}, {0, 0}, {3, 0}}, kOpenLogDyes{{1, 6}, {0, 3}, {5, 4}, {5, 1}, {5, 4}, {5, 1}}, kOpenClawDyes{{8, 2}, {0, 3}, {6, 3}, {0, 0}, {6, 3}, {0, 0}},
    kOpenBeadDyes{{0, 3}, {0, 4}, {0, 5}, {0, 0}, {0, 5}, {0, 0}}, kOpenBoardDyes{{3, 2}, {0, 3}, {0, 0}, {1, 0}, {0, 0}, {1, 0}}, kBrickDyes{{0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}},
    kBreachDyes{{0, 3}, {0, 4}, {2, 6}, {4, 2}, {2, 6}, {4, 0}};

struct Look {
    Over over;
    Beside beside;
    Matter::Kind matter;
    const Dyes *upper, *lower, *open, *open_lower;
    Over over_lower = Over::kPegs;
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Look kLooks[kFloorKinds] = {
    {Over::kJewels, Beside::kQuoins, Matter::kStone, &kGemDyes, &kPegDyes, &kOpenGemDyes, &kBrickDyes},
    {Over::kGrille, Beside::kPile, Matter::kStone, &kGrilleDyes, &kPegDyes, &kOpenGrilleDyes, &kBrickDyes},
    {Over::kGrille, Beside::kPile, Matter::kStone, &kGrilleDyes, &kPegDyes, &kOpenGrilleDyes, &kBrickDyes},
    {Over::kArches, Beside::kBones, Matter::kBone, &kArchDyes, &kRubbleDyes, &kOpenArchDyes, &kRubbleDyes, Over::kRocks},
    {Over::kEyes, Beside::kPile, Matter::kWet, &kRingDyes, &kPegDyes, &kOpenRingDyes, &kBrickDyes},
    {Over::kLog, Beside::kStakes, Matter::kWood, &kLogDyes, &kRubbleDyes, &kOpenLogDyes, &kRubbleDyes, Over::kLog},
    {Over::kClaws, Beside::kPile, Matter::kStone, &kClawDyes, &kPegDyes, &kOpenClawDyes, &kBrickDyes},
    {Over::kLeaves, Beside::kPile, Matter::kStone, &kBeadDyes, &kPegDyes, &kOpenBeadDyes, &kBrickDyes},
    {Over::kWaves, Beside::kQuoins, Matter::kStone, &kArchDyes, &kPegDyes, &kOpenArchDyes, &kBrickDyes},
    {Over::kTimbers, Beside::kSquared, Matter::kWood, &kBoardDyes, &kLowBoardDyes, &kOpenBoardDyes, &kRubbleDyes, Over::kTimbers},
    {Over::kRocks, Beside::kBoulders, Matter::kRough, &kRockDyes, &kRubbleDyes, &kRockDyes, &kRubbleDyes, Over::kRocks},
    {Over::kClaws, Beside::kQuoins, Matter::kStone, &kClawDyes, &kPegDyes, &kOpenClawDyes, &kBrickDyes},
};

const Look& look_of(const DoorFrame& frame) { return kLooks[std::clamp(frame.kind, 0, kFloorKinds - 1)]; }
bool is_hole(const DoorFrame& frame) { return frame.look == DoorLook::kBlown || frame.look == DoorLook::kBreach; }

Tones tones_of(const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Dyes& dyes = frame.look == DoorLook::kExit ? kSignDyes : frame.look == DoorLook::kBreach ? kBreachDyes : frame.look == DoorLook::kBlown ? *(frame.lower ? look.open_lower : look.open)
        : *(frame.lower ? look.lower : look.upper);
    const int kind = std::clamp(frame.kind, 0, kFloorKinds - 1);
    const double quiet = kQuiet[kind];
    const auto paint = [&](const Dye& dye, double light) { return Paint{static_cast<double>(dye.along), static_cast<double>(dye.down), look.matter, light}; };
    Tones tones{paint(dyes.dark, quiet), paint(dyes.shade, quiet), paint(dyes.mid, quiet), paint(dyes.light, quiet), paint(dyes.gem, 1), paint(dyes.shine, 1), paint(dyes.light, quiet)};
    if (kOfTheWall[kind] && frame.look == DoorLook::kFramed) {
        // They are cut from the stone of the wall.
        tones.dark = wall_paint(kind, 0, 0.7);
        tones.shade = wall_paint(kind, 1, 0.9);
        tones.mid = wall_paint(kind, 2, 0.9);
        tones.edge = wall_paint(kind, 3, 0.85);
        tones.light = wall_paint(kind, 4, 0.8);
    }
    return tones;
}

bool is_aside(const DoorFrame& frame) { return frame.side == WallFrame::kWest || frame.side == WallFrame::kEast; }

}  // namespace

void build_door_piers(Modeller& to, const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Tones tones = tones_of(frame);
    // One looks along a wall at a side. What stands out far there would hide the opening.
    constexpr double kFlat = 0.55;
    Modeller flat = to.laid({0, 0, 0}, {0, is_aside(frame) ? kFlat : 1, 0}, {0, 0, 1});
    for (const double side : {-1.0, 1.0}) {
        const double middle = kMiddle + side * kFromMiddle;
        const int seed = frame.kind * 4 + frame.side * 64 + (side > 0);
        const Beside form = is_hole(frame) ? Beside::kRagged : look.beside;
        if (frame.side == WallFrame::kSouth) {
            add_low_pier(to, tones, middle, is_hole(frame) ? PostForm::kStub : post_form(frame.kind), seed);
            continue;
        }
        switch (form) {
            case Beside::kPile: add_pile(flat, tones, middle); break;
            case Beside::kQuoins: add_quoins(flat, tones, middle); break;
            case Beside::kBones: add_bones(flat, tones, middle); break;
            case Beside::kStakes: add_stakes(flat, tones, middle); break;
            case Beside::kSquared: add_squared(flat, tones, middle, !frame.lower && frame.look == DoorLook::kFramed); break;
            case Beside::kBoulders: add_boulders(flat, tones, middle, seed); break;
            case Beside::kRagged: add_ragged(flat, tones, middle, seed); break;
        }
    }
}

void build_door_lintel(Modeller& to, const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Tones tones = tones_of(frame);
    constexpr double kTop = 33.6;
    // In a wall at the side it leans further back and stands out less. In a low one it lies.
    Modeller face = frame.side == WallFrame::kSouth ? to.laid({0, -24, 9.6}, {0, 0.85, 0}, {0, 0, 0.9})
        : is_aside(frame) ? to.laid({0, -1.2, kTop + 0.6}, {0, 0.17, -(kTop - kLintel) / kDown}, {0, 0.55, 0.09}) : to.laid({0, 0, kTop}, {0, 0, -(kTop - kLintel) / kDown}, {0, 1, 0});
    // The stones of a hole leave gaps. In a low wall one would see the drawing of the way through them.
    if (is_hole(frame) && frame.side == WallFrame::kSouth) face.block({1.5, 0.6, -1.4}, {30.5, kDown - 1, 0.3}, 0.3, tones.dark);
    switch (is_hole(frame) ? Over::kBroken : frame.look == DoorLook::kExit ? Over::kSign : frame.lower ? look.over_lower : look.over) {
        case Over::kJewels: add_jewels(face, tones); break;
        case Over::kGrille: add_grille(face, tones); break;
        case Over::kArches: add_arches(face, tones); break;
        case Over::kWaves: add_waves(face, tones); break;
        case Over::kEyes: add_eyes(face, tones); break;
        case Over::kLog: add_log(face, tones); break;
        case Over::kClaws: add_claws(face, tones); break;
        case Over::kLeaves: add_leaves(face, tones); break;
        case Over::kTimbers: add_timbers(face, tones, !frame.lower); break;
        case Over::kRocks: add_rocks(face, tones, frame.kind); break;
        case Over::kPegs: add_pegs(face, tones); break;
        case Over::kSign: add_sign(face, tones); break;
        case Over::kBroken: add_broken(face, tones, frame.kind); break;
    }
}

}  // namespace beyond
