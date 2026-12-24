#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kWood, light, foot); }
// Its grain runs from below to above.
Paint upright(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.75, kGrownUp); }

// What boards and doors are built into: two sides, a back, a foot and a top that hangs over a little. It is open in front.
struct Case {
    double wide, back, front, high;
    double side = 2.6, foot = 3;  // how thick its sides are, and how high its foot
};
void begin_case(Modeller& to, const Case& size) {
    const Paint dark = wood(Box::kUmber), board = upright(Box::kDark, 0.92);
    to.block({0.3, size.back, 0}, {size.wide - 0.3, size.front - 0.6, size.foot}, 0.4, dark);
    to.surface(1, 2, painted(Box::kUmber, Matter::kWood, 0.62, 0.8, kGrownUp), [&](double across, double below) { return Vector{size.side + (size.wide - 2 * size.side) * across, size.back + 1.4, size.high + (size.foot - size.high) * below}; });
    for (const double x : {0.0, size.wide - size.side}) to.block({x, size.back, 0}, {x + size.side, size.front - 0.3, size.high - 1}, 0.4, board);
}
// The one above it leaves little light on it, but for its front edge.
void add_shelf_board(Modeller& to, const Case& size, double z) {
    const double left = size.side - 0.2, right = size.wide - size.side + 0.2, from = size.back + 1, deep = size.front - 1.9 - from;
    const int strips = to.is_fine() ? 3 : 1;
    for (int i = 0; i < strips; i++) {
        const double light = to.is_fine() ? 0.16 + 0.14 * i : 0.26;
        to.surface(1, 1, wood(Box::kDark, light, 1), [&](double across, double below) { return Vector{left + (right - left) * across, from + deep * (i + below) / strips, z - 0.3}; });
    }
    to.block({left, size.front - 2, z - 1.5}, {right, size.front - 0.7, z}, 0.35, wood(Box::kHoney, 0.64));
}
void end_case(Modeller& to, const Case& size, bool has_boards_above) {
    const Paint edge = upright(Box::kBrown), top = wood(Box::kHoney, 0.54), lip = wood(Box::kBrown, 1.1);
    for (const double x : {-0.2, size.wide - size.side - 0.1}) to.block({x, size.front - 1.4, 0}, {x + size.side + 0.3, size.front + 0.2, size.high - 0.6}, 0.45, edge);
    if (!has_boards_above) {
        to.block({-1, size.back - 0.4, size.high - 1.4}, {size.wide + 1, size.front + 1, size.high + 0.6}, 0.7, top);
        return;
    }
    // Boards lie on it from side to side.
    const int boards = std::max(static_cast<int>((size.front + 1.2 - size.back) / 4.4), 1);
    for (int i = 0; i < boards; i++) {
        const double from = size.back - 0.4 + (size.front + 1.4 - size.back) * i / boards, till = size.back - 0.4 + (size.front + 1.4 - size.back) * (i + 1) / boards;
        to.block({-1, from, size.high - 1.4}, {size.wide + 1, till - 0.15, size.high + 0.6 - 0.12 * (i % 2)}, 0.5, i % 2 ? wood(Box::kBrown, 0.98) : top);
    }
    to.block({-0.4, size.front - 0.8, size.high - 2.8}, {size.wide + 0.4, size.front + 0.6, size.high - 1.2}, 0.4, lip);
}

// No two are as thick or as high, one or two are missing, and the last one leans.
constexpr PaintBox::Colour kBooks[] = {Box::kWine, Box::kPaper, Box::kSpice, Box::kWine, Box::kDarkSlate, Box::kPaper, Box::kUmber, Box::kDarkGreen, Box::kSpice};
void add_books(Modeller& to, double left, double right, double front, double z, double high, int seed) {
    double x = left;
    for (int i = 0; x < right - 1; i++) {
        const auto own = [&](int which) { return chance(seed, i, which); };
        const double thick = std::min(1.5 + 1.4 * own(201), right - x), tall = high * (0.70 + 0.28 * own(202)), at = front - 0.9 * own(203);
        if (own(204) < 0.09) {
            x += thick * 1.4;
            continue;
        }
        const double lean = own(205) < 0.10 ? 1.1 : 0;
        const Paint back = painted(kBooks[static_cast<size_t>(own(206) * std::size(kBooks))], Matter::kCloth, 0.80 + 0.25 * own(207), 0.7);
        // Its upper side, and its back that is a little round
        to.surface(to.is_fine() ? 2 : 1, 3, back, [&](double across, double below) {
            const double aside = across * 2 - 1, round = 0.16 * (1 - aside * aside) * to.is_fine();
            const double up = below < 0.4 ? tall : tall * (1 - (below - 0.33) / 0.67 * 1.0) - (below < 0.7 ? 0.2 : 0);
            return Vector{x + 0.1 + (thick - 0.2) * across + lean * up / tall, below < 0.1 ? at - 3.4 : at + round, z + std::max(up, 0.0)};
        });
        if (to.is_fine() && own(208) < 0.6) {
            for (const double up : {0.76, 0.24}) {
                to.surface(1, 1, painted(Box::kFlame, Matter::kGold, 0.8), [&](double across, double below) { return Vector{x + 0.25 + (thick - 0.5) * across + lean * up, at + 0.52, z + tall * up - below * 0.55}; });
            }
        }
        x += thick + lean * 0.6;
    }
}

// A round knob
void add_knob(Modeller& front, double x, double y) { front.ball({x, y, 1.2}, {0.85, 0.85, 0.7}, painted(Box::kFlame, Matter::kGold, 0.75)); }
// A door or a drawer: a frame, and a panel that lies deeper
void add_panel(Modeller& front, double left, double top, double right, double bottom, double arch) {
    const Paint frame = upright(Box::kBrown, 1.02), panel = upright(Box::kDark, 1.15);
    const auto shape = [&](double in) {
        Outline outline{{left + in, bottom - in}, {left + in, top + arch + in}};
        if (arch > 0) {
            for (int i = 1; i < 6; i++) {
                const double angle = kPi * (1 - i / 6.0);
                outline.push_back({(left + right) / 2 + std::cos(angle) * ((right - left) / 2 - in), top + in + arch - std::sin(angle) * arch});
            }
        }
        outline.push_back({right - in, top + arch + in});
        outline.push_back({right - in, bottom - in});
        return outline;
    };
    const Dot middle{(left + right) / 2, (top + arch + bottom) / 2};
    front.plate(shape(0), middle, -0.6, 0.7, 0.4, frame);
    front.plate(shape(1.5), middle, 0.6, 0.76, 0.1, wood(Box::kUmber));
    front.plate(shape(1.9), middle, 0.6, 1.0, 0.35, panel);
}

// Jugs, coloured glass, pots and bowls on three boards
void add_jar_shelf(Modeller& to, int seed) {
    const Case size{48, 28.4, 39.6, 45};
    begin_case(to, size);
    constexpr double kBoards[] = {4.2, 13, 23.4};
    for (const double z : kBoards) {
        add_shelf_board(to, size, z);
        const int row = z < 10 ? 0 : z < 20 ? 1 : 2, count = row == 0 ? 7 : row == 1 ? 6 : 5;
        for (int i = 0; i < count; i++) {
            const double own = chance(seed + row, i, 211), x = 6.6 + (i + 0.5) * 34.8 / count + own - 0.5;
            const Vector foot{x, 35 + own, z};
            if (row == 0) add_bowl(to, foot, 2.3 + 0.3 * own, own < 0.5 ? Box::kMauve : Box::kPaleMauve);
            else if (row == 1) add_jug(to, foot, 6.6 + own, own < 0.4 ? Box::kMauve : Box::kPaleMauve, false);
            else if (i < 2) add_jug(to, foot, 9.4, Box::kLinen, true);
            else add_bottle(to, foot, 10, i == 3 ? Box::kPaleGlass : Box::kBlueGlass);
        }
    }
    // Above them it is closed.
    to.block({size.side, size.front - 2.4, 39.6}, {size.wide - size.side, size.front - 0.4, size.high - 1}, 0.4, wood(Box::kBrown));
    end_case(to, size, true);
}

// A low one with jugs and two candlesticks on it
void add_jug_shelf(Modeller& to, int seed) {
    const Case size{46, 23, 31.4, 22, 2.4, 2.4};
    const auto model = [&](const Case& at) {
        begin_case(to, at);
        for (const double z : {4.0, 12.4}) {
            add_shelf_board(to, at, z);
            for (int i = 0; i < 6; i++) add_bowl(to, {5.6 + i * 6.9 + chance(seed, i, 212), 27.6, z}, 2.5, i % 3 ? Box::kSpice : Box::kUmber);
        }
        end_case(to, at, false);
    };
    model(size);
    for (int i = 0; i < 4; i++) add_jug(to, {9.4 + i * 8.6 + (i > 1 ? 1.6 : 0) + chance(seed, i, 213), 27, 22.6}, 9.4 + chance(seed, i, 214), i % 2 ? Box::kSpice : Box::kCopper, true);
    for (const double x : {3.4, 43.0}) {
        const Paint iron = painted(Box::kSoot, Matter::kIron, 1.4);
        to.turned(x, 27.6, {{2, 22.6}, {1.6, 23.2}, {0.5, 23.8}, {0.45, 28.4}, {1.4, 29.2}, {0.01, 29.4}}, iron);
        add_half(to, {x, 27.8, 29.2}, {{0.7, 0}, {0.65, 3}, {0.01, 3.1}}, painted(Box::kLinen, Matter::kClay, 0.9));
    }
}

// Everything that anybody in the village has written down
void add_bookcase(Modeller& to, int seed) {
    const Case size{46, 21.6, 31.2, 36, 2.2};
    begin_case(to, size);
    for (const double z : {4.0, 13.6, 23.2}) {
        add_shelf_board(to, size, z);
        add_books(to, 2.8, size.wide - 2.8, 29.4, z, 7.8, seed + static_cast<int>(z));
    }
    end_case(to, size, true);
}
void add_low_shelf(Modeller& to, double wide, bool has_books, int seed) {
    const Case size{wide, 17.4, 23.6, 29, 2};
    begin_case(to, size);
    for (const double z : {4.0, 12.4, 20.8}) {
        add_shelf_board(to, size, z);
        if (z > 20) continue;
        if (has_books) {
            add_books(to, 2.6, wide - 2.6, 22, z, 6.8, seed + static_cast<int>(z));
        } else if (chance(seed, static_cast<int>(z), 215) < 0.6) {
            // Folded cloth
            const double x = 3 + (wide - 14) * chance(seed, static_cast<int>(z), 216);
            for (int i = 0; i < 3; i++) to.block({x, 18.6, z + i * 1.7}, {x + 8, 22.2 - 0.3 * i, z + 1.6 + i * 1.7}, 0.7, painted(i == 1 ? Box::kLinen : i ? Box::kSky : Box::kRosy, Matter::kCloth, 0.85));
        }
    }
    end_case(to, size, false);
}
void add_long_shelf(Modeller& to, int seed) { add_low_shelf(to, 32, false, seed); }
void add_long_books(Modeller& to, int seed) { add_low_shelf(to, 32, true, seed); }
void add_short_shelf(Modeller& to, int seed) { add_low_shelf(to, 16, false, seed); }
void add_short_books(Modeller& to, int seed) { add_low_shelf(to, 16, true, seed); }
void add_niche(Modeller& to, int seed) {
    const Case size{16, 16.6, 23.6, 25, 2.2};
    begin_case(to, size);
    add_shelf_board(to, size, 4);
    add_jug(to, {8 + chance(seed, 0, 217) - 0.5, 20.6, 4}, 11, Box::kSpice, true);
    end_case(to, size, false);
}

// Two doors of blue glass in a cross of wood
void add_glass_case(Modeller& to, int seed) {
    const Case size{32, 26.6, 38.8, 43, 2.8};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front, 0});
    front.block({2.4, -42, -1.4}, {29.6, -34, 0.2}, 0.5, wood(Box::kHoney, 0.62));
    for (int door = 0; door < 2; door++) {
        const double left = 2.8 + door * 13.4, right = left + 13;
        front.block({left, -33.6, -1}, {right, -3.2, 0.3}, 0.5, upright(Box::kBrown));
        front.block({left + 1.5, -32, 0}, {right - 1.5, -5, 0.45}, 0.1, painted(Box::kNight, Matter::kGlass, 1.1));
        for (int pane = 0; pane < 6; pane++) {
            const double x = left + 1.8 + (pane % 2) * 4.9, y = -31.6 + (pane / 2) * 8.9;
            const Paint glass = painted((pane + door + seed) % 3 ? Box::kBlueGlass : Box::kPaleGlass, Matter::kGlass, 0.95);
            front.plate(rounded(x, y, x + 4.5, y + 8.3, 0.6), {x + 2.2, y + 4.2}, 0.3, 0.75, 0.3, glass, 0.35);
        }
    }
    for (const double x : {14.4, 17.6}) add_knob(front, x, -18);
    end_case(to, size, true);
}

// An arch above two boards with glasses of every colour
void add_arched_case(Modeller& to, double wide, double high, int seed, bool has_glass) {
    const Case size{wide, 26.8, 38.8, high - 9, 2.6};
    begin_case(to, size);
    constexpr PaintBox::Colour kGlasses[] = {Box::kScarlet, Box::kLeaf, Box::kAmber, Box::kScarlet, Box::kForest, Box::kEmber};
    const double step = (high - 14) / 2;
    for (int row = 0; row < 2; row++) {
        const double z = 4.4 + row * step;
        add_shelf_board(to, size, z);
        const int count = static_cast<int>((wide - 6) / (has_glass ? 4.3 : 6.4));
        for (int i = 0; i < count; i++) {
            const double x = 3.4 + (i + 0.5) * (wide - 6.8) / count, own = chance(seed + row, i, 218);
            if (has_glass) add_bottle(to, {x, 34.4 + own, z}, 7.4 + 1.6 * own, kGlasses[static_cast<size_t>(own * std::size(kGlasses))]);
            else if (row) add_jug(to, {x, 34.4, z}, 7.6, Box::kLinen, false);
            else add_bowl(to, {x, 34.6, z}, 2.6, Box::kPaleMauve);
        }
    }
    const Paint edge = upright(Box::kBrown), top = wood(Box::kHoney, 0.55);
    for (const double x : {-0.2, wide - size.side - 0.1}) to.block({x, size.front - 1.4, 0}, {x + size.side + 0.3, size.front + 0.2, high - 9}, 0.45, edge);
    // Its round head: the front, and the top that bends over it
    Modeller front = to.upright({wide / 2, size.front, 0});
    const double half = wide / 2, rise = 8.6, from = high - 9.4;
    to.surface(to.is_fine() ? 12 : 6, 2, top, [&](double across, double below) {
        const double angle = kPi * (1 - across);
        return Vector{half + std::cos(angle) * (half + 0.8), size.back + (size.front + 0.6 - size.back) * below, from + std::sin(angle) * rise};
    });
    Outline outline;
    for (int i = 0; i <= 10; i++) outline.push_back({std::cos(kPi * (1 - i / 10.0)) * (half + 0.4), -from - std::sin(kPi * i / 10.0) * (rise - 0.2)});
    outline.push_back({half + 0.4, -from + 1.6});
    outline.push_back({-half - 0.4, -from + 1.6});
    front.plate(outline, {0, -from - 3}, -0.8, 0.7, 0.4, wood(Box::kBrown, 1.06));
    if (to.is_fine()) front.cord(oval({0, -from - 3.4}, 4.6, 2, 12), 0.7, 0.35, wood(Box::kDark));
}
void add_glasses(Modeller& to, int seed) { add_arched_case(to, 32, 42, seed, true); }
void add_small_dishes(Modeller& to, int seed) { add_arched_case(to, 24, 40, seed, false); }

void add_wardrobe(Modeller& to, int) {
    const Case size{24, 26.6, 38.8, 43};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front, 0});
    front.block({2, -42, -1.2}, {22, -36, 0.2}, 0.4, wood(Box::kBrown, 1.05));
    add_panel(front, 2.6, -36, 11.9, -4, 4);
    add_panel(front, 12.1, -36, 21.4, -4, 4);
    for (const double x : {10.4, 13.6}) add_knob(front, x, -17);
    end_case(to, size, true);
}
void add_drawers(Modeller& to, int seed) {
    const Case size{24, 27, 38.8, 42};
    begin_case(to, size);
    // An open one hides a part of the next below it.
    const int open = static_cast<int>(chance(seed, 0, 219) * 6);
    for (int i = 3; i >= 0; i--) {
        const double top = -39 + i * 9, out = i == open ? 1.6 : 0;
        Modeller drawer = to.upright({0, size.front + out, 0});
        if (out > 0) to.block({3, size.front - 3, -top - 8.2}, {21, size.front + out - 0.4, -top - 0.6}, 0.3, wood(Box::kUmber));
        add_panel(drawer, 2.8, top, 21.2, top + 8.4, 0);
        add_knob(drawer, 12, top + 4.2);
    }
    end_case(to, size, true);
}
// One drawer above a door
void add_cabinet(Modeller& to, int) {
    const Case size{24, 26.8, 38.8, 42};
    begin_case(to, size);
    Modeller front = to.upright({0, size.front, 0});
    add_panel(front, 2.8, -16.8, 21.2, -4, 0);
    add_panel(front, 2.8, -25, 21.2, -17.6, 0);
    add_panel(front, 2.8, -39.4, 21.2, -26, 3.4);
    for (const double y : {-10.4, -21.3, -31.0}) add_knob(front, y < -30 ? 18.4 : 12, y);
    end_case(to, size, false);
}
void add_dishes(Modeller& to, int seed) {
    const Case size{24, 26.8, 38.8, 42, 2.2};
    begin_case(to, size);
    for (const double z : {4.0, 14.0, 24.0}) {
        add_shelf_board(to, size, z);
        for (int i = 0; i < (z > 20 ? 2 : 3); i++) {
            const double x = z > 20 ? 7.6 + i * 9 : 6 + i * 6;
            if (z > 20) add_jug(to, {x, 34.6, z}, 9.4, Box::kLinen, true);
            else add_bowl(to, {x, 34.6 + chance(seed, i, 220), z}, z > 10 ? 2.6 : 2.3, z > 10 ? Box::kPaleMauve : Box::kMauve);
        }
    }
    end_case(to, size, true);
}

constexpr VillageBody kShelves[] = {
    {62, 80, add_jar_shelf, 24, 35, 25.6, 8, false}, {68, 81, add_jug_shelf, 23, 28, 24.6, 6.4, false}, {74, 81, add_bookcase, 23, 27.4, 24.6, 7, false}, {58, 85, add_glass_case, 16, 34, 17.6, 8, false},
    {62, 85, add_glasses, 16, 34, 17.6, 8, false}, {66, 85, add_wardrobe, 12, 34, 13.6, 8, false}, {69, 85, add_drawers, 12, 34, 13.6, 8, false}, {72, 85, add_cabinet, 12, 34, 13.6, 8, false},
    {75, 85, add_dishes, 12, 34, 13.6, 8, false}, {78, 85, add_small_dishes, 12, 34, 13.6, 8, false}, {58, 90, add_long_shelf, 16, 21.6, 17.6, 5.4, false}, {62, 90, add_long_books, 16, 21.6, 17.6, 5.4, false},
    {66, 90, add_short_shelf, 8, 21.6, 9.6, 5.4, false}, {68, 90, add_short_shelf, 8, 21.6, 9.6, 5.4, false}, {70, 90, add_short_books, 8, 21.6, 9.6, 5.4, false}, {72, 90, add_niche, 8, 21.4, 9.6, 5.6, false}};

}  // namespace

void add_half(Modeller& to, const Vector& foot, std::initializer_list<Modeller::Ring> rings, const Paint& paint) {
    const std::vector<Modeller::Ring> all(rings);
    const int rows = static_cast<int>(all.size()) - 1;
    to.surface(to.is_fine() ? 6 : 3, rows, paint, [&](double across, double below) {
        const Modeller::Ring& ring = all[static_cast<size_t>(rows - std::lround(below * rows))];
        const double angle = kPi * (1.06 - 1.12 * across);
        return Vector{foot.x + std::cos(angle) * ring.radius, foot.y + std::sin(angle) * ring.radius * 0.9, foot.z + ring.z};
    });
}
void add_jug(Modeller& to, const Vector& foot, double size, PaintBox::Colour colour, bool has_handle) {
    const Paint clay = painted(colour, Matter::kGlaze, 0.9, 0.6);
    const double one = size / 10;
    if (has_handle && to.is_fine()) {
        to.rod({{{foot.x + 2.2 * one, foot.y, foot.z + 8.2 * one}, 0.5 * one}, {{foot.x + 4.2 * one, foot.y + 0.2, foot.z + 6.8 * one}, 0.55 * one}, {{foot.x + 3 * one, foot.y + 0.3, foot.z + 3.4 * one}, 0.5 * one}}, clay);
    }
    add_half(to, foot, {{1.9 * one, 0}, {3.1 * one, 2.6 * one}, {2.9 * one, 5 * one}, {1.7 * one, 7.4 * one}, {2.2 * one, 9.4 * one}}, clay);
    to.plate(oval({foot.x, foot.y}, 2.2 * one, 2 * one, to.is_fine() ? 10 : 6), {foot.x, foot.y}, foot.z + 9 * one, foot.z + 9.5 * one, 0.2, clay);
    to.plate(oval({foot.x, foot.y}, 1.5 * one, 1.3 * one, to.is_fine() ? 8 : 6), {foot.x, foot.y}, foot.z + 9.4 * one, foot.z + 9.56 * one, 0.05, painted(Box::kBlack, Matter::kClay));
}
void add_bottle(Modeller& to, const Vector& foot, double size, PaintBox::Colour colour) {
    const double one = size / 10;
    add_half(to, foot, {{2.3 * one, 0}, {2.5 * one, 1.4 * one}, {2.4 * one, 4.6 * one}, {1.0 * one, 6.6 * one}, {0.9 * one, 8.4 * one}}, painted(colour, Matter::kGlass, 1, 0.8));
    add_half(to, {foot.x, foot.y, foot.z + 8.2 * one}, {{1.1 * one, 0}, {1.0 * one, 1.8 * one}, {0.01, 1.9 * one}}, painted(Box::kSpice, Matter::kWood, 1.1));
}
void add_bowl(Modeller& to, const Vector& foot, double radius, PaintBox::Colour colour) {
    const Paint clay = painted(colour, Matter::kGlaze, 0.9, 0.55);
    add_half(to, foot, {{radius * 0.5, 0}, {radius * 0.9, radius * 0.7}, {radius, radius * 1.3}}, clay);
    to.plate(oval({foot.x, foot.y}, radius, radius * 0.9, to.is_fine() ? 12 : 6), {foot.x, foot.y}, foot.z + radius * 1.2, foot.z + radius * 1.35, 0.1, clay);
    to.plate(oval({foot.x, foot.y}, radius * 0.72, radius * 0.62, to.is_fine() ? 10 : 6), {foot.x, foot.y}, foot.z + radius * 1.3, foot.z + radius * 1.4, 0.05, painted(Box::kBlack, Matter::kClay, 1.2));
}

const VillageBody* find_shelf(int column, int row) {
    for (const VillageBody& shelf : kShelves) {
        if (shelf.column == column && shelf.row == row) return &shelf;
    }
    return nullptr;
}

}  // namespace beyond
