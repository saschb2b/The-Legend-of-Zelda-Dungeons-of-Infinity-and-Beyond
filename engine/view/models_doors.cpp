// The frames of a dungeon's doors (door_frames.h). Several kinds of dungeon share a form, each in the tones of its own drawing.
#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/chance.h"
#include "view/door_frames.h"
#include "view/posts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct Tones {
    Paint dark, shade, mid, light, gem, shine;
};

enum class Over : uint8_t { kJewels, kGrille, kArches, kShells, kRings, kLog, kHorns, kBeads, kTimbers, kRocks, kPegs, kSign, kBroken };
enum class Beside : uint8_t { kPile, kBones, kDrums, kStakes, kSquared, kBoulders, kRagged };

constexpr double kWide = 32, kMiddle = 16;
constexpr double kFromMiddle = 12;  // to the middle of a pier
constexpr double kLintel = 22.6;    // where it begins, over the floor

// --- Lintels: 32 wide, 10 down, and 3 out of the wall ------------------------------------------------------------------------------------

constexpr double kDown = 10, kOut = 3;

void add_stone(Modeller& to, const Paint& paint) { to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown, kOut}, 1, paint); }
// The slab that lies on it
void add_ledge(Modeller& to, const Paint& paint) { to.block({-1.4, -0.5, -kOut}, {kWide + 1.4, 1.9, kOut + 1.4}, 0.8, paint); }

// Three gems in golden borders
void add_jewels(Modeller& to, const Tones& tones) {
    Paint gold = tones.mid, dark_gold = tones.shade, gem = tones.gem, shine = tones.shine;
    gold.matter = dark_gold.matter = Matter::kGold;
    gem.matter = shine.matter = Matter::kCrystal;
    add_stone(to, tones.light);
    to.plate(rounded(1.7, 2.7, 30.3, 9.1, 1.4), {kMiddle, 5.9}, 2.7, 3.2, 0.3, gold);
    for (const double side : {-1.0, 1.0}) {
        const double x = kMiddle + side * 10.2;
        to.plate(oval({x, 5.9}, 3.3, 2.5), {x, 5.9}, 3, 3.7, 0.5, dark_gold);
        Paint deep = gem;
        deep.light = 0.7;
        to.ball({x, 5.9, 3.6}, {2.4, 1.7, 1.5}, deep);
        to.ball({x - 0.8, 5.2, 4.8}, {0.7, 0.4, 0.25}, shine);
    }
    const auto cut = [](double more) {
        return Outline{{12.8, 3.8 - more}, {19.2, 3.8 - more}, {20.8 + more, 5.2}, {20.8 + more, 6.6}, {19.2, 8 + more}, {12.8, 8 + more}, {11.2 - more, 6.6}, {11.2 - more, 5.2}};
    };
    to.plate(cut(0.8), {kMiddle, 5.9}, 3, 3.9, 0.5, dark_gold);
    to.plate(cut(0), {kMiddle, 5.9}, 3.6, 5, 1.2, gem, 0.4);
    to.ball({14.4, 4.9, 5.2}, {1.8, 0.5, 0.25}, shine);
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

// A row of arches on knobs. Those of the temple are shells.
void add_arches(Modeller& to, const Tones& tones, bool shells) {
    add_stone(to, tones.shade);
    constexpr double kArch = 8, kFoot = 9;
    for (double x = kArch / 2; x < kWide; x += kArch) {
        Outline hollow{{x - 3, kFoot}};
        for (int i = 0; i <= 8; i++) {
            const double angle = i / 8.0 * 3.14159265;
            hollow.push_back({x - std::cos(angle) * 3, 6.2 - std::sin(angle) * 3});
        }
        hollow.push_back({x + 3, kFoot});
        to.plate(hollow, {x, 6.4}, 2.8, shells ? 3.6 : 3.05, 0.3, shells ? tones.mid : tones.dark, shells ? 0.7 : 0);
        if (shells) {
            for (const double way : {-0.95, -0.35, 0.35, 0.95}) to.rod({{{x, 9, 3.6}, 0.35}, {{x + std::sin(way) * 3, 8.6 - std::cos(way) * 4.4, 4.2}, 0.6}}, tones.light);
        }
        to.rod({{{x - 3.3, kFoot, 3.3}, 0.9}, {{x - 2.9, 5.2, 3.5}, 0.9}, {{x, 3, 3.6}, 1}, {{x + 2.9, 5.2, 3.5}, 0.9}, {{x + 3.3, kFoot, 3.3}, 0.9}}, tones.light);
    }
    for (double x = 0; x <= kWide; x += kArch) to.ball({std::clamp(x, 0.8, kWide - 0.8), 8.6, 3.4}, {1.5, 1.5, 1.4}, tones.light);
    add_ledge(to, tones.mid);
}

// Two panels with a pair of rings each
void add_rings(Modeller& to, const Tones& tones) {
    add_stone(to, tones.shade);
    for (const double side : {-1.0, 1.0}) {
        const double x = kMiddle + side * 7.9;
        to.plate(rounded(x - 7.2, 2.5, x + 7.2, 9.4, 0.9), {x, 5.95}, 2.8, 3.9, 0.6, tones.light);
        to.plate(rounded(x - 6, 3.6, x + 6, 8.3, 0.6), {x, 5.95}, 3.7, 3.95, 0.2, tones.dark);
        for (const double beside : {-3.0, 3.0}) {
            to.cord(oval({x + beside, 5.95}, 1.7, 1.6, 12), 4.3, 0.55, tones.mid);
            to.ball({x + beside, 5.95, 4.1}, {0.75, 0.75, 0.6}, tones.light);
        }
    }
    add_ledge(to, tones.mid);
}

// Horns on both sides of two gems
void add_horns(Modeller& to, const Tones& tones) {
    Paint gem = tones.gem, shine = tones.shine;
    gem.matter = shine.matter = Matter::kCrystal;
    add_stone(to, tones.light);
    to.plate(rounded(1.6, 2.6, 30.4, 9.2, 1), {kMiddle, 5.9}, 2.7, 3.15, 0.3, tones.mid);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.rod({{at(9, 3, 3.4), 0.4}, {at(12, 4.4, 3.9), 0.95}, {at(12.6, 6.4, 3.9), 0.9}, {at(10, 8.8, 3.4), 0.35}}, tones.shade);
        to.rod({{at(4, 3, 3.5), 0.45}, {at(7.6, 4, 4.2), 1.15}, {at(8.6, 6.2, 4.2), 1.1}, {at(5.6, 8.8, 3.5), 0.4}}, tones.dark);
    }
    for (const double y : {4.2, 7.9}) {
        to.plate(oval({kMiddle, y}, 2.1, 1.7, 12), {kMiddle, y}, 3, 3.6, 0.4, tones.dark);
        to.ball({kMiddle, y, 3.6}, {1.5, 1.2, 1.3}, gem);
        to.ball({kMiddle - 0.4, y - 0.4, 4.7}, {0.5, 0.35, 0.25}, shine);
    }
    add_ledge(to, tones.light);
}

// Light mouldings above a row of beads in dark hollows
void add_beads(Modeller& to, const Tones& tones) {
    add_stone(to, tones.mid);
    to.block({-0.6, 2.8, 2.6}, {kWide + 0.6, 3.9, 3.9}, 0.5, tones.light);
    for (int i = 0; i < 5; i++) {
        const double x = 4.8 + i * 5.6;
        to.plate(oval({x, 7}, 2, 1.9, 12), {x, 7}, 2.8, 3.1, 0.2, tones.dark);
        to.ball({x, 7, 3}, {1.2, 1.2, 1.1}, tones.light);
        if (i < 4) to.ball({x + 2.8, 7, 3}, {0.5, 1.6, 0.4}, tones.shade);
    }
    add_ledge(to, tones.shine);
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

// Hewn stones, every second one wider, between a plinth and a slab
void add_pile(Modeller& to, const Tones& tones, double middle) {
    const auto stone = [&](double half, double out, double low, double high, const Paint& paint) { to.block({middle - half, kBehind, low}, {middle + half, out, high}, 0.8, paint); };
    stone(4.2, 4.3, 0, 3.4, tones.shade);
    stone(3.4, 3.2, 3.2, 8.2, tones.shade);
    stone(3.9, 3.7, 8, 12.2, tones.mid);
    stone(3.4, 3.2, 12, 16.4, tones.shade);
    stone(3.9, 3.7, 16.2, 20, tones.mid);
    stone(4.4, 4.5, 19.8, 22.8, tones.light);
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

// Rings of glaze that get wider from its foot to its top
void add_drums(Modeller& to, const Tones& tones, double middle) {
    const Outline plan = [&] {
        Outline half;
        const int pieces = to.is_fine() ? 10 : 5;
        for (int i = 0; i <= pieces; i++) half.push_back({-std::cos(3.14159265 * i / pieces), std::sin(3.14159265 * i / pieces)});
        return half;
    }();
    const auto drum = [&](double low, double high, double wide, const Paint& paint) {
        const double soft = (high - low) * 0.3;
        to.pillar(middle, 0, plan, {{low, wide - 1, wide - 1.2}, {low + soft, wide, wide - 0.2}, {high - soft, wide, wide - 0.2}, {high, wide - 1, wide - 1.2}, {high, 1, 1}}, paint);
    };
    drum(0, 3, 4.4, tones.shade);
    drum(2.6, 8, 3.7, tones.mid);
    drum(7.6, 13.4, 3.9, tones.light);
    drum(13, 18.8, 4.1, tones.mid);
    drum(18.2, 22.8, 4.6, tones.light);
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
constexpr Dyes kGemDyes{{11, 3}, {2, 2}, {9, 2}, {1, 0}, {14, 4}, {15, 4}}, kGrilleDyes{{10, 2}, {1, 5}, {10, 1}, {10, 0}, {10, 1}, {10, 0}}, kArchDyes{{3, 7}, {1, 3}, {3, 0}, {7, 0}, {3, 0}, {7, 0}},
    kRingDyes{{4, 2}, {0, 0}, {0, 1}, {3, 0}, {0, 1}, {3, 0}}, kLogDyes{{5, 6}, {0, 0}, {5, 0}, {5, 1}, {5, 0}, {5, 1}}, kHornDyes{{8, 2}, {6, 3}, {2, 3}, {0, 0}, {14, 2}, {15, 2}},
    kBeadDyes{{0, 3}, {0, 4}, {0, 5}, {0, 2}, {0, 2}, {0, 0}}, kBoardDyes{{6, 0}, {8, 1}, {9, 1}, {9, 4}, {0, 1}, {0, 2}}, kRockDyes{{6, 0}, {5, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 0}},
    kPegDyes{{0, 0}, {0, 1}, {1, 5}, {5, 5}, {1, 5}, {5, 5}}, kRubbleDyes{{11, 0}, {0, 0}, {0, 3}, {4, 2}, {0, 3}, {4, 2}}, kLowBoardDyes{{6, 0}, {0, 0}, {3, 1}, {9, 4}, {0, 0}, {9, 4}},
    kSignDyes{{0, 3}, {3, 3}, {3, 1}, {4, 0}, {6, 3}, {16, 4}};
// Of those that a bomb has opened, and at last of the hole in the castle's southern wall
constexpr Dyes kOpenGemDyes{{0, 3}, {0, 4}, {2, 2}, {0, 0}, {0, 2}, {0, 0}}, kOpenGrilleDyes{{10, 2}, {4, 5}, {3, 5}, {10, 0}, {3, 5}, {10, 0}}, kOpenArchDyes{{2, 7}, {1, 5}, {4, 5}, {0, 0}, {4, 5}, {0, 0}},
    kOpenRingDyes{{3, 2}, {0, 3}, {0, 0}, {3, 0}, {0, 0}, {3, 0}}, kOpenLogDyes{{1, 6}, {0, 3}, {5, 4}, {5, 1}, {5, 4}, {5, 1}}, kOpenHornDyes{{8, 2}, {0, 3}, {6, 3}, {0, 0}, {6, 3}, {0, 0}},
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
    {Over::kJewels, Beside::kPile, Matter::kStone, &kGemDyes, &kPegDyes, &kOpenGemDyes, &kBrickDyes},
    {Over::kGrille, Beside::kPile, Matter::kStone, &kGrilleDyes, &kPegDyes, &kOpenGrilleDyes, &kBrickDyes},
    {Over::kGrille, Beside::kPile, Matter::kStone, &kGrilleDyes, &kPegDyes, &kOpenGrilleDyes, &kBrickDyes},
    {Over::kArches, Beside::kBones, Matter::kBone, &kArchDyes, &kRubbleDyes, &kOpenArchDyes, &kRubbleDyes, Over::kRocks},
    {Over::kRings, Beside::kPile, Matter::kWet, &kRingDyes, &kPegDyes, &kOpenRingDyes, &kBrickDyes},
    {Over::kLog, Beside::kStakes, Matter::kWood, &kLogDyes, &kRubbleDyes, &kOpenLogDyes, &kRubbleDyes, Over::kLog},
    {Over::kHorns, Beside::kPile, Matter::kStone, &kHornDyes, &kPegDyes, &kOpenHornDyes, &kBrickDyes},
    {Over::kBeads, Beside::kPile, Matter::kStone, &kBeadDyes, &kPegDyes, &kOpenBeadDyes, &kBrickDyes},
    {Over::kShells, Beside::kDrums, Matter::kGlaze, &kArchDyes, &kPegDyes, &kOpenArchDyes, &kBrickDyes},
    {Over::kTimbers, Beside::kSquared, Matter::kWood, &kBoardDyes, &kLowBoardDyes, &kOpenBoardDyes, &kRubbleDyes, Over::kTimbers},
    {Over::kRocks, Beside::kBoulders, Matter::kRough, &kRockDyes, &kRubbleDyes, &kRockDyes, &kRubbleDyes, Over::kRocks},
    {Over::kHorns, Beside::kPile, Matter::kMarble, &kHornDyes, &kPegDyes, &kOpenHornDyes, &kBrickDyes},
};

const Look& look_of(const DoorFrame& frame) { return kLooks[std::clamp(frame.kind, 0, kFloorKinds - 1)]; }
bool is_hole(const DoorFrame& frame) { return frame.look == DoorLook::kBlown || frame.look == DoorLook::kBreach; }

Tones tones_of(const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Dyes& dyes = frame.look == DoorLook::kExit ? kSignDyes : frame.look == DoorLook::kBreach ? kBreachDyes : frame.look == DoorLook::kBlown ? *(frame.lower ? look.open_lower : look.open)
        : *(frame.lower ? look.lower : look.upper);
    const double quiet = kQuiet[std::clamp(frame.kind, 0, kFloorKinds - 1)];
    const auto paint = [&](const Dye& dye, double light) { return Paint{static_cast<double>(dye.along), static_cast<double>(dye.down), look.matter, light}; };
    return {paint(dyes.dark, quiet), paint(dyes.shade, quiet), paint(dyes.mid, quiet), paint(dyes.light, quiet), paint(dyes.gem, 1), paint(dyes.shine, 1)};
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
            case Beside::kBones: add_bones(flat, tones, middle); break;
            case Beside::kDrums: add_drums(flat, tones, middle); break;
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
        case Over::kArches: add_arches(face, tones, false); break;
        case Over::kShells: add_arches(face, tones, true); break;
        case Over::kRings: add_rings(face, tones); break;
        case Over::kLog: add_log(face, tones); break;
        case Over::kHorns: add_horns(face, tones); break;
        case Over::kBeads: add_beads(face, tones); break;
        case Over::kTimbers: add_timbers(face, tones, !frame.lower); break;
        case Over::kRocks: add_rocks(face, tones, frame.kind); break;
        case Over::kPegs: add_pegs(face, tones); break;
        case Over::kSign: add_sign(face, tones); break;
        case Over::kBroken: add_broken(face, tones, frame.kind); break;
    }
}

}  // namespace beyond
