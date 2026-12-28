#include "view/house_things.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/house_keepsakes.h"
#include "view/house_trades.h"
#include "view/prop_builder.h"
#include "view/room_cells.h"
#include "view/solids.h"
#include "view/wall_frame.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
using Kind = HouseRoom::Kind;

constexpr double kPi = HandMade::kPi;
constexpr double kFlat = 0.62;  // as in house_windows.cpp

Paint wood(Box::Colour colour, double light = 1) { return HandMade::wood(colour, light); }
Paint cloth(Box::Colour colour, double light = 1) { return HandMade::cloth(colour, light); }
Paint iron() { return HandMade::iron(); }

// One side of a cloak. It hangs in folds, round in front and narrow where two of them meet, which get deeper on their way down, and little light gets between them.
// `ends(below)` gives its open edge, which stands out, and at each height the other one, which lies at the wall.
template <typename Ends>
void hang_side(Modeller& to, bool fine, double high, double low, const Paint& paint, Ends&& ends) {
    constexpr double kFolds = 1.5, kOut = 1.0, kDeep = 2.5, kDark = 0.58;
    const int columns = fine ? 18 : 7, rows = fine ? 9 : 4;
    to.lit_surface(columns, rows, paint, false, [&](int column, int row) {
        const double below = static_cast<double>(row) / rows;
        const Dot here = ends(below);
        const bool is_left = here.y < here.x;
        const double across = static_cast<double>(column) / columns, inward = is_left ? 1 - across : across;
        const double fold = std::fabs(std::sin(kPi * (0.5 + inward * kFolds + (is_left ? 0.07 : -0.05) * (1 - inward) * std::sin(below * 5)))), much = 0.30 + 0.70 * below;
        return Modeller::Lit{{here.x + (here.y - here.x) * inward, high + (low - high) * below + (row == rows ? 0.5 * (1 - fold) : 0), kOut + kDeep * much * fold}, 1 - kDark * (0.55 + 0.45 * below) * (1 - fold)};
    });
}

// A board with three pegs. On one hangs a cloak with its hood, on another a hat of straw.
void add_cloak(const HandMade& by) {
    constexpr double kBoard = 5.2;
    Modeller& to = by.to;
    const bool fine = by.fine;
    by.pegs(-10.5, 10.5, kBoard, {0.6});
    // The cloak: narrow where it hangs, then as wide as shoulders, and long
    constexpr double kPeg = -5.2, kHigh = kBoard - 0.6, kLow = 26.5;
    const auto sides = [&](double below) {
        const double shoulder = std::min(below / 0.22, 1.0), wide = 1.2 + 3.7 * std::sin(shoulder * kPi / 2) + 0.9 * below;
        return Dot{kPeg - wide * 1.02, kPeg + wide * 0.94};
    };
    // Its lining shows where it falls open, and its hood lies on it.
    to.surface(1, 2, cloth(Box::kOchre, 0.42), [&](double across, double below) { return Vector{kPeg - 2.2 + 4.8 * across, kHigh + 5 + (kLow - kHigh - 6) * below, 1.0}; });
    const Paint loden = cloth(Box::kMossyStone, 1.30);
    hang_side(to, fine, kHigh, kLow - 0.5, loden, [&](double below) { return Dot{kPeg - 0.1 - 1.0 * below, sides(below).x}; });
    hang_side(to, fine, kHigh, kLow, loden, [&](double below) { return Dot{kPeg + 0.2 + 1.3 * below, sides(below).y}; });
    const int around = fine ? 12 : 6, long_way = fine ? 8 : 4;
    to.lit_surface(around, long_way, cloth(Box::kMossyStone, 1.45), false, [&](int column, int row) {
        const double below = static_cast<double>(row) / long_way, angle = kPi * (static_cast<double>(column) / around - 0.5);
        const double wide = (0.9 + 2.7 * std::sin(std::min(below * 1.25, 1.0) * kPi / 2)) * (1 - 0.45 * below * below);
        return Modeller::Lit{{kPeg + wide * std::sin(angle), kHigh - 0.3 + 8.6 * below, 1.6 + (1.4 + 2.0 * std::sin(below * kPi)) * std::cos(angle)}, 0.62 + 0.38 * std::cos(angle) - 0.25 * below * below};
    });
    by.peg(kPeg, kBoard);
    // The hat hangs by its crown, so one sees it from above.
    by.peg(6.4, kBoard);
    constexpr double kHatX = 6.3, kHatY = kBoard + 4.4;
    const Paint straw = painted(Box::kStrawInside, Matter::kCloth, 0.80, 1);
    const int brim = fine ? 22 : 12;
    const auto ring = [&](double outer, double z_outer, double inner, double z_inner, const Paint& paint) {
        to.surface(brim, 1, paint, [&](double across, double below) {
            const double angle = 2 * kPi * across, part = below < 0.5 ? inner : outer, z = below < 0.5 ? z_inner : z_outer;
            const double bent = part > 3 ? 0.45 * std::sin(2 * angle + 0.6) : 0;
            return Vector{kHatX - part * std::sin(angle), kHatY + part * 0.96 * std::cos(angle), z + bent};
        });
    };
    ring(5.1, 2.0, 2.6, 2.5, straw);
    ring(2.65, 2.5, 2.45, 3.3, painted(Box::kDarkRed, Matter::kCloth, 0.9, 1));
    ring(2.45, 3.3, 2.1, 4.6, straw);
    ring(2.1, 4.6, 0, 5.0, straw);
}

// A line between two nails, a pair of socks and a mitten on it
void add_socks(const HandMade& by) {
    Modeller& to = by.to;
    const bool fine = by.fine;
    constexpr double kEnd = 9.5, kLine = 7.0, kSags = 2.2;
    const auto line = [&](double x) { return kLine + kSags * (1 - (x / kEnd) * (x / kEnd)); };
    const auto nail = [&](double x) { to.rod({{{x, kLine, -0.5}, 0.4}, {{x, kLine - 0.3, 2.2}, 0.42}}, iron()); };
    std::vector<Modeller::Knot> cord;
    const int steps = fine ? 10 : 5;
    for (int i = 0; i <= steps; i++) {
        const double x = -kEnd + 2 * kEnd * i / steps;
        cord.push_back({{x, line(x), 1.7}, 0.2});
    }
    nail(-kEnd);
    nail(kEnd);
    to.rod(cord, painted(Box::kStraw, Matter::kCloth, 0.8, 1));
    const auto sock = [&](double x, double longer, Box::Colour colour, Box::Colour top, int turned) {
        const double y = line(x);
        const Paint wool = cloth(colour, 0.85);
        to.rod({{{x, y + 1.6, 1.9}, 1.25}, {{x + 0.1, y + 4 + longer, 1.9}, 1.15}, {{x + 0.15 * turned, y + 6 + longer, 2.0}, 1.2}}, wool);
        to.rod({{{x + 0.1 * turned, y + 6.1 + longer, 2.0}, 1.2}, {{x + 1.6 * turned, y + 6.9 + longer, 2.2}, 1.1}, {{x + 2.9 * turned, y + 7.2 + longer, 2.2}, 0.8}}, wool);
        to.rod({{{x, y + 0.1, 1.9}, 1.35}, {{x, y + 1.7, 1.9}, 1.35}}, cloth(top, 0.74));
        to.block({x - 0.35, y - 0.8, 1.6}, {x + 0.35, y + 1.1, 3.4}, 0.12, wood(Box::kHoney, 0.8));
    };
    sock(-4.6, 0.0, Box::kRed, Box::kWarmCream, 1);
    sock(-0.2, 0.5, Box::kRed, Box::kWarmCream, 1);
    sock(4.9, -2.6, Box::kDarkSlate, Box::kWarmCream, -1);
}

// Woven at home: stripes, a row of diamonds, and ends that nobody has cut to one length. It hangs from a stick.
void add_weaving(const HandMade& by) {
    Modeller& to = by.to;
    const bool fine = by.fine;
    constexpr double kHalf = 7.6, kHigh = 5.6, kLow = 24.5;
    const auto wave = [](double x, double y) { return 1.15 + 0.30 * std::sin(x * 0.62 + 0.9) * (0.3 + (y - kHigh) / (kLow - kHigh)) + 0.12 * std::sin(y * 0.5); };
    const auto stripe = [&](double from, double till, const Paint& paint) {
        to.surface(fine ? 12 : 6, fine ? 3 : 1, paint, [&](double across, double below) {
            const double y = from + (till - from) * below, x = -kHalf + 2 * kHalf * across + 0.15 * std::sin(y * 0.8);
            return Vector{x, y, wave(x, y)};
        });
    };
    struct Stripe { double wide; Box::Colour colour; double light; };
    constexpr Stripe kStripes[] = {{1.8, Box::kWarmCream, 0.72}, {1.0, Box::kRed, 0.80}, {0.8, Box::kWarmCream, 0.72}, {1.6, Box::kSea, 0.68}, {6.6, Box::kWarmCream, 0.75}, {1.6, Box::kSea, 0.68},
                                   {0.8, Box::kWarmCream, 0.72}, {1.0, Box::kRed, 0.80}, {2.2, Box::kWarmCream, 0.70}, {1.5, Box::kOchre, 0.78}};
    double at = kHigh;
    double field = 0;
    for (const Stripe& one : kStripes) {
        if (one.wide > 5) field = at + one.wide / 2;
        stripe(at, at + one.wide, cloth(one.colour, one.light));
        at += one.wide;
    }
    // Three diamonds in the middle, each with a small one in it
    for (const double x : {-4.9, 0.0, 4.9}) {
        for (const auto& [size, colour] : {std::pair{2.35, Box::kRed}, {1.25, Box::kOchre}}) {
            const double z = 0.14 + (size < 2 ? 0.12 : 0);
            to.surface(1, 1, cloth(colour, 0.92), [&, half = size](double across, double below) {
                const double a = across * 2 - 1, b = below * 2 - 1, right = x + (a - b) * half / 2, down = field + (a + b) * half / 2 * 1.15;
                return Vector{right, down, wave(right, down) + z};
            });
        }
    }
    const int ends = fine ? 17 : 8;
    for (int i = 0; i < ends; i++) {
        const double x = -kHalf + 0.4 + (2 * kHalf - 0.8) * i / (ends - 1), length = 1.6 + 0.9 * chance(i, 7, 3);
        to.rod({{{x, at - 0.2, wave(x, at)}, 0.26}, {{x + 0.3 * (chance(i, 7, 4) - 0.5), at + length, 1.0}, 0.16}}, cloth(Box::kWarmCream, 0.66));
    }
    to.rod({{{-kHalf - 1.5, kHigh, 1.4}, 0.62}, {{0, kHigh - 0.15, 1.5}, 0.66}, {{kHalf + 1.4, kHigh + 0.1, 1.4}, 0.56}}, wood(Box::kUmber, 1.15));
    to.rod({{{-kHalf, kHigh - 0.4, 1.4}, 0.2}, {{0, kHigh - 3.6, 1.3}, 0.2}, {{kHalf, kHigh - 0.4, 1.4}, 0.2}}, painted(Box::kStraw, Matter::kCloth, 0.8, 1));
    to.rod({{{0, kHigh - 3.7, -0.5}, 0.42}, {{0, kHigh - 3.8, 2.0}, 0.42}}, iron());
}

// A narrow board on two brackets, with a bird that somebody has carved in winter and what is left of a candle
void add_board(const HandMade& by) {
    constexpr double kBoard = 17.5, kDeep = 4.6;
    Modeller& to = by.to;
    const bool fine = by.fine;
    by.shelf(8, kBoard, kDeep);
    // The candle has run down on a small dish.
    const Paint wax = painted(Box::kCandle, Matter::kBone, 0.95, 1), clay = painted(Box::kRust, Matter::kClay, 0.9, 1);
    const auto lying = [&](double x, double radius, double low, double high, const Paint& paint) {
        const int around = fine ? 12 : 7;
        to.surface(around, 1, paint, [&](double across, double below) {
            const double angle = 2 * kPi * across;
            return Vector{x - radius * std::sin(angle), below < 0.5 ? high : low, kDeep / 2 + 0.2 + radius * 0.9 * std::cos(angle)};
        });
        to.surface(around, 1, paint, [&](double across, double below) {
            const double angle = 2 * kPi * across, part = below < 0.5 ? 0 : radius;
            return Vector{x - part * std::sin(angle), high, kDeep / 2 + 0.2 + part * 0.9 * std::cos(angle)};
        });
    };
    lying(4.6, 1.9, kBoard, kBoard - 0.6, clay);
    lying(4.6, 0.95, kBoard - 0.5, kBoard - 3.0, wax);
    to.rod({{{4.6, kBoard - 3, kDeep / 2 + 0.2}, 0.16}, {{4.8, kBoard - 3.9, kDeep / 2 + 0.3}, 0.12}}, painted(Box::kBlack, Matter::kCloth, 1, 1));
    // The bird: a round body, a head with a beak, and a tail that stands up
    const Paint lime = wood(Box::kHoney, 0.86), dark = wood(Box::kBrown, 0.9);
    const double z = kDeep / 2 + 0.3;
    to.rod({{{-3.6, kBoard, z}, 0.3}, {{-3.6, kBoard - 1.6, z}, 0.3}}, dark);
    to.rod({{{-5.0, kBoard - 3.0, z}, 0.6}, {{-7.0, kBoard - 4.7, z}, 0.42}}, dark);
    to.ball({-3.7, kBoard - 2.8, z}, {2.1, 1.45, 1.3}, lime);
    to.ball({-2.2, kBoard - 4.6, z + 0.1}, {1.15, 1.1, 1.05}, lime);
    to.rod({{{-1.3, kBoard - 4.6, z + 0.2}, 0.4}, {{-0.2, kBoard - 4.3, z + 0.3}, 0.14}}, wood(Box::kOchre, 1));
}

struct Making {
    Kind kind;
    double wide;
    void (*add)(const HandMade& by);
    double top, bottom;  // of the shade behind it,
    double dark = 140;   // and that is so dark, of 255. What is thin throws less
    double aside = 0;    // so much of its width throws none, on both sides together
};
constexpr Making kMakings[] = {
    {HouseRoom::kCloak, 23, add_cloak, 3, 28},
    {HouseRoom::kSocks, 21, add_socks, 6, 17},
    {HouseRoom::kWeaving, 19, add_weaving, 4, 28},
    {HouseRoom::kBoard, 18, add_board, 14, 25},
    {HouseRoom::kApron, 15, add_apron, 8, 28},
    {HouseRoom::kLeatherApron, 15, add_leather_apron, 8, 29},
    {HouseRoom::kBowls, 22, add_bowls, 13, 25},
    {HouseRoom::kRope, 22, add_rope, 4, 26, 112},
    {HouseRoom::kTackle, 16, add_tackle, 5, 27, 104},
    {HouseRoom::kNet, 25, add_net, 6, 25, 96},
    {HouseRoom::kCrutch, 9, add_crutch, 4, 29, 84},
    {HouseRoom::kSlate, 18, add_slate, 6, 22},
    {HouseRoom::kPointedHat, 14, add_pointed_hat, 6, 28},
    {HouseRoom::kMaps, 22, add_maps, 11, 24},
    {HouseRoom::kHorseshoes, 22, add_horseshoes, 5, 18, 112},
    {HouseRoom::kMugs, 25, add_mugs, 5, 15},
    {HouseRoom::kRake, 25, add_rake, 4, 28, 68},
    {HouseRoom::kFern, 15, add_fern, 6, 23},
    {HouseRoom::kScarves, 22, add_scarves, 5, 28},
    {HouseRoom::kStaff, 15, add_staff, 3, 29, 84},
    {HouseRoom::kShawl, 13, add_shawl, 5, 26},
    {HouseRoom::kHoop, 13, add_hoop, 6, 21},
    {HouseRoom::kGardenHat, 23, add_garden_hat, 4, 24},
    {HouseRoom::kWreath, 14, add_wreath, 6, 23, 112},
    {HouseRoom::kTowel, 17, add_towel, 6, 24, 112, 8},
};
const Making* making_of(Kind kind) {
    const Making* const found = std::find_if(std::begin(kMakings), std::end(kMakings), [&](const Making& one) { return one.kind == kind; });
    return found != std::end(kMakings) ? found : nullptr;
}

// The wall that one gets to from a place of the floor on the way to that side. `wide` is how much of it is needed.
bool find_wall(const Walls& walls, const HouseRoom::Thing& thing, double x, double y, double wide, WallFrame& frame) {
    const bool north = thing.side == WallFrame::kNorth, east = thing.side == WallFrame::kEast;
    int column = static_cast<int>(std::floor((x - walls.x()) / kTile)), row = static_cast<int>(std::floor((y - walls.y()) / kTile));
    while (walls.kind(column, row) == Walls::kOpen) north ? row-- : east ? column++ : column--;
    if (walls.kind(column, row) != Walls::kHigh) return false;
    const double deep = walls.depth() * kTile, back = east ? walls.x() + column * kTile : north ? walls.y() + (row + 1) * kTile - deep : walls.x() + (column + 1) * kTile - deep;
    frame = WallFrame(thing.side, north ? x - wide / 2 : back, north ? back : y - wide / 2, wide, deep);
    return frame.hang(walls);
}

}  // namespace

double wide_of(Kind kind) {
    const Making* const making = making_of(kind);
    return making ? making->wide : 0;
}

void add_thing(Modeller& to, Kind kind, bool fine) {
    if (const Making* const making = making_of(kind)) making->add({to, fine});
}

void hang_things(PropBuilder& to, const Walls& walls, const HouseRoom& home, double left, double top) {
    for (const HouseRoom::Thing& thing : home.things) {
        const Making* const making = making_of(thing.kind);
        WallFrame frame;
        if (!making || !find_wall(walls, thing, left + thing.x, top + thing.y, making->wide, frame)) continue;
        const auto vector = [](const WallFrame::Place& place) { return Vector{place.x, place.y, place.z}; };
        ModelSpace space;
        space.corner = vector(frame.at(making->wide / 2, 0, 0));
        space.right = vector(frame.way(1, 0, 0));
        space.down = vector(frame.way(0, 1, 0));
        space.out = vector(frame.way(0, 0, 1)) * (thing.side == WallFrame::kNorth ? 1 : kFlat);
        space.light = 0.94;
        space.light_down = -0.006;
        space.least = 0.5;
        std::vector<Corner> corners;
        for (int i = 0; i < 4; i++) {
            const Vector at = space.place({(i % 2 ? 0.5 : -0.5) * (making->wide - making->aside + 5), i / 2 ? making->bottom + 3 : making->top - 1, 0.2});
            corners.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(i % 2 ? 1 : -1, i / 2 ? 1 : -1, making->dark, Matter::kShade), 0, 0});
        }
        Modeller model(space, to.is_fine(), corners);
        making->add({model, to.is_fine()});
        to.add_body(PropBuilder::on_house_wall(to.row_of(top + thing.y)), corners);
    }
}

}  // namespace beyond
