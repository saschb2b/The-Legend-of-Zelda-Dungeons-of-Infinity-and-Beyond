#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/crystals.h"
#include "view/furniture.h"
#include "view/solids.h"

// What stands on tables and counters. The foot of each picture is at 0, and the table lies there.

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light); }
Paint clay(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kGlaze, light, 0.7); }
Paint glass(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kGlass, light, 0.8); }

// A bottle is known by its outline, and from above one sees little more than its cork. So those of odd shapes lean back like the drawing of a statue,
// until they face the viewer. Here y goes to the viewer and z from the foot to the cork. It stands there, and is as thick as this. For an eye that goes
// around them they stand upright.
Modeller as_seen(const Modeller& to, double x, double y, double thick) {
    if (AllAround::is_on()) return to.laid({x, y - 0.6, 0}, {0, 1, 0}, {0, 0, 1});
    return to.laid({x, y + 0.559 * thick, 0.829 * thick}, {0, 0.559, 0.829}, {0, -0.829, 0.559});
}

// A round flask with two green bands around what glows in it like a fire. Its neck is thin and as light as that, and the light on its belly is there in
// every quality: or else, from above, it is a bun with a thick lid.
void add_potion(Modeller& to, int) {
    const Paint red = glass(Box::kScarlet, 1.05), fire = glass(Box::kAmber, 1.25), green = glass(Box::kLeaf, 1.1), white = glass(Box::kLinen, 1.2), grey = glass(Box::kGreyLinen, 0.75);
    Modeller on = as_seen(to, 4.4, -1.6, 3.2);
    on.turned(0, 0, {{2.4, 0}, {3.4, 0.7}, {3.9, 2.2}, {3.9, 3.8}, {3.2, 5.4}, {1.9, 6.5}, {1.2, 7}}, red);
    on.turned(0, 0, {{1.5, 6.6}, {1.1, 7.3}, {1.05, 9.8}}, red);
    on.turned(0, 0, {{3.6, 1}, {3.94, 1.6}, {3.96, 2.1}, {3.8, 2.2}}, green);
    on.turned(0, 0, {{3.3, 5.3}, {2.8, 6}, {2.4, 6.4}, {2.1, 6.5}}, green);
    on.ball({-0.2, 2.7, 3.8}, {2.3, 1.32, 1.3}, fire);
    on.ball({-0.7, 3.55, 4.3}, {0.8, 0.5, 0.6}, white);
    on.turned(0, 0, {{1.4, 9.4}, {2.2, 9.9}, {2.3, 11.7}, {1.9, 12.2}, {0.1, 12.3}}, white);
    on.ball({0, 1.6, 11.4}, {1.2, 0.8, 0.45}, grey);
}
// A goblet of silver. Who looks down into it sees how deep it is: that is the dark spot in the middle of its drawing.
void add_goblet(Modeller& to, int) {
    constexpr double kX = 3.6, kY = -4;
    const Paint silver = painted(Box::kPaleSteel, Matter::kSteel, 0.85), inside = painted(Box::kSteel, Matter::kSteel, 0.55);
    to.turned(kX, kY, {{1.7, 6.6}, {1.2, 5.6}, {0.01, 5.2}}, iron(Box::kBlack));
    to.turned(kX, kY, {{1.95, 8}, {1.7, 6.6}}, inside);
    to.turned(kX, kY, {{2.4, 0}, {2.4, 0.5}, {1.5, 1.2}, {0.65, 1.9}, {0.55, 3}, {1, 3.7}, {2, 4.7}, {2.4, 6}, {2.35, 7.8}, {2.2, 8.1}, {1.95, 8}}, silver);
}
void add_first_beer(Modeller& to, int) { add_beer(to, {5, -2.4, 0}); }
void add_far_beer(Modeller& to, int) { add_beer(to, {8, -2.4, 0}); }
void add_near_beer(Modeller& to, int) { add_beer(to, {4, -2.4, 0}); }

void add_large_dish(Modeller& to, int) { add_green_dish(to, {11, -7.4, 0}, 8, wood(Box::kHoney, 0.9)); }
void add_small_dish(Modeller& to, int) { add_green_dish(to, {8, -7, 0}, 7.6, wood(Box::kCopper, 0.86)); }

// An iron bowl with a red cloth in it, on which lie the stones that are for sale
void add_basket(Modeller& to, double x, PaintBox::Colour colour, PaintBox::Colour second, int seed) {
    constexpr double kSize = 6.6;
    const Vector foot{x, -kSize * 0.85, 0};
    to.turned(foot.x, foot.y, {{3.6, 0}, {5.8, 1.6}, {kSize, 4}, {kSize * 0.94, 4.3}, {kSize * 0.86, 3.6}, {0.01, 3.4}}, iron(Box::kSoot, 1.5), 0.84);
    to.plate(oval({foot.x, foot.y}, kSize * 0.86, kSize * 0.72, to.is_fine() ? 16 : 10), {foot.x, foot.y}, 3, 4.4, 0.6, painted(Box::kDarkRosy, Matter::kCloth, 0.75), 0.8);
    const int stones = to.is_fine() ? 7 : 4;
    for (int i = 0; i < stones; i++) {
        const double angle = i * 2.4 + 6 * chance(seed, 1, 232), far = i ? kSize * 0.60 : 0, own = chance(seed, i, 233);
        const double at_x = std::cos(angle) * far, at_y = std::sin(angle) * far * 0.8;
        add_crystal(to, {foot.x + at_x, foot.y + at_y, 3.8}, {1.3 + 0.7 * own, 4 + 2.6 * own, at_x * 0.4, at_y * 0.3, i % 3 == 1 ? second : colour});
    }
}
void add_emeralds(Modeller& to, int seed) { add_basket(to, 10, Box::kEmerald, Box::kEmerald, seed); }
void add_ores(Modeller& to, int seed) { add_basket(to, 11, Box::kOre, Box::kPaleOre, seed); }
void add_hammer(Modeller& to, double x, double y, double turn) {
    // It lies there. Its handle points to the front.
    const double side = std::cos(turn), down = std::sin(turn);
    to.rod({{{x + side * 1, y + down * 1, 1.3}, 0.6}, {{x + side * 7.4, y + down * 7.4, 0.9}, 0.75}}, wood(Box::kOchre, 1.05));
    to.rod({{{x + down * 3, y - side * 3, 1.6}, 1.6}, {{x + down * 1.4, y - side * 1.4, 1.6}, 1.2}, {{x - down * 1.4, y + side * 1.4, 1.6}, 1.2}, {{x - down * 3, y + side * 3, 1.6}, 1.6}}, iron(Box::kDullSteel));
}
void add_violets(Modeller& to, int seed) {
    add_basket(to, 9, Box::kAmethyst, Box::kPaleAmethyst, seed);
    add_hammer(to, 16.6, -5.2, 1.9);
}
void add_loose(Modeller& to, std::initializer_list<Dot> places, PaintBox::Colour colour, int seed) {
    int i = 0;
    for (const Dot& at : places) {
        const double own = chance(seed, i, 234), lean = i++ % 2 ? 2.6 : -2.6;
        add_crystal(to, {at.x, at.y, 0}, {1.2 + 0.5 * own, 3.6 + 1.6 * own, lean, 0.6, colour});
    }
}
void add_loose_emeralds(Modeller& to, int seed) {
    add_loose(to, {{4.4, -9}, {9.4, -12}}, Box::kEmerald, seed);
    add_hammer(to, 6.4, -6.6, 0.8);
}
void add_loose_ores(Modeller& to, int seed) { add_loose(to, {{6, -10.4}, {9, -7.6}, {11.4, -6}, {6, -3}}, Box::kPaleOre, seed); }
void add_loose_violets(Modeller& to, int seed) { add_loose(to, {{9.4, -9.6}, {5, -4.4}}, Box::kAmethyst, seed); }

// It counts what guests have to pay. The keys rise towards its back, and the lowest of them shine green.
void add_till(Modeller& to, int) {
    const Paint body = painted(Box::kPaleMauve, Matter::kSteel, 0.80), edge = painted(Box::kPaleMauve, Matter::kSteel, 1.05), low = painted(Box::kMauve, Matter::kSteel, 0.62), dark = iron(Box::kSoot, 1.1);
    to.block({1.8, -9.8, 0}, {14.2, -0.4, 1.2}, 0.4, dark);
    to.block({2, -9.4, 0.8}, {14, -0.6, 4}, 0.5, low);
    if (to.is_fine()) to.block({6.6, -0.9, 1.8}, {9.4, -0.2, 2.6}, 0.2, edge);
    // Its two sides, which rise to the back, and between them the slope with the keys
    constexpr double kFront = -1.2, kBack = -9.2, kLow = 5, kHigh = 11.4;
    for (const double x : {2.0, 12.6}) {
        to.surface(1, 1, edge, [&](double across, double below) { return Vector{x + 1.4 * across, kBack + (kFront - kBack) * below, kHigh + (kLow - kHigh) * below + 0.5}; });
        to.surface(1, 1, body, [&](double across, double below) { return Vector{x + 1.4 * across, kFront, (kLow + 0.5) + (3.6 - kLow - 0.5) * below}; });
    }
    to.surface(1, 1, dark, [&](double across, double below) { return Vector{3.4 + 9.2 * across, kBack + (kFront - kBack) * below, kHigh + (kLow - kHigh) * below}; });
    to.surface(1, 1, body, [&](double across, double below) { return Vector{3.4 + 9.2 * across, kFront, kLow + (3.6 - kLow) * below}; });
    if (AllAround::is_on()) {
        // Its ends and its back, with a slit for the paper
        constexpr double kFoot = 3.6, kTop = kHigh + 0.5, kStep = kLow + 0.5;
        add_sheet(to, {14, kFront, kStep}, {14, kBack, kTop}, {14, kFront, kFoot}, {14, kBack, kFoot}, body);
        add_sheet(to, {2, kBack, kTop}, {2, kFront, kStep}, {2, kBack, kFoot}, {2, kFront, kFoot}, body);
        add_sheet(to, {14, kBack, kTop}, {2, kBack, kTop}, {14, kBack, kFoot}, {2, kBack, kFoot}, body);
        Modeller behind = seen_from(to, Side::kBack, 2, kBack, 12, 8);
        behind.block({1.4, -kHigh + 0.4, -0.4}, {10.6, -kFoot - 1.2, 0.35}, 0.3, low);
        behind.block({3, -kHigh + 1.6, 0}, {9, -kHigh + 2.3, 0.5}, 0.1, dark);
    }
    const auto slope = [&](double down) { return Vector{0, kBack + (kFront - kBack) * down, kHigh + (kLow - kHigh) * down}; };
    const int rows = to.is_fine() ? 4 : 2, columns = to.is_fine() ? 4 : 2;
    for (int i = 0; i < rows * columns; i++) {
        const int row = i / columns, column = i % columns;
        const Vector at = slope((row + 0.5) / rows * 0.92 + 0.04);
        const double wide = 8.8 / columns, x = 3.7 + (column + 0.5) * wide;
        const bool is_green = row == rows - 1 && column < columns / 2;
        to.block({x - wide * 0.38, at.y - 0.7, at.z - 0.3}, {x + wide * 0.38, at.y + 0.7, at.z + 0.7}, 0.2, is_green ? painted(Box::kLeaf, Matter::kGlaze, 0.9) : painted(Box::kLinen, Matter::kGlaze, (row + column) % 2 ? 0.9 : 0.66));
    }
}
void add_brown_jug(Modeller& to, int) { add_ring_jug(to, {4.6, -2.8, 0}, 3.3, Box::kSpice); }
void add_mug(Modeller& to, double x, double y, PaintBox::Colour colour) {
    const Paint paint = clay(colour);
    if (to.is_fine()) to.rod({{{x + 1.7, y, 3.4}, 0.35}, {{x + 3, y + 0.1, 2.8}, 0.35}, {{x + 1.9, y + 0.2, 1}, 0.35}}, paint);
    to.turned(x, y, {{1.8, 0}, {2.1, 1.2}, {2.1, 3.6}, {1.8, 4}, {1.6, 3.4}, {0.01, 3.2}}, paint, 0.88);
}
void add_cup(Modeller& to, int) { add_mug(to, 4.6, -3, Box::kRose); }
// Tins, their lids cut open. Whatever is painted here has to be known in the coloured light of the arcade, too, where it lies on the carpet.
Paint lively(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kClay, light); }
void add_tin(Modeller& to, double x, double y, double high, PaintBox::Colour colour) {
    const Paint steel = painted(Box::kPaleSteel, Matter::kSteel, 0.95);
    add_half(to, {x, y, 0}, {{2, 0}, {2, high}}, lively(colour, 0.95));
    to.plate(oval({x, y}, 2.1, 1.85, to.is_fine() ? 12 : 8), {x, y}, high - 0.5, high + 0.2, 0.2, steel);
    if (to.is_fine()) to.plate(oval({x, y}, 1.4, 1.2, 10), {x, y}, high + 0.1, high + 0.3, 0.05, iron(Box::kSoot));
}
void add_tins(Modeller& to, int) {
    add_tin(to, 5, -8.6, 5.4, Box::kLeaf);
    to.rod({{{5.2, -8.6, 5}, 0.4}, {{6, -9, 8.6}, 0.4}}, lively(Box::kScarlet));  // with a straw
    add_tin(to, 9.4, -4.4, 5.4, Box::kLeaf);
    to.rod({{{1.8, -1.6, 0.4}, 0.4}, {{6.6, -1, 0.4}, 0.45}}, lively(Box::kPine));
}
// A taco with a lot of salad in it, and a tin of something to go with it
void add_leftovers(Modeller& to, int) {
    const Paint shell = lively(Box::kTopaz);
    const bool fine = to.is_fine();
    Modeller there = to.leaning({10.2, -1.4, 0}, 0.55);
    // It lies on its round side, and its open one is turned a little towards the tin.
    constexpr double kSize = 4.8, kAcross = 0.80, kUp = 0.60;
    const auto place = [&](double across, double up) { return Dot{kAcross * across - kUp * up, -kSize - kUp * across - kAcross * up}; };
    const auto put_half = [&](double raised, double from, double till, double round, double bulge) {
        Outline half;
        const int pieces = fine ? 12 : 6;
        for (int i = 0; i <= pieces; i++) {
            const double angle = kPi * (0.5 - static_cast<double>(i) / pieces);
            half.push_back(place(kSize * std::sin(angle), raised - kSize * std::cos(angle)));
        }
        there.plate(half, place(0, raised - kSize * 0.4), from, till, round, shell, bulge);
    };
    put_half(1.4, -2.6, -1.9, 0.3, 0);
    // Leaves lie over each other, and some of them hang out at the front.
    const int leaves = fine ? 11 : 6;
    for (int i = 0; i < leaves; i++) {
        const double up = 0.1 + 0.45 * (i * 5 % 3), out = -1.5 + 0.55 * (i * 3 % 4);
        const Dot at = place(-3.8 + 7.4 * i / (leaves - 1), up);
        there.ball({at.x, at.y, out}, {fine ? 0.9 : 1.4, 1.3, 0.7}, lively(i % 3 == 1 ? Box::kForest : Box::kLeaf));
    }
    if (fine) {
        for (const double across : {-2.2, 0.4, 2.4}) {
            const Dot at = place(across, 1.3);
            there.ball({at.x, at.y, 0}, {0.6, 0.5, 0.4}, lively(Box::kLinen));
        }
    }
    put_half(0, -0.3, 0.6, 0.4, 0.8);
    add_tin(to, 3.4, -2.6, 6, Box::kJade);
    if (fine) {
        for (const Dot& at : {Dot{12.4, 0}, Dot{14, -0.8}}) to.ball({at.x, at.y, 0.2}, {0.4, 0.35, 0.25}, shell);
    }
}

// It is not for sale.
void add_knife(Modeller& to, int) {
    Modeller flat = to;
    const Paint blade = painted(Box::kPaleSteel, Matter::kSteel, 0.9);
    flat.plate({{4, -4.8}, {5.6, -5.4}, {18.4, -5.2}, {18.4, -2.6}, {6, -2.6}}, {12, -4}, 0.3, 0.9, 0.25, blade);
    to.rod({{{19.4, -6.4, 0.9}, 0.7}, {{19.6, -1.4, 0.9}, 0.7}}, painted(Box::kGold, Matter::kGold, 0.8));
    to.rod({{{19.6, -3.9, 0.9}, 0.8}, {{26, -3.8, 0.9}, 0.95}, {{27.6, -3.8, 0.9}, 1.2}}, wood(Box::kWine));
}

// A smith has just laid it there. It is yellow in its middle, and red where it has begun to cool.
void add_hot_iron(Modeller& to, int) {
    const auto hot = [](PaintBox::Colour colour) { return painted(colour, Matter::kFire); };
    to.block({4.2, -5.6, 0}, {27.8, -0.2, 0.7}, 0.3, iron(Box::kBlack, 0.9));
    to.block({4.8, -5.2, 0.5}, {27.2, -0.7, 2.4}, 0.7, hot(Box::kGlow));
    to.plate(rounded(6.4, -4.5, 25.6, -1.4, 1.3), {16, -3}, 2.2, 2.7, 0.3, hot(Box::kHotGlow));
    if (to.is_fine()) to.plate(rounded(9.4, -3.7, 22.4, -2.2, 0.7), {16, -3}, 2.6, 2.85, 0.1, hot(Box::kHottestGlow));
}

constexpr VillageBody kThings[] = {
    {125, 8, add_potion, 4.4, -2.6, 5.4, 4, true}, {126, 8, add_goblet, 3.6, -3.8, 3.6, 3, true}, {117, 14, add_first_beer, 5, -2, 4.2, 3.2, true}, {120, 14, add_large_dish, 11, -7, 10, 8.4, true},
    {122, 14, add_far_beer, 8, -2, 4.2, 3.2, true}, {120, 62, add_emeralds, 10, -5, 8.4, 6.6, true}, {122, 62, add_loose_emeralds, 8, -6, 7, 6, true}, {124, 62, add_ores, 11, -5, 8.4, 6.6, true},
    {126, 62, add_loose_ores, 8.6, -6, 6, 5.6, true}, {128, 62, add_loose_violets, 7, -6, 6, 5, true}, {129, 62, add_violets, 11, -5, 10.4, 6.6, true}, {52, 86, add_till, 8, -4.4, 8.4, 6.6, false},
    {52, 88, add_near_beer, 4, -2, 4.2, 3.2, true}, {53, 88, add_brown_jug, 4.6, -2.4, 5, 3.8, true}, {50, 90, add_small_dish, 8, -6.6, 9.6, 8, true}, {52, 90, add_tins, 7.2, -5.6, 7, 6, true},
    {51, 92, add_cup, 4.8, -2.8, 4, 3.2, true}, {52, 92, add_leftovers, 7.4, -3.6, 8.4, 5.6, true},
    {9, 93, add_knife, 16, -3.6, 14, 3.2, false}, {116, 62, add_hot_iron, 16, -2.6, 13.6, 4.4, false}};

}  // namespace

// Beer, or something stronger, in brown glass with a cap of silver. Light runs down its side, and somebody has written its label. Who looks down at a
// bottle sees it shorter than it is, so this one is as tall as it takes to look like the drawing.
void add_beer(Modeller& to, const Vector& foot) {
    constexpr double kBelly = 2.4;
    add_half(to, foot, {{2.1, 0}, {kBelly, 0.8}, {kBelly, 8}, {1.3, 10.4}, {1.15, 13.2}}, glass(Box::kSpice, 1.25));
    if (to.is_fine()) {
        // On the glass, between two angles that are counted from the right
        const auto stick = [&](double from, double till, double low, double high, const Paint& paint) {
            to.surface(3, 1, paint, [&](double across, double below) {
                const double angle = kPi * (from + (till - from) * across);
                return Vector{foot.x + std::cos(angle) * (kBelly + 0.1), foot.y + std::sin(angle) * (kBelly + 0.1) * 0.9, foot.z + high + (low - high) * below};
            });
        };
        stick(0.70, 0.53, 1, 8, painted(Box::kAmber, Matter::kGlass, 1.35));
        stick(0.72, 0.28, 4.2, 6.8, painted(Box::kPaper, Matter::kCloth, 1.75));
    }
    add_half(to, {foot.x, foot.y, foot.z + 12.8}, {{1.45, 0}, {1.35, 1}, {1.4, 4.2}, {1.2, 4.9}, {0.01, 5.1}}, painted(Box::kPaleSteel, Matter::kSteel, 0.85));
}

// Everybody in the village eats this, and nobody says what it is. It still has all of its legs.
void add_green_dish(Modeller& to, const Vector& foot, double size, const Paint& rim) {
    constexpr double kDeep = 1.04;  // as round as it is drawn, for whoever looks down at it
    const Paint black = painted(Box::kBlack, Matter::kGlaze, 1.1), green = painted(Box::kLeaf, Matter::kGlaze, 1.1), brown = painted(Box::kSpice, Matter::kGlaze, 1);
    const auto ring = [&](double part) { return oval({foot.x, foot.y}, size * part, size * part * kDeep, to.is_fine() ? 22 : 10); };
    to.turned(foot.x, foot.y, {{size * 0.60, foot.z}, {size * 0.94, foot.z + 1.2}, {size, foot.z + 2.2}, {size * 0.95, foot.z + 2.6}, {size * 0.78, foot.z + 2}, {0.01, foot.z + 1.6}}, rim, kDeep);
    to.plate(ring(0.76), {foot.x, foot.y}, foot.z + 1.4, foot.z + 2.2, 0.1, black);
    for (const double side : {-1.0, 1.0}) {
        const auto add = [&](double across, double down, const Paint& paint) { to.ball({foot.x + side * across * size, foot.y + down * size, foot.z + 2.2}, {size * 0.09, size * 0.085, 0.6}, paint); };
        add(0.25, -0.46, brown);
        add(0.54, -0.08, green);
        add(0.53, 0.26, brown);
        add(0.25, 0.48, green);
    }
    to.ball({foot.x, foot.y + size * 0.02, foot.z + 2.1}, {size * 0.28, size * 0.27, 1}, brown);
    to.ball({foot.x, foot.y - size * 0.03, foot.z + 2.6}, {size * 0.18, size * 0.24, 1.6}, green);
    if (to.is_fine()) to.cord(ring(0.80), foot.z + 2.3, 0.22, painted(Box::kTan, Matter::kGlaze, 0.8));
}

const VillageBody* find_table_thing(int column, int row) {
    for (const VillageBody& thing : kThings) {
        if (thing.column == column && thing.row == row) return &thing;
    }
    return nullptr;
}

}  // namespace beyond
