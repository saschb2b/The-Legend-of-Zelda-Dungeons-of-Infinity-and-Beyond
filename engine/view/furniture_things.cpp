#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/carpentry.h"
#include "view/chance.h"
#include "view/crystals.h"
#include "view/furniture.h"
#include "view/meals.h"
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
    Modeller on = as_seen(to, 4.4, -1.6, 2.4);
    on.turned(0, 0, {{1.80, 0}, {2.55, 0.52}, {2.92, 1.65}, {2.92, 2.85}, {2.40, 4.05}, {1.42, 4.88}, {0.90, 5.25}}, red);
    on.turned(0, 0, {{1.12, 4.95}, {0.82, 5.48}, {0.79, 7.35}}, red);
    on.turned(0, 0, {{2.70, 0.75}, {2.96, 1.20}, {2.97, 1.58}, {2.85, 1.65}}, green);
    on.turned(0, 0, {{2.48, 3.98}, {2.10, 4.50}, {1.80, 4.80}, {1.58, 4.88}}, green);
    on.ball({-0.15, 2.02, 2.85}, {1.72, 0.99, 0.98}, fire);
    on.ball({-0.52, 2.66, 3.22}, {0.60, 0.38, 0.45}, white);
    on.turned(0, 0, {{1.05, 7.05}, {1.65, 7.42}, {1.72, 8.78}, {1.42, 9.15}, {0.08, 9.22}}, white);
    on.ball({0, 1.20, 8.55}, {0.90, 0.60, 0.34}, grey);
}
// A goblet of silver. Who looks down into it sees how deep it is: that is the dark spot in the middle of its drawing.
void add_goblet(Modeller& to, int) {
    constexpr double kX = 3.6, kY = -4;
    const Paint silver = painted(Box::kPaleSteel, Matter::kSteel, 0.85), inside = painted(Box::kSteel, Matter::kSteel, 0.55);
    to.turned(kX, kY, {{1.7, 6.6}, {1.2, 5.6}, {0.01, 5.2}}, iron(Box::kBlack));
    to.turned(kX, kY, {{1.95, 8}, {1.7, 6.6}}, inside);
    to.turned(kX, kY, {{2.4, 0}, {2.4, 0.5}, {1.5, 1.2}, {0.65, 1.9}, {0.55, 3}, {1, 3.7}, {2, 4.7}, {2.4, 6}, {2.35, 7.8}, {2.2, 8.1}, {1.95, 8}}, silver);
}
// Nobody puts them down all alike.
void put_beer(Modeller& to, double x, int seed) { add_beer(to, {x, -2.2, 0}, 0.7 * chance(seed, 5, 235) - 0.35); }
void add_first_beer(Modeller& to, int seed) { put_beer(to, 5, seed); }
void add_far_beer(Modeller& to, int seed) { put_beer(to, 8, seed); }
void add_near_beer(Modeller& to, int seed) { put_beer(to, 4, seed); }

void add_large_dish(Modeller& to, int) { add_soldiers_platter(to, {11, -7.4, 0}, 8); }
void add_small_dish(Modeller& to, int) { add_plain_dish(to, {8, -7, 0}, 7.4); }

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

// It counts what guests have to pay. The seller stands at its left: from him its keys rise to its high back, and the lowest of them shine green. We see it from its side.
// Where he stands at its right, the level has it as in a mirror.
void add_till(Modeller& to, int) {
    constexpr double kWest = 2, kStep = 10.6, kEast = 13, kNorth = -9.6, kSouth = -0.8, kFoot = 3.6, kLow = 5.4, kHigh = 8.6, kBack = 11.2, kFrame = 1.2;
    const Paint body = painted(Box::kPaleMauve, Matter::kSteel, 0.80), edge = painted(Box::kPaleMauve, Matter::kSteel, 1.05), low = painted(Box::kMauve, Matter::kSteel, 0.62), dark = iron(Box::kSoot, 1.1);
    const auto high = [](double x) { return kLow + (kHigh - kLow) * (x - kWest) / (kStep - kWest); };
    const auto slope = [&](double from, double till, double north, double south, double sinks, const Paint& paint) {
        to.surface(1, 1, paint, [&](double across, double below) { return Vector{from + (till - from) * across, north + (south - north) * below, high(from + (till - from) * across) - sinks}; });
    };
    to.block({kWest - 0.2, kNorth - 0.3, 0}, {kEast + 1.2, kSouth + 0.3, 1.2}, 0.4, dark);
    to.block({kWest, kNorth, 0.8}, {kEast + 0.8, kSouth, 4}, 0.5, low);
    if (to.is_fine()) to.block({kWest - 0.5, -6.6, 1.8}, {kWest + 0.2, -3.8, 2.6}, 0.2, edge);
    if (AllAround::is_on()) {
        add_sheet(to, {kStep, kNorth, kHigh}, {kWest, kNorth, kLow}, {kStep, kNorth, kFoot}, {kWest, kNorth, kFoot}, body);
        add_sheet(to, {kWest, kNorth, kLow}, {kWest, kSouth, kLow}, {kWest, kNorth, kFoot}, {kWest, kSouth, kFoot}, body);
    }
    // The keys lie a little deeper than the frame around them.
    constexpr double kSunk = 0.5, kTall = 0.8;
    slope(kWest, kStep, kNorth, kNorth + kFrame, 0, edge);
    slope(kWest, kWest + kFrame, kNorth + kFrame, kSouth - kFrame, 0, edge);
    slope(kWest + kFrame, kStep, kNorth + kFrame, kSouth - kFrame, kSunk, dark);
    // Each stands upright on that board and is as steep as it on top.
    const auto key = [&](double west, double east, double north, double south, const Paint& paint) {
        const auto side = [&](double from_x, double from_y, double to_x, double to_y) {
            const auto at = [&](double x, double y, double up) { return Vector{x, y, high(x) - kSunk + up}; };
            add_sheet(to, at(from_x, from_y, kTall), at(to_x, to_y, kTall), at(from_x, from_y, 0), at(to_x, to_y, 0), paint);
        };
        if (AllAround::is_on()) side(east, north, west, north);
        side(west, north, west, south);
        side(east, south, east, north);
        side(west, south, east, south);
        slope(west, east, north, south, kSunk - kTall, paint);
    };
    const int many = to.is_fine() ? 4 : 2;
    const double wide = (kStep - kWest - kFrame - 0.3) / many, deep = (kSouth - kNorth - 2 * kFrame - 0.4) / many;
    for (int i = 0; i < many * many; i++) {
        const int row = i / many, step = i % many;  // from the wall to the viewer, and up from the seller
        const double x = kWest + kFrame + 0.2 + (step + 0.5) * wide, y = kNorth + kFrame + 0.2 + (row + 0.5) * deep;
        const bool is_green = step == 0 && row >= many / 2;
        key(x - wide * 0.38, x + wide * 0.38, y - deep * 0.40, y + deep * 0.40, is_green ? painted(Box::kLeaf, Matter::kGlaze, 0.9) : painted(Box::kLinen, Matter::kGlaze, (row + step) % 2 ? 0.9 : 0.66));
    }
    slope(kWest, kStep, kSouth - kFrame, kSouth, 0, edge);
    add_sheet(to, {kWest, kSouth, kLow}, {kStep, kSouth, kHigh}, {kWest, kSouth, kFoot}, {kStep, kSouth, kFoot}, body);
    // Its back with the window for the sum, its lid, and the crank at its side
    to.block({kStep, kNorth, kFoot}, {kEast, kSouth, kBack}, 0.5, body);
    if (AllAround::is_on()) to.block({kStep - 0.2, kNorth + 1.6, kHigh + 0.7}, {kStep + 0.1, kSouth - 1.6, kBack - 0.6}, 0.1, dark);
    to.block({kEast, kNorth, kFoot}, {kEast + 1, kSouth, kBack + 0.2}, 0.3, dark);
    to.rod({{{12, kSouth + 0.42, 5.2}, 0.45}, {{12, kSouth + 0.42, 8.8}, 0.45}}, edge);
    if (to.is_fine()) to.rod({{{11.9, -6.8, kBack + 0.6}, 0.8}, {{11.9, -3.6, kBack + 0.6}, 0.8}}, painted(Box::kLinen, Matter::kCloth, 1));
}
void add_brown_jug(Modeller& to, int) { add_ring_jug(to, {4.6, -2.6, 0}, 2.7, Box::kSpice); }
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
    {125, 8, add_potion, 4.4, -2.2, 4.1, 3, true}, {126, 8, add_goblet, 3.6, -3.8, 3.6, 3, true}, {117, 14, add_first_beer, 5, -1.9, 3, 2.4, true}, {120, 14, add_large_dish, 11, -7, 10, 8.4, true},
    {122, 14, add_far_beer, 8, -1.9, 3, 2.4, true}, {120, 62, add_emeralds, 10, -5, 8.4, 6.6, true}, {122, 62, add_loose_emeralds, 8, -6, 7, 6, true}, {124, 62, add_ores, 11, -5, 8.4, 6.6, true},
    {126, 62, add_loose_ores, 8.6, -6, 6, 5.6, true}, {128, 62, add_loose_violets, 7, -6, 6, 5, true}, {129, 62, add_violets, 11, -5, 10.4, 6.6, true}, {52, 86, add_till, 8.2, -4.6, 8.4, 6.4, false},
    {52, 88, add_near_beer, 4, -1.9, 3, 2.4, true}, {53, 88, add_brown_jug, 4.6, -2.3, 4.1, 3.1, true}, {50, 90, add_small_dish, 8, -6.6, 9.6, 8, true}, {52, 90, add_tins, 7.2, -5.6, 7, 6, true},
    {51, 92, add_cup, 4.8, -2.8, 4, 3.2, true}, {52, 92, add_leftovers, 7.4, -3.6, 8.4, 5.6, true},
    {9, 93, add_knife, 16, -3.6, 14, 3.2, false}, {116, 62, add_hot_iron, 16, -2.6, 13.6, 4.4, false}};

}  // namespace

// Beer, or something stronger. Beside whoever drinks it a bottle is as high as a face: 9 pixels, though the game draws 12 of them, because it looks at all things from
// the front. Brown glass that the light goes through, silver around its neck, and a label with a red seal.
void add_beer(Modeller& to, const Vector& foot, double turn) {
    constexpr double kBelly = 1.72, kNeck = 0.68, kFoil = 6.7, kLip = 8.3, kGlued = -0.13;
    const bool fine = to.is_fine();
    const Paint dark = glass(Box::kDullGlow, 0.95), brown = glass(Box::kPumpkinShade, 1.1), amber = glass(Box::kPumpkin, 1.15), silver = painted(Box::kSteel, Matter::kSteel, 1), cap = painted(Box::kPaleSteel, Matter::kSteel, 1);
    // Rings from its foot up. For the game's own eye only the half that this sees is there. For the other one the edges stand a little to one side, so that from no
    // side the back lies exactly behind the front.
    const auto lean = [&](std::initializer_list<Modeller::Ring> rings, const Paint& paint) {
        const std::vector<Modeller::Ring> all(rings);
        const int rows = static_cast<int>(all.size()) - 1;
        const bool is_whole = AllAround::is_on();
        to.surface((fine ? 6 : 3) * (is_whole ? 2 : 1), rows, paint, [&](double across, double below) {
            const Modeller::Ring& ring = all[static_cast<size_t>(rows - std::lround(below * rows))];
            const double angle = is_whole ? kPi * (1.54 - 2 * across) : kPi * (1.06 - 1.12 * across);
            return foot + Vector{std::cos(angle) * ring.radius, std::sin(angle) * ring.radius * 0.9, ring.z};
        });
    };
    lean({{kBelly * 0.90, 0}, {kBelly, 0.42}}, dark);
    if (fine) lean({{kBelly, 0.42}, {kBelly, 4.75}, {kBelly * 0.80, 5.55}, {kNeck * 1.18, 6.2}, {kNeck, kFoil}}, brown);
    else lean({{kBelly, 0.42}, {kBelly, 4.7}, {kNeck * 1.18, 6.1}, {kNeck, kFoil}}, brown);
    // On its side, a hair before the glass. `part` is one of half a turn, from the east over the south.
    const auto on = [&](double part, double radius, double z) {
        const double angle = kPi * part + turn;
        return foot + Vector{std::cos(angle) * (radius + 0.05), std::sin(angle) * (radius + 0.05) * 0.9, z};
    };
    // Where the light comes through, the beer is as bright as amber. It follows the glass into the neck and grows narrow at both ends.
    struct Lit {
        double z, radius, half;
    };
    const double shoulder = fine ? kBelly * 0.80 : 1.18;
    const Lit all[] = {{0.7, kBelly, 0.008}, {1.5, kBelly, 0.032}, {4.72, kBelly, 0.036}, {5.55, shoulder, 0.034}, {6.15, kNeck * 1.2, 0.02}, {6.5, kNeck * 1.08, 0.01}};
    constexpr int kLast = static_cast<int>(std::size(all)) - 1;
    const double flat = !AllAround::is_on() ? 1 : fine ? 0.97 : 0.88;  // There it lies between two edges of the glass, which is flat between them.
    to.surface(1, kLast, amber, [&](double across, double below) {
        const Lit& lit = all[kLast - std::lround(below * kLast)];
        return on(0.70 + (1 - across * 2) * lit.half * (fine ? 1 : 1.6), lit.radius * flat, lit.z);
    });
    // Its ends lie close to the glass, or one would see its back from behind the bottle.
    const auto band = [&](double from, double till, double low, double high, double out, int columns, const Paint& paint) {
        to.surface(columns, 1, paint, [&](double across, double below) {
            const bool is_end = across < 0.01 || across > 0.99;
            return on(till + (from - till) * across, kBelly + (is_end ? kGlued : out), high + (low - high) * below);
        });
    };
    band(0.22, 0.82, 1.7, 4, 0.03, fine ? 6 : 3, painted(Box::kPaper, Matter::kCloth, 1.42));
    if (fine) {
        band(0.22, 0.82, 1.7, 1.98, 0.06, 6, painted(Box::kOchre, Matter::kCloth, 1.1));
        to.surface(2, 2, painted(Box::kScarlet, Matter::kCloth, 1.05), [&](double across, double below) {
            const double side = 1 - across * 2, up = 1 - below * 2;
            return on(0.52 + side * 0.105 * (up == 0 ? 1 : 0.62), kBelly + 0.07, 3 + up * 0.62 * (side == 0 ? 1 : 0.62));
        });
        lean({{kNeck + 0.04, kFoil}, {kNeck + 0.08, kLip}}, silver);
        lean({{kNeck + 0.22, kLip}, {kNeck + 0.18, kLip + 0.52}, {0.01, kLip + 0.66}}, cap);
    } else {
        lean({{kNeck + 0.08, kFoil}, {kNeck + 0.08, kLip}}, silver);
        lean({{kNeck + 0.24, kLip}, {kNeck + 0.22, kLip + 0.5}, {0.01, kLip + 0.66}}, cap);
    }
}

const VillageBody* find_table_thing(int column, int row) {
    for (const VillageBody& thing : kThings) {
        if (thing.column == column && thing.row == row) return &thing;
    }
    return nullptr;
}

}  // namespace beyond
