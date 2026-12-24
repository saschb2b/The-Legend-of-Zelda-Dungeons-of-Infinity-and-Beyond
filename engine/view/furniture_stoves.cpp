#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/rocks.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7, kGrownUp); }
Paint stone(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kStone, light); }
Paint iron(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kIron, light); }
Paint embers(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kFire, light, 1); }

// Stones one above the other, two in every second course
void add_stones(Modeller& to, double left, double back, double right, double front, double low, double high, int courses, int seed) {
    constexpr PaintBox::Colour kStones[] = {Box::kSandStone, Box::kBrown, Box::kTan, Box::kSandStone};
    const double step = (high - low) / courses;
    for (int i = 0; i < courses; i++) {
        const double z = low + i * step, joint = left + (right - left) * (0.42 + 0.2 * chance(seed, i, 221));
        const auto lay = [&](double from, double till, int which) {
            const double own = chance(seed + which, i, 222), out = 0.6 * chance(seed + which, i, 223);
            const Paint paint = stone(kStones[static_cast<size_t>(own * std::size(kStones))], 0.54 + 0.2 * chance(seed + which, i, 224));
            to.block({from + 0.12, back, z + 0.1}, {till - 0.12, front + out, z + step - 0.1}, 0.9, paint);
        };
        if (i % 2) {
            lay(left, joint, 0);
            lay(joint, right, 40);
        } else {
            lay(left, right, 0);
        }
    }
}
// A fireplace of old stones, with a kettle over its embers
void add_fireplace(Modeller& to, int seed) {
    constexpr double kBack = 22.8, kFront = 30.6;
    const Paint soot = stone(Box::kBlack, 0.62), pale = stone(Box::kCreamStone, 0.52), black = iron(Box::kBlack, 1.5);
    to.surface(1, 2, soot, [&](double across, double below) { return Vector{6.6 + 18.8 * across, kBack + 0.8, 33 * (1 - below)}; });
    to.block({6.4, kBack + 0.6, 0}, {25.6, kFront - 0.6, 1.4}, 0.4, stone(Box::kDark, 0.62));
    add_coals(to, {9, kBack + 2}, {23, kFront - 1.4}, 1.2, 1.5, seed);
    to.rod({{{9.4, 28.4, 2.4}, 1.1}, {{22.4, 27, 3}, 1.2}}, wood(Box::kUmber, 0.8));
    to.rod({{{22.8, 28.8, 2.2}, 1}, {{11.6, 27.4, 3.8}, 0.9}}, wood(Box::kUmber, 0.7));
    to.rod({{{16, 26, 33}, 0.35}, {{16, 26, 19.6}, 0.35}}, black);
    to.rod({{{11.6, 26.4, 16.4}, 0.4}, {{13.2, 26.4, 19.4}, 0.4}, {{16, 26.4, 20.2}, 0.4}, {{18.8, 26.4, 19.4}, 0.4}, {{20.4, 26.4, 16.4}, 0.4}}, black);
    to.turned(16, 26.4, {{2.4, 8}, {4.4, 9.4}, {5.2, 12}, {4.6, 15}, {4, 16.2}, {4.6, 17}, {3.8, 17.1}, {3.4, 16}, {0.01, 15.8}}, black, 0.8);
    for (const double x : {0.0, 25.0}) add_stones(to, x, kBack, x + 7, kFront, 0, 31.6, 6, seed + static_cast<int>(x));
    to.block({-0.8, kBack - 0.6, 31.2}, {32.8, kFront + 2, 35}, 1.1, pale);
    add_stones(to, 2.6, kBack, 29.4, kFront - 1.6, 35, 41, 1, seed + 7);
    to.block({1.8, kBack - 0.4, 40.2}, {30.2, kFront - 0.8, 42}, 0.7, stone(Box::kSandStone, 0.6));
}

// Somebody's meal is nearly done.
void add_stove(Modeller& to, int seed) {
    constexpr double kFront = 30.6;
    to.block({1.4, 13.4, 0}, {30.6, kFront - 0.6, 11.4}, 0.8, stone(Box::kDark, 0.80));
    for (const double x : {0.2, 24.6}) add_stones(to, x, 13, x + 7.2, kFront, 0, 11, 2, seed + static_cast<int>(x));
    Modeller front = to.upright({16, kFront - 0.4, 0});
    front.plate(rounded(-7.4, -9.8, 7.4, -1, 2.6), {0, -5.4}, -0.4, 0.8, 0.5, iron(Box::kSoot, 1.4));
    to.block({-0.6, 12.4, 10.8}, {32.6, kFront + 0.9, 13}, 0.9, stone(Box::kCreamStone, 0.54));
    to.block({6.4, 14.4, 12.6}, {25.6, 29, 13.6}, 0.4, iron(Box::kSoot, 1.2));
    if (to.is_fine()) {
        for (const double part : {0.62, 1.0}) to.cord(oval({15.6, 21.8}, 7.2 * part, 6 * part, 18), 13.6, 0.18, iron(Box::kDullSteel));
    }
    to.rod({{{19.6, 19, 15.2}, 0.6}, {{23.4, 16.4, 16.4}, 0.55}, {{26.6, 14.4, 17.2}, 0.8}}, wood(Box::kUmber));
    to.turned(15.4, 21.8, {{4.4, 13.7}, {5.9, 15.4}, {5.5, 15.6}, {4.4, 14.5}, {0.01, 14.4}}, iron(Box::kDullSteel, 0.9), 0.88);
    to.ball({13.4, 22.2, 14.8}, {2.1, 1.7, 0.7}, painted(Box::kMeat, Matter::kClay, 1.1));
    to.ball({17.4, 21.2, 14.6}, {2, 1.7, 0.4}, painted(Box::kLinen, Matter::kGlaze, 0.9));
    to.ball({17.4, 21.2, 15}, {0.8, 0.7, 0.5}, painted(Box::kFlame, Matter::kGlaze));
}

// Steel on six drawers, a hearth ring in its middle, and a towel that dries
void add_kitchen(Modeller& to, int seed) {
    constexpr double kBack = 9, kFront = 24;
    const Paint steel = painted(Box::kSteel, Matter::kSteel, 0.72), dark = wood(Box::kDark);
    to.block({0.8, kBack + 1, 0}, {47.2, kFront - 1.4, 2.4}, 0.4, wood(Box::kUmber));
    to.block({0.2, kBack + 0.4, 2}, {47.8, kFront - 0.4, 13}, 0.6, dark);
    Modeller front = to.upright({0, kFront - 0.4, 0});
    for (int i = 0; i < 6; i++) {
        const double x = 1.4 + (i % 3) * 15.2, y = i < 3 ? -12.4 : -7.4;
        front.block({x, y, -0.4}, {x + 14.6, y + 4.5, 0.7}, 0.5, wood(Box::kBrown, 0.92 + 0.12 * chance(seed, i, 228)));
        front.ball({x + 7.3, y + 2.2, 1.1}, {1, 0.7, 0.7}, painted(Box::kFlame, Matter::kGold, 0.8));
    }
    to.block({-0.8, kBack - 0.4, 12.6}, {48.8, kFront + 1, 15}, 0.8, steel);
    to.plate(oval({24, 16.6}, 6.6, 6.6, to.is_fine() ? 20 : 12), {24, 16.6}, 14.6, 15.4, 0.4, iron(Box::kSoot, 1.2));
    if (to.is_fine()) {
        for (const double radius : {5.1, 2.9, 1.2}) to.cord(oval({24, 16.6}, radius, radius, 16), 15.4, 0.3, iron(Box::kDullSteel));
        for (const double x : {2.6, 45.4}) {
            for (const double y : {kBack + 2.2, kFront - 1.4}) to.ball({x, y, 15}, {0.7, 0.6, 0.3}, painted(Box::kPaleSteel, Matter::kSteel));
        }
    }
    const double x = chance(seed, 0, 229) < 0.5 ? 6 : 34;
    for (int part = 0; part < 3; part++) {
        // It has two stripes.
        const Paint cloth = painted(part ? Box::kScarlet : Box::kLinen, Matter::kCloth, 0.82, 0.85);
        const double from = part ? (part == 1 ? 0.76 : 0.86) : 0, till = part ? from + 0.05 : 1, over = part ? 0.12 : 0;
        to.surface(to.is_fine() ? 8 : 3, part ? 1 : 5, cloth, [&](double across, double below) {
            const double along = from + (till - from) * below, down = std::max(along - 0.4, 0.0) / 0.6, fold = 0.35 * std::sin(across * 14 + seed) * down;
            return Vector{x + 8 * across, along < 0.4 ? kFront - 4.4 + along * 14 : kFront + 1.3 + fold + over, along < 0.4 ? 15.3 + over : 15.1 - down * (8.6 + 0.5 * std::sin(across * 5))};
        });
    }
}

// Staves in two hoops, with a lid that lies a little deeper than its rim
void add_barrel(Modeller& to, PaintBox::Colour colour, PaintBox::Colour lid, int seed) {
    const Paint stave = upright(colour, 0.95), hoop = iron(Box::kSoot, 1.4), board = wood(lid, 0.9), gap = wood(Box::kUmber, 0.8);
    to.turned(8, 16.2, {{6.3, 0}, {7.2, 4}, {7.7, 9.6}, {7.3, 15}, {6.5, 19.6}, {5.7, 19.7}, {5.6, 18.4}, {0.01, 18.4}}, stave, 0.86);
    const auto ring = [&](double radius) { return oval({8, 16.2}, radius, radius * 0.86, to.is_fine() ? 20 : 10); };
    to.plate(ring(5.6), {8, 16.2}, 18, 18.7, 0.1, board);
    if (to.is_fine()) {
        const double lean = 0.6 * chance(seed, 0, 230) - 0.3;
        for (const double y : {-2.6, 0.2, 2.8}) {
            const double half = std::sqrt(std::max(31.4 - y * y * 1.35, 0.0));
            to.rod({{{8 - half, 16.2 + y - lean, 18.7}, 0.16}, {{8 + half, 16.2 + y + lean, 18.7}, 0.16}}, gap);
        }
        // Between the staves
        for (int i = 0; i < 7; i++) {
            const double angle = 3.14159 * (0.06 + 0.88 * i / 6.0), side = std::cos(angle), out = std::sin(angle) * 0.86;
            to.rod({{{8 + side * 6.4, 16.2 + out * 6.4, 0.4}, 0.12}, {{8 + side * 7.72, 16.2 + out * 7.72, 9.6}, 0.14}, {{8 + side * 6.6, 16.2 + out * 6.6, 19}, 0.12}}, gap);
        }
    }
    for (const double z : {4.0, 14.6}) {
        const double radius = z < 10 ? 7.3 : 7.45;
        to.surface(to.is_fine() ? 14 : 6, 1, hoop, [&](double across, double below) {
            const double angle = 3.14159 * (1.08 - 1.16 * across);
            return Vector{8 + std::cos(angle) * radius, 16.2 + std::sin(angle) * radius * 0.86, z + 0.9 - 1.8 * below};
        });
    }
}
void add_red_barrel(Modeller& to, int seed) { add_barrel(to, Box::kRed, Box::kDarkRed, seed); }
void add_old_barrel(Modeller& to, int seed) { add_barrel(to, Box::kBark, Box::kOlive, seed); }
void add_light_barrel(Modeller& to, int seed) { add_barrel(to, Box::kBrown, Box::kHoney, seed); }

// Boards that rain and years have made grey, nailed to four posts. Some of what somebody bought is still in it.
void add_crate(Modeller& to, int seed) {
    constexpr double kLeft = 0.8, kRight = 15.2, kBack = 7.4, kFront = 15.6, kHigh = 12.6;
    const auto grey = [&](int which) { return wood(chance(seed, which, 245) < 0.3 ? Box::kDarkGreyWood : Box::kGreyWood, 0.74 + 0.22 * chance(seed, which, 246)); };
    const Paint post = upright(Box::kDarkGreyWood, 1.05), nail = iron(Box::kSoot);
    to.block({kLeft + 0.6, kBack + 0.6, 0}, {kRight - 0.6, kFront - 0.7, 1.4}, 0.3, wood(Box::kDarkGreyWood, 0.7));
    // The boards at its back, and the shade between those in front
    to.block({kLeft + 0.4, kBack, 1}, {kRight - 0.4, kBack + 1, kHigh - 0.6}, 0.3, grey(0));
    to.surface(1, 2, wood(Box::kUmber, 0.42), [&](double across, double below) { return Vector{kLeft + 1 + (kRight - kLeft - 2) * across, below < 0.4 ? kBack + 1 : kFront - 1, below > 0.6 ? 1.0 : kHigh - 2.6}; });
    for (const double x : {kLeft, kRight - 1}) to.block({x, kBack + 0.2, 1}, {x + 1, kFront - 0.4, kHigh - 0.4}, 0.3, grey(1));
    const double inside = kHigh - 2.4;
    if (to.is_fine()) {
        const int what = static_cast<int>(chance(seed, 0, 247) * 3);
        for (int i = 0; i < 7; i++) {
            const double x = 3.4 + (i % 4) * 3 + (i / 4) * 1.4 + 0.5 * chance(seed, i, 248), y = 10 + (i / 4) * 2.8;
            if (what == 0) to.ball({x, y, inside}, {1.6, 1.5, 1.5}, painted(i % 3 ? Box::kGarnet : Box::kAmber, Matter::kGlaze, 0.85));
            else if (what == 1) to.turned(x, y, {{1.4, inside - 2}, {1.2, inside}, {0.6, inside + 1}, {0.6, inside + 3}, {0.01, inside + 3.2}}, painted(i % 2 ? Box::kForest : Box::kSpice, Matter::kGlass, 0.95));
            else to.rod({{{x - 2, y + 1.4 * chance(seed, i, 249), inside}, 0.3}, {{x, y - 0.6, inside + 0.9}, 0.35}, {{x + 2.2, y + 0.6, inside + 0.1}, 0.25}}, painted(Box::kStrawInside, Matter::kCloth, 0.95));
        }
    }
    Modeller front = to.upright({0, kFront, 0});
    for (int i = 0; i < 3; i++) {
        const double y = -kHigh + 0.4 + i * 4, lean = 0.4 * (chance(seed, i, 250) - 0.5);
        front.block({kLeft + 0.3, y + lean, -0.9}, {kRight - 0.3, y + 3.3 + lean, -0.1}, 0.3, grey(i + 2));
    }
    for (const double x : {kLeft - 0.2, kRight - 2}) {
        front.block({x, -kHigh, -1.4}, {x + 2.2, 0, 0.4}, 0.4, post);
        if (!to.is_fine()) continue;
        for (int i = 0; i < 3; i++) front.ball({x + 1.1, -kHigh + 2.2 + i * 4, 0.4}, {0.35, 0.35, 0.2}, nail);
    }
}

// Coals in an iron trough. A smith needs them all day.
void add_forge(Modeller& to, int seed) {
    const Paint dark = iron(Box::kDullSteel, 0.8), rim = iron(Box::kSteel, 0.7);
    for (const double x : {1.4, 26.6}) to.block({x, 6, 0}, {x + 4, 15.4, 3}, 0.5, iron(Box::kSoot));
    to.tapered({1.6, 6.4, 30.4, 15, 1.6}, {0.2, 5, 31.8, 16, 7.4}, 0.8, dark);
    to.block({2, 6.6, 6.8}, {30, 14.4, 7.6}, 0.2, iron(Box::kBlack, 0.8));
    to.block({0, 4.6, 6.6}, {32, 6.8, 9.4}, 0.6, rim);
    add_coals(to, {2.4, 6.8}, {29.6, 14.4}, 7.2, 1.5, seed);
    for (const double x : {0.0, 29.8}) to.block({x, 6, 6.6}, {x + 2.2, 15.4, 9.2}, 0.6, rim);
    to.block({0, 14.2, 6.4}, {32, 16.4, 9.2}, 0.6, rim);
}
void add_smiths_anvil(Modeller& to, int seed) { add_anvil(to, {0, 0, 0}, seed); }

// What a smith sells and what he works with
void add_tools(Modeller& to, int) {
    const Paint steel = painted(Box::kSteel, Matter::kSteel, 0.85), pale = painted(Box::kPaleSteel, Matter::kSteel, 0.85), handle = wood(Box::kSpice, 0.95), dark = iron(Box::kSoot, 1.3);
    to.block({0.6, 19.4, 0}, {47.4, 23.6, 3}, 0.5, wood(Box::kUmber));
    Modeller front = to.upright({24, 23.4, 0});
    // An iron plate, bright along its upper edge
    front.block({-23.4, -20.8, -1.6}, {23.4, -1, -0.4}, 0.4, iron(Box::kDullSteel, 0.72));
    front.block({-23.6, -21.8, -1.4}, {23.6, -20, 0}, 0.4, iron(Box::kSteel, 0.8));
    for (const double x : {-22.6, 22.6}) {
        front.block({x - 1.4, -24, -1.6}, {x + 1.4, 0, 0.4}, 0.6, dark);
        front.ball({x, -25, -0.4}, {1.6, 1.6, 1.4}, steel);
    }
    // Two swords, crossed
    for (const double side : {-1.0, 1.0}) {
        front.rod({{{side * 6.6, -17.6, 0.8}, 0.3}, {{side * 1.6, -11.4, 0.9}, 0.75}, {{side * -4.2, -4.6, 0.9}, 0.75}}, pale);
        front.rod({{{side * -2.6, -3.6, 1.2}, 0.45}, {{side * -5.4, -6, 1.2}, 0.45}}, dark);
        front.rod({{{side * -4.2, -4.6, 1.1}, 0.55}, {{side * -6, -2.6, 1.1}, 0.6}}, handle);
    }
    // Two hammers and a pair of tongs
    for (const double x : {-14.6, 14.6}) {
        front.rod({{{x, -15, 0.7}, 0.55}, {{x, -4, 0.7}, 0.65}}, handle);
        front.block({x - 2.8, -17, 0}, {x + 2.8, -13.6, 2}, 0.6, steel);
    }
    for (const double side : {-1.0, 1.0}) front.rod({{{19 + side * 1.2, -16.4, 0.6}, 0.4}, {{19 - side * 0.5, -11, 0.7}, 0.5}, {{19 + side * 1.6, -4, 0.6}, 0.4}}, dark);
}

constexpr VillageBody kStoves[] = {{72, 76, add_fireplace, 16, 27.4, 18, 6.4, false}, {76, 76, add_stove, 16, 22.4, 18, 11, false}, {80, 76, add_kitchen, 24, 17, 25.8, 9.4, false},
                                   {74, 90, add_red_barrel, 8, 17, 9.4, 8, true}, {76, 90, add_old_barrel, 8, 17, 9.4, 8, true}, {78, 90, add_light_barrel, 8, 17, 9.4, 8, true},
                                   {48, 91, add_crate, 8, 11.4, 9.4, 5.6, false},
                                   {81, 88, add_forge, 16, 10.8, 17.6, 7, false}, {81, 86, add_smiths_anvil, 13, 11.2, 11, 5.4, false}, {80, 90, add_tools, 24, 22, 25, 3.6, false}};

constexpr Hearth kHearths[] = {{72, 76, 16, 27.6, 13, RoomFire::kHearth}, {76, 76, 16, 31.3, 5.4, RoomFire::kStove}, {80, 76, 24, 16.6, 15.8, RoomFire::kPlate},
                               {81, 88, 16, 10.6, 8.8, RoomFire::kForge}, {69, 76, 17.2, 19, 19, RoomFire::kCandle}, {116, 62, 16, -3, 2.4, RoomFire::kIron}};

}  // namespace

// Lumps of coal. Some glow through and through, red or orange, most of all in the middle. The others are black, and a few grey with ash. Below
// all of them one sees how hot it is there.
void add_coals(Modeller& to, const Dot& from, const Dot& till, double z, double size, int seed, PaintBox::Colour black) {
    const auto own = [&](int number, int which) { return chance(seed, number, which); };
    const double wide = till.x - from.x, deep = till.y - from.y;
    to.surface(2, 2, embers(Box::kGlow, 0.8), [&](double across, double below) {
        const double bend = (across - 0.5) * (across - 0.5) + (below - 0.5) * (below - 0.5);
        return Vector{from.x + wide * across, from.y + deep * below, z + 0.6 - bend};
    });
    const double high = size;
    if (!to.is_fine()) size *= 1.4;
    // The outermost lie over the edge of the glow, one beside the other.
    const int rows = std::max(static_cast<int>(deep / size / 1.3), 2), columns = std::max(static_cast<int>(wide / size / 1.55), 2);
    for (int i = 0; i <= rows * (columns + 1) + columns; i++) {
        const int column = i % (columns + 1), row = i / (columns + 1);
        const bool at_side = column == 0 || column == columns;
        const double x = from.x + (column + (at_side ? 0 : 0.5 * (row % 2) - 0.25) + 0.4 * (own(i, 232) - 0.5)) * wide / columns;
        const double y = from.y + (row + 0.4 * (own(i, 233) - 0.5)) * deep / rows;
        const double edge = std::max(std::fabs(2 * (x - from.x) / wide - 1), std::fabs(2 * (y - from.y) / deep - 1));
        // From 0 for what is hot to 1 for what has gone out
        const double cold = std::clamp(0.72 * own(i, 230) + 0.62 * edge * edge * edge, 0.0, 1.0), half = size * (0.66 + 0.34 * own(i, 231));
        if (own(i, 227) < 0.05 && edge < 0.9) continue;
        const Paint paint = cold < 0.07 ? embers(Box::kHottestGlow) : cold < 0.24 ? embers(Box::kHotGlow) : cold < 0.40 ? embers(Box::kGlow)
            : painted(own(i, 228) < 0.12 ? Box::kSoot : black, Matter::kRough, 0.5 + 0.4 * own(i, 228), 0.5);
        add_rock(to, {x, y, z}, {half, half * 0.86, high * (0.8 + 0.6 * own(i, 234))}, paint, seed + 13 * i, true);
    }
}

// It stands on its own foot, and a hammer lies on it.
void add_anvil(Modeller& to, const Vector& at, int) {
    const Paint dark = iron(Box::kDullSteel, 0.85), face = painted(Box::kSteel, Matter::kSteel, 0.8);
    const double x = at.x, y = at.y;
    to.tapered({x + 5, y + 7, x + 21, y + 14.6, 0}, {x + 6.4, y + 8, x + 19.6, y + 13.8, 3}, 0.6, dark);
    to.tapered({x + 8.4, y + 8.6, x + 17.6, y + 13.4, 2.8}, {x + 7, y + 8, x + 19, y + 13.8, 6.4}, 0.8, dark);
    to.rod({{{x + 18, y + 10.8, 7.8}, 2.3}, {{x + 23.4, y + 10.8, 8.6}, 1.9}, {{x + 28.6, y + 10.9, 9.4}, 1}, {{x + 31, y + 11, 9.8}, 0.3}}, face);
    to.block({x + 3, y + 7.2, 6}, {x + 19.4, y + 14.4, 10}, 0.9, face);
    if (!to.is_fine()) return;
    to.rod({{{x + 8.6, y + 12.4, 10.6}, 0.55}, {{x + 14, y + 10, 10.9}, 0.6}}, wood(Box::kOchre));
    to.rod({{{x + 13, y + 8, 11.2}, 1.3}, {{x + 14.2, y + 9.8, 11.3}, 1}, {{x + 15.4, y + 11.8, 11.2}, 1.3}}, iron(Box::kSoot, 1.3));
}

const Hearth* find_hearth(int column, int row) {
    for (const Hearth& hearth : kHearths) {
        if (hearth.column == column && hearth.row == row) return &hearth;
    }
    return nullptr;
}

const VillageBody* find_stove(int column, int row) {
    for (const VillageBody& stove : kStoves) {
        if (stove.column == column && stove.row == row) return &stove;
    }
    return nullptr;
}

}  // namespace beyond
