#include <algorithm>
#include <cmath>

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
// until they face the viewer. Here y goes to the viewer and z from the foot to the cork. It stands there, and is as thick as this.
Modeller as_seen(const Modeller& to, double x, double y, double thick) { return to.laid({x, y + 0.559 * thick, 0.829 * thick}, {0, 0.559, 0.829}, {0, -0.829, 0.559}); }

// A round flask with two green bands around what glows in it like a fire
void add_potion(Modeller& to, int) {
    const Paint red = clay(Box::kScarlet, 1.25), fire = clay(Box::kTopaz, 0.95), green = clay(Box::kLeaf), white = clay(Box::kLinen, 0.95), grey = clay(Box::kGreyLinen, 0.8);
    Modeller on = as_seen(to, 4.4, -1.6, 3.2);
    on.turned(0, 0, {{2.4, 0}, {3.4, 0.7}, {3.9, 2.2}, {3.9, 3.8}, {3.2, 5.4}, {1.9, 6.6}, {1.5, 7.6}, {1.5, 9}, {1.9, 9.4}}, red);
    on.turned(0, 0, {{3.6, 1}, {3.94, 1.6}, {3.96, 2.1}, {3.8, 2.2}}, green);
    on.turned(0, 0, {{3.3, 5.3}, {2.8, 6}, {2.4, 6.4}, {2.1, 6.5}}, green);
    on.ball({-0.2, 2.6, 3.8}, {2.3, 1.5, 1.3}, fire);
    if (to.is_fine()) on.ball({-0.7, 3.8, 4.3}, {0.8, 0.6, 0.6}, white);
    on.turned(0, 0, {{1.9, 9.2}, {2.4, 9.8}, {2.4, 11.6}, {1.9, 12.2}, {0.1, 12.3}}, white);
    if (to.is_fine()) on.ball({0, 1.6, 11.3}, {1.3, 0.9, 0.5}, grey);
}
// A mill for salt: a head with a hole, a thin neck and a foot
void add_salt(Modeller& to, int) {
    const Paint steel = painted(Box::kSteel, Matter::kSteel, 0.85), light = painted(Box::kPaleSteel, Matter::kSteel, 0.8);
    Modeller on = as_seen(to, 3.6, -1.6, 2.2);
    on.turned(0, 0, {{2.4, 0}, {2.5, 0.8}, {2.3, 2}, {1.1, 2.7}, {0.9, 3.5}, {2, 4.2}}, steel);
    on.turned(0, 0, {{1.8, 4}, {2.4, 4.8}, {2.5, 7}, {2, 8.2}, {0.1, 8.5}}, light);
    if (to.is_fine()) on.ball({0, 2.2, 6.2}, {0.8, 0.6, 0.8}, iron(Box::kBlack));
}
// Beer, or something stronger, with a label that somebody has written
void add_beer(Modeller& to, double x) {
    add_half(to, {x, -2.4, 0}, {{2.2, 0}, {2.4, 1}, {2.4, 6}, {1.0, 8.4}, {0.9, 11.6}, {1.2, 12}}, glass(Box::kSpice));
    if (to.is_fine()) add_half(to, {x, -2.26, 0}, {{2.42, 2.6}, {2.42, 5}}, painted(Box::kPaper, Matter::kCloth, 0.95));
    add_half(to, {x, -2.4, 11.6}, {{1.2, 0}, {1.1, 1.4}, {0.01, 1.6}}, painted(Box::kSteel, Matter::kSteel, 0.9));
}
void add_first_beer(Modeller& to, int) { add_beer(to, 5); }
void add_far_beer(Modeller& to, int) { add_beer(to, 8); }
void add_near_beer(Modeller& to, int) { add_beer(to, 4); }

// A stew for everybody, with herbs on it
void add_stew(Modeller& to, double x, double size, PaintBox::Colour rim, int seed) {
    const double y = -size * 0.95;
    to.turned(x, y, {{size * 0.62, 0}, {size * 0.92, 1.6}, {size, 3.6}, {size * 0.96, 4}, {size * 0.84, 3.6}, {size * 0.80, 2.8}, {0.01, 2.8}}, wood(rim, 0.95), 0.86);
    to.plate(oval({x, y}, size * 0.82, size * 0.70, to.is_fine() ? 18 : 10), {x, y}, 2.4, 3.1, 0.1, painted(Box::kUmber, Matter::kGlaze, 0.8));
    const int pieces = to.is_fine() ? 11 : 5;
    for (int i = 0; i < pieces; i++) {
        const double angle = i * 2.4 + 6 * chance(seed, 0, 232), far = size * 0.66 * std::sqrt((i + 0.4) / pieces);
        const Vector at{x + std::cos(angle) * far, y + std::sin(angle) * far * 0.8, 3.1};
        if (i % 3 == 1) to.ball(at, {1.1, 0.9, 0.5}, painted(i % 2 ? Box::kTan : Box::kMeat, Matter::kGlaze));
        else to.ball(at, {0.9, 0.7, 0.4}, painted(i % 2 ? Box::kLeaf : Box::kForest, Matter::kLeaves));
    }
}
void add_large_stew(Modeller& to, int seed) { add_stew(to, 11, 8, Box::kHoney, seed); }
void add_small_stew(Modeller& to, int seed) { add_stew(to, 8, 7.6, Box::kCopper, seed); }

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

// It counts what guests have to pay. The keys rise towards its back.
void add_till(Modeller& to, int) {
    const Paint body = painted(Box::kGreyLinen, Matter::kSteel, 0.62), key = painted(Box::kLinen, Matter::kGlaze, 0.95), dark = iron(Box::kSoot, 1.2);
    to.block({2, -9.4, 0}, {14, -0.6, 3}, 0.6, dark);
    to.block({2.6, -9, 2.6}, {13.4, -5.4, 10.6}, 0.8, body);
    to.surface(1, 1, body, [&](double across, double below) { return Vector{2.8 + 10.4 * across, -5.6 + 4.6 * below, 6.4 - 3 * below}; });
    if (to.is_fine()) {
        for (int i = 0; i < 9; i++) {
            const double x = 4.4 + (i % 3) * 2.4, y = -5 + (i / 3) * 1.4, z = 6.1 - (i / 3) * 0.9;
            to.block({x, y, z}, {x + 1.6, y + 0.9, z + 0.6}, 0.2, key);
        }
        to.rod({{{13.6, -4, 4}, 0.4}, {{15, -3.4, 7}, 0.4}, {{15, -3.2, 8}, 0.9}}, dark);
    }
    Modeller front = to.upright({0, -5.4, 0});
    front.block({4.2, -9.8, 0}, {11.8, -7.6, 0.3}, 0.2, painted(Box::kNight, Matter::kGlass));
    front.block({5, -9.2, 0.3}, {8.4, -8.2, 0.4}, 0.05, painted(Box::kLeaf, Matter::kGlaze));
}
void add_brown_jug(Modeller& to, int) { add_jug(to, {4.6, -2.8, 0}, 9.6, Box::kSpice, false); }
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
    {125, 8, add_potion, 4.4, -2.6, 5.4, 4, true}, {126, 8, add_salt, 3.6, -1.8, 3.6, 2.8, true}, {117, 14, add_first_beer, 5, -2, 4.2, 3.2, true}, {120, 14, add_large_stew, 11, -7, 10, 8.4, true},
    {122, 14, add_far_beer, 8, -2, 4.2, 3.2, true}, {120, 62, add_emeralds, 10, -5, 8.4, 6.6, true}, {122, 62, add_loose_emeralds, 8, -6, 7, 6, true}, {124, 62, add_ores, 11, -5, 8.4, 6.6, true},
    {126, 62, add_loose_ores, 8.6, -6, 6, 5.6, true}, {128, 62, add_loose_violets, 7, -6, 6, 5, true}, {129, 62, add_violets, 11, -5, 10.4, 6.6, true}, {52, 86, add_till, 8, -4.4, 8.4, 6.6, false},
    {52, 88, add_near_beer, 4, -2, 4.2, 3.2, true}, {53, 88, add_brown_jug, 4.6, -2.4, 5, 3.8, true}, {50, 90, add_small_stew, 8, -6.6, 9.6, 8, true}, {52, 90, add_tins, 7.2, -5.6, 7, 6, true},
    {51, 92, add_cup, 4.8, -2.8, 4, 3.2, true}, {52, 92, add_leftovers, 7.4, -3.6, 8.4, 5.6, true},
    {9, 93, add_knife, 16, -3.6, 14, 3.2, false}, {116, 62, add_hot_iron, 16, -2.6, 13.6, 4.4, false}};

}  // namespace

const VillageBody* find_table_thing(int column, int row) {
    for (const VillageBody& thing : kThings) {
        if (thing.column == column && thing.row == row) return &thing;
    }
    return nullptr;
}

}  // namespace beyond
