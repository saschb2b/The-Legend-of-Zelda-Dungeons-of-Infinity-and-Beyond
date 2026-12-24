#include "view/endless_castle.h"

#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

namespace parts = far_parts;
using Style = FarBuilder::Style;

struct Tower {
    double x, y, radius, high;
    double roof;     // how high that is. 0: battlements
    bool gallery;    // with battlements around the foot of the roof
};
struct Keep {
    double x0, x1, y, high, roof;
};

// Hardly anybody is awake in this storm.
constexpr double kAwake = 0.28;

Style style(int seed, double ground, double windows = 0.40, double lit = 0.32, double grain = 1) {
    Style made;
    made.seed = seed;
    made.ground = ground;
    made.windows = windows;
    made.lit = lit * kAwake;
    made.grain = grain;
    return made;
}

// --- The terraces ----------------------------------------------------------------------------------------------------

constexpr double kCourt = 42, kFirst = 150, kSecond = 330;  // how high their ground lies
constexpr double kFirstRow = -190, kSecondRow = -470;

// The ground of a terrace and the wall before it
void add_terrace(FarBuilder& builder, double x0, double x1, double north, double south, double low, double high, const Style& own) {
    builder.begin(south);
    builder.wall({x0, south, 0}, {x1, south, 0}, low, high, own);
    builder.battlements(x0, x1, south + 1, high, own);
    builder.begin(north + 0.5);
    builder.level(x0, x1, north, south, high, parts::kPlain, 1.5);
}

// They get narrower and higher like the slopes of a hill, which the castle has covered.
void add_terraces(FarBuilder& builder) {
    // Its court goes on to the wall in front, so that nobody who looks over that sees an edge.
    constexpr double kWall = 500;
    builder.begin(kFirstRow + 0.5);
    builder.level(-1300, 1300, kFirstRow - 60, kWall, kCourt, parts::kPlain, 1.5);
    Style walls = style(41, kCourt, 0.16, 0.5);
    add_terrace(builder, -610, 640, kSecondRow, kFirstRow, kCourt, kFirst, walls);
    walls.seed++;
    add_terrace(builder, -1130, -640, -420, -238, kCourt, 116, walls);
    walls.seed++;
    add_terrace(builder, 672, 1190, -430, -244, kCourt, 124, walls);
    builder.tower(-344, kFirstRow + 4, 20, kCourt, 196, 0, false, style(44, kCourt, 0.6, 0.5));
    builder.tower(140, kFirstRow + 4, 17, kCourt, 206, 46, false, style(45, kCourt, 0.6, 0.5));
    builder.tower(-612, kFirstRow, 34, kCourt, 210, 90, true, style(46, kCourt));
    builder.tower(644, kFirstRow, 30, kCourt, 190, 0, false, style(47, kCourt));

    Style middle = style(48, kFirst, 0.30, 0.35);
    add_terrace(builder, -360, 410, -720, kSecondRow, kFirst, kSecond, middle);
    middle.seed++;
    add_terrace(builder, -640, -372, -640, -436, kFirst, 236, middle);
    middle.seed++;
    add_terrace(builder, 424, 700, -640, -430, kFirst, 250, middle);
    middle.seed++;
    middle.ground = kSecond;
    add_terrace(builder, -250, 300, -840, -724, kSecond, 500, middle);
}

// Groups of them around the first terrace and on it, and more on both sides
constexpr Tower kOnTerraces[] = {
    {-218, -300, 40, 388, 116, true}, {300, -292, 17, 500, 62, false}, {446, -330, 48, 340, 130, true}, {-566, -300, 21, 410, 72, false},
    {-78, -286, 12, 296, 54, false}, {62, -286, 12, 296, 54, false},
    // Higher up
    {-20, -760, 78, 700, 0, false}, {-20, -761, 56, 940, 180, true}, {176, -560, 38, 600, 124, false}, {-168, -545, 19, 690, 72, false}, {330, -540, 26, 450, 0, false},
    {-500, -480, 30, 440, 100, false}, {610, -500, 24, 520, 84, false},
    // West
    {-836, -330, 46, 470, 150, true}, {-722, -300, 17, 560, 62, false}, {-1120, -380, 36, 326, 0, false}, {-1290, -420, 40, 400, 130, false}, {-1392, -400, 15, 480, 50, false},
    {-1790, -480, 50, 310, 140, true},
    // East
    {884, -340, 50, 520, 160, true}, {1012, -310, 18, 390, 62, false}, {1240, -420, 46, 342, 0, false}, {1420, -400, 21, 520, 74, false}, {1700, -470, 40, 380, 130, true},
};
constexpr Keep kKeeps[] = {
    {106, 206, -276, 372, 0}, {-452, -340, -282, 282, 74}, {520, 600, -300, 252, 56}, {-344, -236, -560, 480, 0}, {212, 296, -570, 540, 90},
    {-1010, -914, -340, 270, 0}, {724, 800, -330, 292, 70}, {1050, 1160, -390, 260, 64}, {-1600, -1480, -440, 270, 70}, {1540, 1620, -430, 250, 0},
};
// Houses with steep roofs, small beside the towers: from, to, row, how high the wall and the roof are
struct House {
    double x0, x1, y, high, roof;
};
constexpr House kHouses[] = {
    {-540, -478, -262, 46, 40}, {-320, -268, -252, 40, 34}, {-176, -120, -262, 52, 38}, {224, 280, -262, 48, 40}, {346, 398, -256, 42, 34}, {556, 612, -258, 44, 36},
    {-1080, -1022, -300, 44, 36}, {-890, -838, -286, 40, 34}, {-794, -742, -290, 50, 38}, {806, 846, -300, 44, 36}, {946, 994, -296, 48, 38}, {1094, 1150, -302, 42, 36},
    {-610, -560, -470, 50, 44}, {-450, -392, -470, 58, 40}, {470, 524, -470, 54, 42}, {636, 690, -470, 48, 40}, {-130, -76, -520, 56, 44}, {40, 100, -524, 50, 40},
};

void add_towers(FarBuilder& builder) {
    int seed = 60;
    for (const Tower& tower : kOnTerraces) {
        const bool is_high = tower.y < kSecondRow && std::fabs(tower.x) < 380, is_beside = std::fabs(tower.x) > 660;
        const double ground = is_high ? kSecond : is_beside ? kCourt : kFirst;
        // The name stands before those in the middle.
        const bool is_behind_name = std::fabs(tower.x) < 620;
        Style own = style(++seed, ground, 0.42, is_behind_name ? 0.26 : 0.48);
        own.grand = tower.radius > 45;
        builder.tower(tower.x, tower.y, tower.radius, ground - 20, tower.high, tower.roof, tower.gallery, own);
    }
    for (const Keep& keep : kKeeps) {
        const double ground = keep.y < kSecondRow ? kSecond : std::fabs(keep.x0) > 660 ? kCourt : kFirst;
        Style own = style(++seed, ground, 0.55, 0.30);
        own.grand = keep.high > 350;
        own.hidden = keep.roof > 0 ? 0 : 20;
        builder.keep(keep.x0, keep.x1, keep.y, keep.y - 70, ground, keep.high, keep.roof, own);
        // Small towers at its corners
        if (keep.roof > 0) continue;
        for (const double x : {keep.x0, keep.x1}) builder.tower(x, keep.y + 2, 11, keep.high - 70, keep.high + 34, 30, false, style(++seed, keep.high - 70, 0.3, 0.3));
    }
    for (const House& house : kHouses) {
        const bool is_beside = std::fabs(house.x0) > 660;
        const double ground = is_beside ? (house.x0 < 0 ? 116 : 124) : house.y > -400 ? kFirst : std::fabs(house.x0) > 380 ? 240 : kSecond;
        builder.keep(house.x0, house.x1, house.y, house.y - 44, ground - 4, ground + house.high, house.roof, style(++seed, ground, 0.75, 0.55));
    }
    Style great = style(20, kFirst, 0.6, 0.75);
    great.grand = true;
    builder.hall(-66, 50, -280, -420, kFirst, 262, 74, great);
    // Doors lead onto bridges from one to the other.
    builder.bridge(-342, -254, -292, 262, style(++seed, 0, 0.3, 0.3, 0.9));
    builder.bridge(206, 286, -290, 320, style(++seed, 0, 0.3, 0.3, 0.8));
    builder.bridge(316, 400, -310, 246, style(++seed, 0, 0.3, 0.3, 0.9));
    builder.bridge(-236, -186, -556, 440, style(++seed, 0, 0.3, 0.3, 0.9));
    builder.bridge(214, 306, -546, 420, style(++seed, 0, 0.3, 0.3, 0.9));
    builder.bridge(-792, -738, -310, 390, style(++seed, 0, 0.3, 0.3, 0.8));
    builder.bridge(-914, -880, -330, 240, style(++seed, 0, 0.3, 0.3, 0.8));
    builder.bridge(800, 838, -330, 262, style(++seed, 0, 0.3, 0.3, 0.9));
    builder.bridge(932, 996, -312, 340, style(++seed, 0, 0.3, 0.3, 0.8));
    builder.bridge(-1380, -1328, -402, 350, style(++seed, 0, 0.3, 0.3, 0.9));
}

// Beside the terraces it goes on for as far as a wide screen shows, with walls and groups of towers.
void add_sides(FarBuilder& builder) {
    constexpr int kGroups = 20;
    constexpr double kFrom = 1190, kApart = 128;
    int seed = 400;
    for (const int side : {-1, 1}) {
        const double from = side * kFrom, to = side * (kFrom + kGroups * kApart);
        add_terrace(builder, std::min(from, to), std::max(from, to), -640, -262, 0, 104, style(++seed, 0, 0.20, 0.4));
        for (int i = 0; i < kGroups; i++) {
            const auto own = [&](int which) { return chance(side * (i + 1), which, 461); };
            const double x = side * (kFrom + 60 + (i + 0.8 * own(0)) * kApart), y = -280 - 300 * own(1), radius = 17 + 32 * own(2) * own(2);
            const double high = 210 + 260 * own(3) * own(3) + 0.25 * (-280 - y), roof = own(4) < 0.68 ? radius * (2.5 + 1.2 * own(5)) : 0;
            if (own(6) < 0.30) builder.keep(x - 44, x + 40, y, y - 60, 0, high * 0.72, own(4) < 0.6 ? 72 : 0, style(++seed, 0, 0.5, 0.4));
            else builder.tower(x, y, radius, 0, high, roof, roof > 0 && own(7) < 0.4, style(++seed, 0, 0.42, 0.45));
        }
    }
}

// --- Far behind them -------------------------------------------------------------------------------------------------

constexpr Tower kThirds[] = {
    {-2380, -980, 60, 480, 150, true}, {-2090, -900, 88, 380, 0, false}, {-1960, -960, 30, 620, 90, false}, {-1620, -880, 74, 500, 190, true}, {-1270, -960, 60, 640, 180, false},
    {-1130, -900, 24, 560, 90, false}, {-690, -940, 80, 580, 0, false}, {-596, -880, 26, 740, 90, false}, {-330, -980, 64, 860, 190, true},
    {270, -960, 58, 940, 180, false}, {560, -900, 28, 700, 90, false}, {720, -960, 78, 560, 200, true}, {1090, -890, 34, 730, 110, false}, {1250, -960, 82, 460, 0, false},
    {1610, -930, 56, 590, 180, true}, {1850, -900, 27, 520, 80, false}, {2110, -960, 90, 420, 210, false}, {2420, -900, 38, 620, 110, false},
};
constexpr Tower kFourths[] = {
    {-3500, -1960, 110, 540, 260, false}, {-3160, -2040, 58, 800, 170, false}, {-2700, -1940, 128, 600, 0, false}, {-2440, -2060, 44, 900, 150, false}, {-1900, -1980, 100, 680, 280, true},
    {-1430, -2060, 56, 960, 170, false}, {-1000, -1960, 116, 620, 300, false}, {-820, -2040, 42, 1080, 150, false}, {-300, -2040, 96, 1240, 280, true}, {330, -1980, 56, 1420, 180, false},
    {900, -2040, 112, 660, 290, true}, {1390, -1960, 48, 940, 160, false}, {1640, -2040, 108, 580, 0, false}, {2080, -1980, 68, 820, 220, false}, {2380, -2060, 116, 520, 280, true},
    {2860, -1960, 56, 800, 170, false}, {3330, -2040, 114, 560, 270, false},
};
constexpr Keep kFarKeeps[] = {{-1500, -1370, -900, 400, 120}, {-1000, -850, -930, 430, 0}, {-520, -410, -930, 520, 130}, {390, 510, -940, 540, 0}, {900, 1010, -930, 440, 120}, {1380, 1500, -950, 390, 0},
                              {-1880, -1750, -940, 330, 110}, {1960, 2050, -950, 340, 0}};

void add_far(FarBuilder& builder) {
    int seed = 200;
    for (const Tower& tower : kThirds) builder.tower(tower.x, tower.y, tower.radius, 0, tower.high, tower.roof, tower.gallery, style(++seed, 0, 0.46, 0.40, 1.6));
    for (const Keep& keep : kFarKeeps) builder.keep(keep.x0, keep.x1, keep.y, keep.y - 90, 0, keep.high, keep.roof, style(++seed, 0, 0.50, 0.40, 1.6));
    for (const Tower& tower : kFourths) builder.tower(tower.x, tower.y, tower.radius, 0, tower.high, tower.roof, tower.gallery, style(++seed, 0, 0.44, 0.36, 2.4));
    // The last ones that can still be told apart, in groups. Some reach further up than any picture shows.
    for (int i = -13; i <= 13; i++) {
        const auto own = [&](int which) { return chance(i, which, 451); };
        const double x = i * 470 + 190 * (own(0) - 0.5), y = -4300 - 500 * own(1), radius = 60 + 120 * own(2) * own(2), high = 720 + 760 * own(3) * own(3) + (own(4) > 0.84 ? 1900 : 0);
        if (own(5) < 0.16) continue;
        builder.tower(x, y, radius, 0, high, own(6) < 0.8 ? radius * 2.6 : 0, false, style(++seed, 0, 0.42, 0.34, 4));
    }
}

}  // namespace

void EndlessCastle::build(FarBuilder& builder) {
    add_far(builder);
    add_terraces(builder);
    add_towers(builder);
    add_sides(builder);
}

}  // namespace beyond
