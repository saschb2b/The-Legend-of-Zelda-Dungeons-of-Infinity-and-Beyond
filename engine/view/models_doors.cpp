// The frames of a dungeon's doors (door_frames.h). Several kinds of dungeon share a form, each in the tones of its own drawing.
#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/chance.h"
#include "view/door_frames.h"
#include "view/paint_box.h"
#include "view/pilasters.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct Tones {
    Paint dark, shade, mid, light, gem, shine;
    Paint edge = {};             // between the last two of the stones
    Paint claw = {}, slab = {};  // the horns beside a gem, and the ledge over them
};

enum class Over : uint8_t { kJewels, kGrille, kLobes, kWaves, kEyes, kLog, kClaws, kLeaves, kTimbers, kPeaks, kRocks, kBricks, kSign, kBroken };
enum class Beside : uint8_t { kPile, kQuoins, kStakes, kSquared, kRubble, kDressed, kBricks, kRagged };

constexpr double kWide = 32, kMiddle = 16;
constexpr double kFromMiddle = 12;  // to the middle of a pier
constexpr double kLintel = 22.6;    // where it begins, over the floor

// --- Lintels: 32 wide, 10 down, and 3 out of the wall ------------------------------------------------------------------------------------

constexpr double kDown = 10, kOut = 3;
// Along a wall at a side one looks over each stone at the next one. So what is at the far end comes first: to the right (1) in a western wall, and else to the left (-1).
double far_end_of(const DoorFrame& frame) { return frame.side == WallFrame::kWest ? 1 : -1; }

void add_stone(Modeller& to, const Paint& paint) { to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown, kOut}, 1, paint); }
// The slab that lies on it
void add_ledge(Modeller& to, const Paint& paint) { to.block({-1.4, -0.5, -kOut}, {kWide + 1.4, 1.9, kOut + 1.4}, 0.8, paint); }

// The pale moulding of the wall bends down at both ends, and hangs lower in the middle. In its three hollows there are gems, round and polished.
void add_jewels(Modeller& to, const Tones& tones, bool lies) {
    Paint gem = tones.gem, deep = tones.gem;
    gem.matter = deep.matter = Matter::kCrystal;
    gem.flags = deep.flags = lies ? 0 : kJewel;
    deep.light = 0.7;
    add_stone(to, tones.dark);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.ball(at(9.7, 5.6, 3.5), {2.3, 1.5, 0.8}, deep);
        to.rod({{at(12.8, 7.9, 3.1), 0.7}, {at(9.6, 8.5, 3.6), 0.95}, {at(6.4, 7.8, 3.3), 0.7}}, tones.edge);
        to.rod({{at(6.4, 3.9, 3.2), 0.8}, {at(9.6, 3, 3.7), 0.9}, {at(12.6, 3.6, 3.7), 0.9}}, tones.edge);
        // Both curls stand clear of the cornice above them.
        const double relief = AllAround::is_on() ? 0.6 : 0;
        to.rod({{at(14.8, 8.8, 2.8), 0.7}, {at(14.9, 5.6, 3.6), 1.25}, {at(13.4, 2.9, 4 + relief), 1.4}, {at(9.6, 1.9, 4 + relief), 1.2}, {at(6.6, 1.9, 3.8 + relief), 0.9}}, tones.light);
    }
    const auto cut = [](double more) {
        return Outline{{12.6, 3.4 - more}, {19.4, 3.4 - more}, {20.9 + more, 4.9}, {20.9 + more, 6.7}, {19.4, 8.2 + more}, {12.6, 8.2 + more}, {11.1 - more, 6.7}, {11.1 - more, 4.9}};
    };
    to.inlaid().plate(cut(1.5), {kMiddle, 5.8}, 1, 3.9, 0.6, tones.mid);
    to.cord(cut(0.9), 4, 0.75, tones.edge, AllAround::is_on());
    // Seat the shoulder of the stone inside the cord even at the bevel of the octagon.
    const bool around = AllAround::is_on();
    to.inlaid().plate(cut(around ? 0.4 : 0.8), {kMiddle, 5.8}, 3.4, around ? 4.05 : 4.2, 0.25, gem, 1.3);
    add_ledge(to, tones.light);
}

// Bars behind a plate whose corners are cut
void add_grille(Modeller& to, const Tones& tones) {
    add_stone(to, tones.shade);
    const auto plate = [](double less) {
        return Outline{{6, 2.6 + less}, {26, 2.6 + less}, {30.6 - less * 1.4, 5.1}, {30.6 - less * 1.4, 6.9}, {26, 9.4 - less}, {6, 9.4 - less}, {1.4 + less * 1.4, 6.9}, {1.4 + less * 1.4, 5.1}};
    };
    to.inlaid().plate(plate(0), {kMiddle, 6}, 2.6, 4, 0.7, tones.light);
    // The thin dark recess catches light through the bars. Keep its back and its original diagonals.
    to.plate(plate(1.2), {kMiddle, 6}, 3.8, 4.05, 0.2, tones.dark);
    for (int i = 0; i < 9; i++) {
        const double x = 5.6 + i * 2.6, half = i == 0 || i == 8 ? 1.2 : 2;
        to.rod({{{x, 6 - half, 4.2}, 0.75}, {{x, 6 + half, 4.2}, 0.75}}, tones.mid);
    }
    add_ledge(to, tones.mid);
}

// Swollen stones hang down beside each other, and between them one sees the tips of others.
void add_lobes(Modeller& to, const Tones& tones) {
    constexpr double kLobe = 8;
    to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown - 1.4, 0.8}, 0.8, tones.dark);
    for (double x = 0; x <= kWide; x += kLobe) {
        const double at = std::clamp(x, 1.2, kWide - 1.2);
        to.rock({{at - 1.6, 5.4}, {at + 1.6, 5.4}, {at + 2.2, 9.4}, {at + 0.8, 10.2}, {at - 1, 10.2}, {at - 2.2, 9.2}}, {at - 0.3, 7.6, 2.4}, 0, 1.3, tones.mid);
    }
    for (double x = kLobe / 2; x < kWide; x += kLobe) {
        to.ball({x, 4, 0.2}, {4.3, 4.6, 2.2}, tones.shade);
        to.ball({x, 2.6, 0.8}, {4.3, 3.6, 3.6}, tones.light);
    }
    to.block({-0.8, -0.6, -kOut}, {kWide + 0.8, 0.9, kOut}, 0.8, tones.light);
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
void add_eyes(Modeller& to, const Tones& tones, double far) {
    constexpr double kBlock = 16, kGround = 1.6, kRound = 0.8, kFoot = kGround - kRound;
    to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown, kGround}, kRound, tones.shade);
    for (const double half : {far, -far}) {
        const double x = kMiddle + half * kBlock / 2;
        const auto low = [&](double at) { to.mounted().block({at - 0.9, 4.6, kFoot}, {at + 0.9, 8, kGround + 1}, 0.4, tones.mid); };
        const auto high = [&](double at) { to.mounted().block({at - 0.9, 1.6, kFoot}, {at + 0.9, kDown, kGround + 1.6}, 0.5, tones.edge); };
        high(x + far * 7), low(x + far * 4.9);
        to.inlaid().plate(rounded(x - 3, 3.5, x + 3, 9, 1.2), {x, 6.25}, kFoot, kGround + 1.7, 0.6, tones.edge);
        to.inlaid().plate(rounded(x - 1.4, 5, x + 1.4, 7.5, 0.4), {x, 6.25}, kGround + 1.5, kGround + 1.75, 0.1, tones.dark);
        low(x - far * 4.9), high(x - far * 7);
    }
    to.block({-1.2, -0.5, -kOut}, {kWide + 1.2, 2, kOut + 1.4}, 0.7, tones.light);
}

// Two claws beside a gem that a pale ring holds. It cuts into the pale edge above.
void add_claws(Modeller& to, const Tones& tones) {
    Paint gem = tones.gem;
    gem.matter = Matter::kCrystal;
    add_stone(to, tones.mid);
    to.inlaid().plate({{7.6, 1.6}, {24.4, 1.6}, {28.4, 5.6}, {28.8, 10}, {3.2, 10}, {3.6, 5.6}}, {kMiddle, 6.4}, 2.6, 3.05, 0.2, tones.dark);
    add_ledge(to, tones.slab);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y, double z) { return Vector{kMiddle + side * x, y, z}; };
        to.rod({{at(5.4, 9.6, 3), 1.7}, {at(7.6, 7.8, 4), 2}, {at(8.7, 4.8, 4.8), 1.5}, {at(7.6, 1.8, 5.2), 0.35}}, tones.claw);
        to.rod({{at(6.8, 7.6, 5.7), 0.4}, {at(7.8, 5.2, 6.1), 0.65}, {at(7.5, 2.6, 5.7), 0.3}}, tones.light);
    }
    to.inlaid().plate(oval({kMiddle, 4}, 4, 4.2, 18), {kMiddle, 4}, 2.6, 4.7, 0.5, tones.dark);
    to.cord(oval({kMiddle, 4}, 3.7, 3.9, 18), 4.8, 0.9, tones.light);
    to.ball({kMiddle, 4, 4.4}, {2.9, 3, 2.2}, gem);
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

// A frame of timber whose corners are cut. A worn light edge runs along it.
void add_timbers(Modeller& to, const Tones& tones) {
    constexpr double kThick = 3.4;
    to.block({2, 4, -kOut}, {kWide - 2, kDown - 0.6, 0.6}, 0.6, tones.dark);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y) { return Dot{kMiddle + side * x, y}; };
        Outline outline{at(7.4, -0.5), at(10.4, -0.5), at(16.6, 6.4), at(16.6, 10.6), at(10.6, 10.6), at(7.4, 7.6)};
        if (side < 0) std::reverse(outline.begin(), outline.end());
        to.plate(outline, at(11.6, 4.8), -kOut, kThick, 0.8, tones.mid);
        to.rod({{{kMiddle + side * 13.6, 9.8, kThick + 0.1}, 0.5}, {{kMiddle + side * 8, 5, kThick + 0.3}, 0.6}}, tones.light);
    }
    to.block({8, 4, -kOut}, {kWide - 8, 8.6, kThick}, 0.8, tones.shade);
    to.block({8, -0.5, -kOut}, {kWide - 8, 5.4, kThick + 0.5}, 0.8, tones.mid);
    to.rod({{{8.4, 5.1, kThick + 0.5}, 0.65}, {{kWide - 8.4, 5.1, kThick + 0.5}, 0.65}}, tones.light);
}

// The pointed rocks of the wall go on over a door (wall_friezes.cpp). In its middle they give way to a gable.
void add_peaks(Modeller& to, const Tones& tones, double far, bool aside) {
    struct Rock { double far, near, tip, foot, out; };  // from the middle
    constexpr int kHalf = 3;
    constexpr Rock kRocks[kHalf] = {{4.6, -0.6, 2.2, 4.6, 3}, {9.8, 3.4, 6.9, 7.4, 4}, {16.8, 8.4, 12.5, 10.8, 5}};
    to.block({-0.4, 0, -kOut}, {kWide + 0.4, kDown - 3, 0.8}, 0.8, tones.dark);
    for (int i = 0; i < kHalf * 2; i++) {
        // The further from the middle, the further they stand out, and so those come last. Only in the far half of a wall at a side the nearer ones do.
        const double side = i < kHalf ? far : -far;
        const int from_middle = aside && i < kHalf ? kHalf - 1 - i : i % kHalf, number = from_middle * 2 + (side > 0);
        const Rock& rock = kRocks[from_middle];
        const auto by = [&](int which) { return chance(number, which, 3) - 0.5; };
        const double tip = rock.tip + by(1) * 1.6, foot = rock.foot + by(2) * 1.4;
        const auto cut = [&](double less) {
            const auto at = [&](double x, double y) { return Dot{kMiddle + side * x, y}; };
            Outline outline{at(rock.near + less, -0.4), at(rock.far - less, -0.4), at(rock.far + by(3) * 0.8 - less * 1.2, 2.2 + by(4)), at((rock.far + tip) / 2 + by(5) - less * 0.8, foot * 0.62),
                            at(tip + 0.6, foot - less * 1.9), at(tip - 0.7, foot - 0.5 - less * 1.7), at((rock.near + tip) / 2 + by(6) + less * 0.8, foot * 0.58), at(rock.near + by(7) * 0.8 + less * 1.2, 1.8 + by(8))};
            if (side < 0) std::reverse(outline.begin(), outline.end());
            return outline;
        };
        const double middle = kMiddle + side * tip;
        // The rock closes the back of the cap and the wall closes the back of the rock.
        to.inlaid().plate(cut(0), {middle, foot * 0.4}, -kOut, rock.out, 0.8, tones.light);
        to.inlaid().rock(cut(1), {middle + by(9) * 2, foot * (0.3 + by(10) * 0.2), rock.out + 1.2}, rock.out - 0.5, rock.out + 0.2, tones.mid);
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

// One course of single bricks, as wide as the frame that carries it. They lie in the wall, and one sees no more of their upper sides than what stands out of it.
constexpr double kInWall = -0.2;
void add_course(Modeller& to, const Tones& tones, int seed) {
    constexpr int kBricks = 5;
    constexpr double kEnd = 1, kJoint = 0.5, kHigh = 3.3, kLong = (kWide - 2 * kEnd + kJoint) / kBricks;
    to.block({kEnd + 0.4, kDown - kHigh + 0.3, kInWall}, {kWide - kEnd - 0.4, kDown - 0.1, 0.8}, 0.2, tones.dark);
    for (int i = 0; i < kBricks; i++) {
        const auto by = [&](int which) { return (chance(seed, i, which) - 0.5) * 0.5; };
        to.block({kEnd + i * kLong, kDown - kHigh + by(1) * 0.6, kInWall}, {kEnd + (i + 1) * kLong - kJoint, kDown + by(2) * 0.6, 1.5 + by(3) * 0.6}, 0.35, i == seed % kBricks ? tones.mid : tones.edge);
    }
}

// The sign over stairs that lead down: a wedge points at them, between two panels.
void add_sign(Modeller& to, const Tones& tones) {
    Paint panel = tones.gem, wedge = tones.shine;
    add_stone(to, tones.shade);
    const auto half = [](double less) {
        return Outline{{0.6 + less, 9.4 - less}, {0.6 + less, 4.2 + less * 0.4}, {4 + less * 0.6, 0.8 + less}, {kMiddle, 0.8 + less}};
    };
    to.inlaid().plate(mirrored(half(0), kMiddle), {kMiddle, 5.4}, 2.6, 4, 0.8, tones.edge);
    to.inlaid().plate(mirrored(half(1), kMiddle), {kMiddle, 5.4}, 3.8, 4.1, 0.2, tones.dark);
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double y) { return Dot{kMiddle + side * x, y}; };
        Outline outline{at(13.2, 8), at(13.2, 5.2), at(10.8, 2.9), at(4.6, 2.9), at(4.6, 8)};
        if (side > 0) std::reverse(outline.begin(), outline.end());
        to.inlaid().plate(outline, at(8.8, 5.6), 3.9, 4.5, 0.4, panel, 0.2);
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
        to.capped_block({middle - stone.half, kBehind, stone.low}, {middle + stone.half, stone.out, stone.high - 0.8}, 0.8, stone.low > 0 ? tones.mid : tones.shade);
        to.block({middle - stone.half + 0.2, kBehind, stone.high - 1.7}, {middle + stone.half - 0.2, stone.out + 0.1, stone.high}, 0.8, tones.edge);
    }
}

// Stones that reach into the wall by turns, each with a worn light edge
void add_quoins(Modeller& to, const Tones& tones, double middle) {
    constexpr double kToWay = 3.9;
    struct Quoin { double low, high, reach, out; };
    constexpr Quoin kQuoins[] = {{0, 5.2, 4.6, 3.6}, {5.2, 11, 2.0, 2.9}, {11, 16.8, 4.2, 3.2}, {16.8, 22.8, 1.8, 2.7}};
    const double side = middle < kMiddle ? 1 : -1;
    Paint narrow = tones.mid;
    narrow.light *= 0.92;
    for (const Quoin& stone : kQuoins) {
        const double way = middle + side * kToWay, back = middle - side * stone.reach, left = std::min(way, back), right = std::max(way, back);
        const bool wide = stone.reach > 2;
        to.capped_block({left, kBehind, stone.low}, {right, stone.out, stone.high - 0.7}, 0.8, wide ? tones.mid : narrow);
        to.block({left + 0.2, kBehind, stone.high - 1.7}, {right - 0.2, stone.out + 0.1, stone.high}, 0.8, wide ? tones.light : tones.edge);
    }
}

// A pair of stones in each course, dressed flush under the peaks. The outer one is still rough where it meets
// the rock. The inner four line the opening, close against the wall when one looks back across the threshold.
void add_dressed(Modeller& to, const Tones& tones, double middle, int seed) {
    constexpr int kRows = 4;
    constexpr double kBeds[kRows + 1] = {0, 6.8, 13.6, 19.4, 23.2}, kJoint = 0.1;
    const double side = middle < kMiddle ? 1 : -1;
    const double inner = middle + side * 1.5, outer = middle - side * 4.2;
    to.mounted().block({std::min(outer, inner), kBehind, 0}, {std::max(outer, inner), kJoint, kBeds[kRows]}, 0.06, tones.shade);
    for (int i = 0; i < kRows; i++) {
        const double joint = middle - side * (i % 2 ? 0.9 : 1.6);
        const double high = kBeds[i + 1] - kBeds[i], out = 0.9 + 0.12 * i + 0.22 * chance(seed, i, 1);
        const double down = high * (0.32 + 0.32 * chance(seed, i, 3));
        Modeller front = to.upright({0, 0, kBeds[i + 1]}).mounted();
        const auto stone = [&](double from, double to_edge, double peak, const Paint& paint) {
            const double left = std::min(from, to_edge), right = std::max(from, to_edge);
            front.rock({{left + 0.9, 0}, {right, 0.1}, {right, high}, {left, high - 0.25}, {left, 1.3}}, {peak, down, out}, kJoint, out - 0.46, paint);
        };
        // At a distance the two faces share a ridge along their joint.
        if (to.is_fine()) {
            stone(inner, joint, (inner + joint) / 2, tones.mid);
            stone(outer, joint, (outer + joint) / 2, i % 2 ? tones.edge : tones.light);
        } else {
            stone(inner, outer, joint, tones.mid);
        }
    }
}

// Rough stones on each other, two beside each other, before the dark side of the way
void add_rubble(Modeller& to, const Tones& tones, double middle, int seed) {
    constexpr int kRows = 4;
    constexpr double kEnds[kRows + 1] = {0, 5.6, 11.6, 17.4, 23.2}, kHalf = 4.3, kFront = 1.4, kRound = 0.6, kFootLight = 0.89;
    const double way = middle < kMiddle ? 1 : -1;
    to.block({middle - kHalf + 0.6, kBehind, 0}, {middle + kHalf - 0.6, kFront, kEnds[kRows]}, kRound, tones.shade);
    // They rest on that block, and are as light there as if they went through it. Only an eye that goes around them sees their ends beside it.
    const bool around = AllAround::is_on();
    for (int i = 0; i < kRows * 2; i++) {
        const auto by = [&](int which) { return chance(seed, i, which) - 0.5; };
        const int row = i / 2;
        const bool inner = (i % 2 == 0);
        const double joint = middle + way * (row % 2 ? 1.1 : -0.7) + by(1) * 0.6, end = inner ? middle + way * kHalf : middle - way * kHalf;
        const double left = std::min(joint, end) + 0.15, right = std::max(joint, end) - 0.15, wide = right - left;
        const double low = kEnds[row] + (inner ? 0 : 0.9 + by(2)), high = kEnds[row + 1] - 0.3 + (inner ? 0 : 0.7 + by(3) * 0.6), tall = high - low, out = (inner ? 3 : 3.8) + by(4) * 0.8;
        // In the far model the wall closes the stones. Up close their backs still shade the joints.
        Modeller front = to.is_fine() ? to.upright({0, 0, high}) : to.upright({0, 0, high}).mounted();
        Paint paint = inner ? tones.mid : i % 4 == 1 ? tones.light : tones.edge;
        if (!around) paint.foot = kFootLight;
        // From further away the cuts of its lower corners would be thinner than a pixel.
        const Dot tip{right - 0.6 + by(5) * 0.5, 0.2};
        const Outline stone = to.is_fine() ? Outline{{left + 0.5, 0}, tip, {right, tall * 0.25}, {right, tall - 0.8}, {right - 0.5, tall}, {left + 0.5, tall}, {left, tall - 0.9}, {left, tall * 0.35}}
            : Outline{{left + 0.5, 0}, tip, {right, tall * 0.25}, {right, tall}, {left, tall}, {left, tall * 0.35}};
        front.rock(stone, {left + wide * (0.45 + by(6) * 0.3), tall * (0.36 + by(7) * 0.2), out + 0.7}, around ? kBehind : kFront - kRound, out - 0.5, paint);
    }
}

// Single bricks that stand on each other: no more than an edge for the hole in the wall, whose side one sees behind them. They go out in steps: the higher up, the wider.
void add_bricks(Modeller& to, const Tones& tones, double middle, int seed) {
    constexpr int kBricks = 4;
    constexpr double kInner = 1, kLeast = 1.7, kStep = 0.8, kSide = 1.6, kJoint = 0.45, kHigh = kLintel / kBricks;
    const double way = middle < kMiddle ? 1 : -1, inner = middle + way * kInner, side = inner + way * kSide, under = inner - way * (kLeast - 0.4);
    to.block({std::min(side, under), kBehind, 0}, {std::max(side, under), 0.3, kLintel}, 0.2, tones.dark);
    for (int i = 0; i < kBricks; i++) {
        const auto by = [&](int which) { return (chance(seed, i, which) - 0.5) * 0.3; };
        const double outer = inner - way * (kLeast + i * kStep + by(1));
        to.block({std::min(inner, outer), kInWall, i * kHigh}, {std::max(inner, outer), 1.1 + by(3), (i + 1) * kHigh - kJoint}, 0.35, chance(seed, i, 4) < 0.3 ? tones.edge : tones.mid);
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

// A squared post with the cracks of old wood
void add_squared(Modeller& to, const Tones& tones, double middle) {
    to.block({middle - 4, kBehind, 0}, {middle + 4, 3.2, 23}, 1, tones.mid);
    struct Crack { double at, low, high; };
    for (const Crack& crack : {Crack{-2.1, 1.5, 9}, Crack{-1.9, 11.5, 20.5}, Crack{0.2, 5.5, 15.5}, Crack{1.9, 0.8, 7.5}, Crack{1.8, 13, 22}}) {
        to.block({middle + crack.at, 2.8, crack.low}, {middle + crack.at + 0.45, 3.35, crack.high}, 0.2, tones.shade);
    }
}

// Stones of the wall that have stayed beside a hole, and what has fallen out of it onto the floor
void add_ragged(Modeller& to, const Tones& tones, double middle, int seed, bool on_floor) {
    const double side = middle < kMiddle ? 1 : -1;  // to the hole
    constexpr double kEnds[] = {0, 5.8, 11.4, 17.4, 23};
    for (int i = 0; i < 4; i++) {
        const auto by = [&](int which) { return chance(seed, i, which); };
        const double outer = middle - side * 4.6, inner = middle + side * (1.2 + by(1) * 3.2), left = std::min(outer, inner), right = std::max(outer, inner);
        const double cut = 0.4 + by(2) * 1.6;
        to.tapered({left, kBehind, right, 2.6 + by(3), kEnds[i]}, {left + (side < 0 ? cut : 0), kBehind, right - (side > 0 ? cut : 0), 1.8 + by(4), kEnds[i + 1] + 0.2}, 0.8, i % 2 ? tones.mid : tones.shade);
    }
    for (int i = 0; on_floor && i < 3; i++) {
        const auto by = [&](int which) { return chance(seed + 7, i, which); };
        const double size = 0.8 + by(1), x = middle + side * (2.4 - i * 2.2 + by(2)), y = 3.6 + by(3) * 1.6;
        to.tapered({x - size, y - size, x + size, y + size * 0.8, 0}, {x - size * 0.6, y - size * 0.7, x + size * 0.5, y + size * 0.4, size * 1.2}, 0.4, i % 2 ? tones.shade : tones.mid);
    }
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
    kFrameDyes{{0, 0}, {3, 4}, {1, 4}, {3, 1}, {1, 4}, {5, 1}}, kRubbleDyes{{11, 0}, {0, 0}, {0, 3}, {4, 2}, {0, 3}, {4, 2}}, kLowBoardDyes{{6, 0}, {0, 0}, {3, 1}, {9, 4}, {0, 0}, {9, 4}},
    kSignDyes{{0, 3}, {3, 3}, {3, 1}, {4, 0}, {6, 3}, {16, 4}};
// Of those that a bomb has opened
constexpr Dyes kOpenGemDyes{{0, 3}, {0, 4}, {2, 2}, {0, 0}, {0, 2}, {0, 0}}, kOpenGrilleDyes{{10, 2}, {4, 5}, {3, 5}, {10, 0}, {3, 5}, {10, 0}}, kOpenArchDyes{{2, 7}, {1, 5}, {4, 5}, {0, 0}, {4, 5}, {0, 0}},
    kOpenRingDyes{{3, 2}, {0, 3}, {0, 0}, {3, 0}, {0, 0}, {3, 0}}, kOpenLogDyes{{1, 6}, {0, 3}, {5, 4}, {5, 1}, {5, 4}, {5, 1}}, kOpenClawDyes{{8, 2}, {0, 3}, {6, 3}, {0, 0}, {6, 3}, {0, 0}},
    kOpenBeadDyes{{0, 3}, {0, 4}, {0, 5}, {0, 0}, {0, 5}, {0, 0}}, kOpenBoardDyes{{3, 2}, {0, 3}, {0, 0}, {1, 0}, {0, 0}, {1, 0}}, kBrickDyes{{0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}};

struct Look {
    Over over;
    Beside beside;
    Matter::Kind matter;
    const Dyes *upper, *lower, *open, *open_lower;
    Over over_lower = Over::kBricks;
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Look kLooks[kFloorKinds] = {
    {Over::kJewels, Beside::kQuoins, Matter::kStone, &kGemDyes, &kFrameDyes, &kOpenGemDyes, &kBrickDyes},
    {Over::kGrille, Beside::kPile, Matter::kStone, &kGrilleDyes, &kFrameDyes, &kOpenGrilleDyes, &kBrickDyes},
    {Over::kGrille, Beside::kPile, Matter::kStone, &kGrilleDyes, &kFrameDyes, &kOpenGrilleDyes, &kBrickDyes},
    {Over::kLobes, Beside::kRubble, Matter::kStone, &kArchDyes, &kRubbleDyes, &kOpenArchDyes, &kRubbleDyes, Over::kRocks},
    {Over::kEyes, Beside::kPile, Matter::kWet, &kRingDyes, &kFrameDyes, &kOpenRingDyes, &kBrickDyes},
    {Over::kLog, Beside::kStakes, Matter::kWood, &kLogDyes, &kRubbleDyes, &kOpenLogDyes, &kRubbleDyes, Over::kLog},
    {Over::kClaws, Beside::kPile, Matter::kStone, &kClawDyes, &kFrameDyes, &kOpenClawDyes, &kBrickDyes},
    {Over::kLeaves, Beside::kPile, Matter::kStone, &kBeadDyes, &kFrameDyes, &kOpenBeadDyes, &kBrickDyes},
    {Over::kWaves, Beside::kQuoins, Matter::kStone, &kArchDyes, &kFrameDyes, &kOpenArchDyes, &kBrickDyes},
    {Over::kTimbers, Beside::kSquared, Matter::kWood, &kBoardDyes, &kLowBoardDyes, &kOpenBoardDyes, &kRubbleDyes, Over::kTimbers},
    {Over::kPeaks, Beside::kDressed, Matter::kRough, &kRockDyes, &kRubbleDyes, &kRockDyes, &kRubbleDyes, Over::kRocks},
    {Over::kClaws, Beside::kQuoins, Matter::kStone, &kClawDyes, &kFrameDyes, &kOpenClawDyes, &kBrickDyes},
};

// One finds a door because its frame differs from the wall around it, and not because it is light. So in a lit room its stones have other tones of their wall (wall_styles.h) than
// that has beside them, as in the drawing, and so much light.
struct Stone {
    int tone;
    double light;
};
struct Stones {
    Stone shade, mid, edge, light, claw = mid, slab = light;
};
constexpr Stones kPaler{{2, 1.00}, {3, 1.08}, {4, 0.86}, {3, 1.30}}, kPalest{{3, 1.00}, {4, 0.88}, {4, 1.00}, {4, 1.12}},
    kJointed{{3, 1.00}, {4, 0.78}, {4, 1.00}, {4, 1.12}},  // grey stone as pale as that would be marble without a joint
    kBright{{3, 1.25}, {4, 1.10}, {4, 1.25}, {4, 1.40}},   // rock that is as pale itself
    kPlum{{1, 1.0625}, {1, 1.25}, {3, 0.78}, {4, 1.05}, {4, 1.05}, {1, 1.375}};  // dark stones with worn pale edges, and pale horns
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress. Two have the colours of their drawing (kOfTheWall).
constexpr const Stones* kFrameStones[kFloorKinds] = {&kPalest, &kPaler, &kJointed, &kPalest, &kJointed, nullptr, &kPalest, &kPaler, &kPalest, nullptr, &kBright, &kBright};

const Look& look_of(const DoorFrame& frame) { return kLooks[std::clamp(frame.kind, 0, kFloorKinds - 1)]; }
bool is_hole(const DoorFrame& frame) { return frame.look == DoorLook::kBlown || frame.look == DoorLook::kBreach; }

Tones tones_of(const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Dyes& dyes = frame.look == DoorLook::kExit ? kSignDyes : is_hole(frame) ? *(frame.lower ? look.open_lower : look.open)
        : *(frame.lower ? look.lower : look.upper);
    const int kind = std::clamp(frame.kind, 0, kFloorKinds - 1);
    const double quiet = kQuiet[kind];
    const auto paint = [&](const Dye& dye, double light) { return Paint{static_cast<double>(dye.along), static_cast<double>(dye.down), look.matter, light}; };
    Tones tones{paint(dyes.dark, quiet), paint(dyes.shade, quiet), paint(dyes.mid, quiet), paint(dyes.light, quiet), paint(dyes.gem, 1), paint(dyes.shine, 1), paint(dyes.light, quiet)};
    // They are cut from the stone of the wall, and so is what is left around a hole. Only where no light gets is it dark, as in the joints of a wall. So are those that the
    // breach in the castle's wall has left: the game's drawing has nothing where its stones would be.
    const bool lies = frame.side == WallFrame::kSouth;
    if (kOfTheWall[kind]) {
        tones.dark = wall_paint(kind, 0, 0.7);
        tones.shade = own_paint(kind, 0.82, lies);
        tones.mid = tones.edge = tones.light = own_paint(kind, 0.95, lies);
    }
    tones.claw = tones.mid;
    tones.slab = tones.light;
    // A hole stays one in its wall, and what the dark of a room hides stays hidden.
    if (!kOfTheWall[kind] || is_hole(frame) || frame.dark) return tones;
    const Stones& stones = has_dark_frame(frame) ? kPlum : *kFrameStones[kind];
    const auto cut = [&](const Stone& stone) { return toned_paint(kind, stone.tone, stone.light, lies); };
    tones.shade = cut(stones.shade);
    tones.mid = cut(stones.mid);
    tones.edge = cut(stones.edge);
    tones.light = cut(stones.light);
    tones.claw = cut(stones.claw);
    tones.slab = cut(stones.slab);
    return tones;
}

bool is_aside(const DoorFrame& frame) { return frame.side == WallFrame::kWest || frame.side == WallFrame::kEast; }

}  // namespace

// The high walls over the sand are the palest of all beside their doors, so a pale frame is lost there. The low ones in the south and those around a lower floor are dark.
bool has_dark_frame(const DoorFrame& frame) {
    constexpr int kSand = 6;
    return frame.kind == kSand && frame.look == DoorLook::kFramed && !frame.lower && !frame.dark && frame.side != WallFrame::kSouth;
}

bool is_thin(const DoorFrame& frame) { return frame.lower && frame.look == DoorLook::kFramed && look_of(frame).over_lower == Over::kBricks; }

void build_door_piers(Modeller& to, const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Tones tones = tones_of(frame);
    // One looks along a wall at a side. What stands out far there would hide the opening.
    constexpr double kFlat = 0.55, kBack = -1.2, kAlongSteps = 0.83, kOutOfSteps = 0.7;
    const bool low = frame.side == WallFrame::kSouth;
    Modeller flat = low ? laid_on_steps(to, kAlongSteps, kOutOfSteps) : to.laid({0, is_aside(frame) ? kBack : 0, 0}, {0, is_aside(frame) ? kFlat : 1, 0}, {0, 0, 1});
    for (const double side : {-1.0, 1.0}) {
        const double middle = kMiddle + side * kFromMiddle;
        const int seed = frame.kind * 4 + frame.side * 64 + (side > 0);
        switch (is_hole(frame) ? Beside::kRagged : is_thin(frame) ? Beside::kBricks : look.beside) {
            case Beside::kPile: add_pile(flat, tones, middle); break;
            case Beside::kQuoins: add_quoins(flat, tones, middle); break;
            case Beside::kStakes: add_stakes(flat, tones, middle); break;
            case Beside::kSquared: add_squared(flat, tones, middle); break;
            case Beside::kDressed: add_dressed(flat, tones, middle, seed); break;
            case Beside::kRubble: add_rubble(flat, tones, middle, seed); break;
            case Beside::kBricks: add_bricks(flat, tones, middle, seed); break;
            case Beside::kRagged: add_ragged(flat, tones, middle, seed, !low); break;
        }
    }
}

void build_door_lintel(Modeller& to, const DoorFrame& frame) {
    const Look& look = look_of(frame);
    const Tones tones = tones_of(frame);
    constexpr double kTop = 33.6;
    // In a wall at the side it leans further back and stands out less. In a low one it lies.
    Modeller face = frame.side == WallFrame::kSouth ? to.laid({0, -26.6, 10.6}, {0, 0.72, -0.16}, {0, 0.12, 0.56})
        : is_aside(frame) ? to.laid({0, -1.2, kTop + 0.6}, {0, 0.17, -(kTop - kLintel) / kDown}, {0, 0.55, 0.09}) : to.laid({0, 0, kTop}, {0, 0, -(kTop - kLintel) / kDown}, {0, 1, 0});
    // The stones of a hole leave gaps. Against the cut in a storey they show the face of the wall behind them, which has a back and narrow rims, too.
    if (is_hole(frame) && AllAround::is_on()) {
        face.surface(1, 1, tones.dark, [](double x, double y) { return Vector{5 + 22 * x, 0.6 + 9.9 * y, -kOut - 0.1}; });
        face.surface(1, 3, tones.dark, [](double x, double y) { return Vector{27 - 22 * x, y < 0.5 ? 0.6 : 10.5, -kOut - (y > 0 && y < 1 ? 0.4 : 0.1)}; });
    } else if (is_hole(frame) && frame.side == WallFrame::kSouth) face.block({1.5, 0.6, -1.4}, {30.5, kDown - 1, 0.3}, 0.3, tones.dark);
    switch (is_hole(frame) ? Over::kBroken : frame.look == DoorLook::kExit ? Over::kSign : frame.lower ? look.over_lower : look.over) {
        case Over::kJewels: add_jewels(face, tones, frame.side == WallFrame::kSouth); break;
        case Over::kGrille: add_grille(face, tones); break;
        case Over::kLobes: add_lobes(face, tones); break;
        case Over::kWaves: add_waves(face, tones); break;
        case Over::kEyes: add_eyes(face, tones, far_end_of(frame)); break;
        case Over::kLog: add_log(face, tones); break;
        case Over::kClaws: add_claws(face, tones); break;
        case Over::kLeaves: add_leaves(face, tones); break;
        case Over::kTimbers: add_timbers(face, tones); break;
        case Over::kPeaks: add_peaks(face, tones, far_end_of(frame), is_aside(frame)); break;
        case Over::kRocks: add_rocks(face, tones, frame.kind); break;
        case Over::kBricks: add_course(face, tones, frame.kind); break;
        case Over::kSign: add_sign(face, tones); break;
        case Over::kBroken: add_broken(face, tones, frame.kind); break;
    }
}

}  // namespace beyond
