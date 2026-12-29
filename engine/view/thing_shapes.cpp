#include "view/thing_shapes.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/all_around.h"
#include "view/arcade_fair.h"
#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/arcade_pub.h"
#include "view/arcade_shapes.h"
#include "view/built_shapes.h"
#include "view/camp.h"
#include "view/mine_carts.h"
#include "view/pots.h"
#include "view/skull.h"
#include "view/snow_globes.h"
#include "view/still_things.h"

namespace beyond {

namespace {

using Spot = ShapeMaker::Spot;
using Window = ShapeMaker::Window;
using Level = ShapeMaker::Level;
constexpr ShapeMaker::Edge kSoft = ShapeMaker::kSoft, kSharp = ShapeMaker::kSharp, kRounded = ShapeMaker::kRounded;
constexpr double kPi = 3.14159265;
constexpr double kAll = ShapeMaker::kAll;

// Logs that lie on ashes and lean against each other in the middle. Each has the colours along one line of its picture.
void add_firewood(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.6;
    constexpr Window kAsh = {2.2, 7.2, 2.8, 7.8}, kEarth = {1.2, 13.2, 1.8, 13.8};
    constexpr Level kHeap[] = {
        {7.6, 0, 0.6, kSoft, kEarth}, {7.0, 0.7, 0.8, kSoft, kEarth}, {6.4, 0.8, 0.8, kSharp, kEarth}, {6.4, 0.8, 0.55, kSoft, kAsh}, {3, 1.6, 0.35, kSoft, kAsh}, {0, 1.8, 0.25, kSoft, kAsh},
    };
    struct Log {
        ShapeMaker::Vector foot, tip;
        double thick;
        Spot from, to;
    };
    // Two pairs meet over the ashes, with the last pieces laid across them.
    constexpr Log kLogs[] = {
        {{-4.9, -4.7, 1.5}, {0.6, 0.3, 6.7}, 1.4, {2.5, 2.5}, {5.5, 3.5}},
        {{5.4, -3.8, 1.5}, {-0.9, -0.5, 6.9}, 1.5, {13.5, 2.5}, {10.5, 3.5}},
        {{-6.3, 1.7, 1.6}, {-0.4, -1.5, 8.1}, 1.6, {2.5, 5.5}, {5.5, 5.5}},
        {{5, 4.7, 1.5}, {1.2, -1.9, 8.7}, 1.5, {14.5, 11.5}, {10.5, 7.5}},
        {{-2.7, 6.3, 1.5}, {1.9, 0.7, 8.4}, 1.55, {1.5, 11.5}, {5.5, 7.5}},
        {{1.4, 6.4, 1.4}, {-1.6, 0.4, 8.9}, 1.3, {7.5, 12.5}, {7.5, 8.5}},
    };
    make.turn(kHeap, Matter::kRough, kX, kY);
    for (const Log& log : kLogs) {
        const auto at = [&](const ShapeMaker::Vector& end) { return ShapeMaker::Vector{kX + end.x, kY + end.y, end.z}; };
        make.add_spike({at(log.foot), at(log.tip), log.thick, log.from, log.to, log.thick * 0.82}, Matter::kWood, 1);
    }
    make.add_foot(kX, kY, 9, 8.6, true);
}

// A ball of glass. The white ring in its picture is its edge.
void add_orb(ShapeMaker& make) {
    constexpr double kX = 7, kY = -4.6, kRadius = 5.9, kHigh = 5.4;
    const int pieces = 2 * make.detail() + 2;
    std::vector<ShapeMaker::Ring> rings;
    for (int i = 0; i <= pieces; i++) {
        const double angle = kPi * i / pieces, up = -std::cos(angle), radius = i == pieces ? 0 : std::max(std::sin(angle), 0.2) * kRadius;
        rings.push_back({radius, radius, kAll, kHigh + kHigh * std::max(up, -0.98), 0.81 + 0.19 * up, Matter::kGlass});
    }
    rings.front().z = 0;
    make.turn(rings.data(), static_cast<int>(rings.size()), kX, kY);
    make.fit({1, 1, 13, 12});
    make.add_foot(kX, kY, 5, 4, true);
}

// The ring on the machine that charges rods, of blue glass, and the dark hole in it that they stand in
void add_eye(ShapeMaker& make) {
    constexpr double kX = 5, kY = -5.2, kMiddle = 2.95, kThick = 1.75, kHigh = 1.5;
    const int pieces = 4 * make.detail();
    std::vector<ShapeMaker::Ring> rings = {{4.3, 4.3, kAll, 0, 0.6, Matter::kGlass}};
    // From its outer side over its top and down into the hole
    for (int i = 0; i <= pieces; i++) {
        const double angle = kPi * (1.15 * i / pieces - 0.08), radius = kMiddle + kThick * std::cos(angle), up = std::sin(angle);
        rings.push_back({radius, radius, kAll, kHigh + kThick * up, 0.8 + 0.2 * up, Matter::kGlass});
    }
    rings.push_back({0, 0, kAll, 0.5, 0.25, Matter::kGlass});
    make.turn(rings.data(), static_cast<int>(rings.size()), kX, kY);
    make.fit({0.6, 0.6, 9.4, 9.4});
    make.add_foot(kX, kY, 4.4, 3.6, true);
}

// --- What a mason cuts and a smith forges ----------------------------------------------------------------------------

void add_block(ShapeMaker& make) {
    constexpr double kX = 8, kY = -6.6, kWide = 7.8, kDeep = 6.4;
    constexpr Matter::Kind kPale = Matter::kClay;  // so smooth, and as well known by its colour
    constexpr ShapeMaker::Ring kRings[] = {
        {kWide, kDeep, 0.9, 0, 0.62, kPale, kSoft, {1.05, 1.05, 14.95, 14.95}},
        {kWide, kDeep, 0.9, 5.2, 0.90, kPale, kRounded, {1.05, 1.05, 14.95, 13.6}},
        {kWide - 0.35, kDeep - 0.35, 0.9, 5.8, 1, kPale, kSoft, {1.3, 1.3, 14.7, 13.3}},
        {5.1, 3.9, 0.6, 8.6, 1, kPale, kRounded, {3.95, 2.95, 12.05, 11.05}},
        {4.6, 3.4, 0.5, 8.9, 1, kPale, kSoft, {4.3, 3.3, 11.7, 10.7}},
        {0, 0, 0.5, 8.9, 1, kPale, kSoft, {8, 7, 8, 7}},
    };
    make.turn(kRings, kX, kY);
    make.add_foot(kX, kY, kWide + 2, kDeep + 2, false);
}

// The same of steel, with its lock on top.
void add_key_block(ShapeMaker& make, int frame) {
    constexpr double kX = 8, kY = -6.6, kWide = 7.6, kDeep = 6.4, kPlate = 7.0, kLock = 7.7, kThin = 0.05;
    constexpr double kHead = kY - 1.3, kSkirt = kY + 1.4;
    constexpr Matter::Kind kSteel = Matter::kSteel, kGold = Matter::kGold, kIron = Matter::kIron;
    const bool is_second = frame > 0;
    constexpr Window kSide = {1.2, 5.2, 1.8, 5.8};
    const Window edge = is_second ? Window{3.2, 1.2, 3.8, 1.8} : Window{2.2, 1.2, 2.8, 1.8}, plate = is_second ? Window{2.2, 5.2, 2.8, 5.8} : Window{3.2, 6.2, 3.8, 6.8};
    const Window gold = is_second ? Window{6.2, 3.2, 6.8, 3.8} : Window{5.2, 6.2, 5.8, 6.8}, hole = is_second ? Window{7.2, 5.2, 7.8, 5.8} : Window{7.2, 7.2, 7.8, 7.8};
    const ShapeMaker::Ring block[] = {
        {kWide, kDeep, 0.9, 0, 0.62, kSteel, kSoft, kSide},
        {kWide, kDeep, 0.9, 6.2, 0.95, kSteel, kRounded, kSide},
        {kWide - 0.5, kDeep - 0.5, 0.9, 6.8, 1, kSteel, kSoft, edge},
        {kWide - 1.4, kDeep - 1.3, 0.7, 7.5, 1, kSteel, kSharp, edge},
        {kWide - 1.8, kDeep - 1.7, 0.6, kPlate, 0.70, kSteel, kSharp, plate},
        {0, 0, 0.6, kPlate, 0.90, kSteel, kSoft, plate},
    };
    // The lock is a round head on a foot that is wider below, both of gold, and so is the hole in it.
    const ShapeMaker::Ring head[] = {
        {3.7, 3.0, kAll, kPlate, 0.70, kGold, kSoft, gold}, {3.7, 3.0, kAll, kLock - 0.2, 1, kGold, kRounded, gold},
        {3.4, 2.7, kAll, kLock, 1, kGold, kSoft, gold}, {0, 0, kAll, kLock, 1, kGold, kSoft, gold},
    };
    const ShapeMaker::Ring foot[] = {
        {2.7, 2.6, 0.5, kPlate, 0.70, kGold, kSoft, gold}, {2.7, 2.6, 0.5, kLock - 0.2, 1, kGold, kRounded, gold},
        {2.4, 2.3, 0.4, kLock, 1, kGold, kSoft, gold}, {0, 0, 0.4, kLock, 1, kGold, kSoft, gold},
    };
    const ShapeMaker::Ring above[] = {{2.3, 1.7, kAll, kLock, 0.8, kIron, kSoft, hole}, {0, 0, kAll, kLock + kThin, 0.8, kIron, kSoft, hole}};
    const ShapeMaker::Ring below[] = {{1.2, 2.2, 0.2, kLock, 0.8, kIron, kSoft, hole}, {0, 0, 0.2, kLock + kThin, 0.8, kIron, kSoft, hole}};
    make.turn(block, kX, kY);
    make.begin_layer();
    make.turn(head, kX, kHead);
    make.begin_layer();
    make.turn(foot, kX, kSkirt);
    make.begin_layer();
    make.turn(above, kX, kHead);
    make.turn(below, kX, kSkirt - 0.6);
    make.add_foot(kX, kY, kWide + 2, kDeep + 2, false);
}

// The plate on which a pot stands. It lies between the room, which is real, and the pot, which is painted, and has something of both: it is stone in the light of its room, as a
// mason has cut it, with edges that are a little round. But it is as plain and as clean as a drawing, the same one on every floor but for some of the hue of its walls, with a groove across each corner as the game
// draws it. So one sees where it is and where the next one begins, and looks at the pot. Whoever lifts that finds the round place where it stood.
void add_plate(ShapeMaker& make) {
    using Vector = ShapeMaker::Vector;
    constexpr double kX = 8, kY = -8, kWide = 7.7, kDeep = 7.7, kHigh = kPlateHigh, kRound = 0.65, kCut = 0.95, kBeside = 0.6, kDark = 1.5;
    constexpr double kGroove = 2.75, kHalf = 0.44, kDim = 0.34;                // how far from the corner it begins, half its width, and the light in its middle
    constexpr double kStood = 4.15, kInside = 3.55, kLit = 0.96;
    constexpr int kSides = 12;  // three for each quarter: so the round place and the eight corners of the field around it go together
    constexpr double kSmooth = 0.25;                                           // It has less of a mason's marks than a wall (body_shaders.h).
    const auto smooth = [&](PaintBox::Colour colour) {
        const Spot spot = in_colour(make, colour);
        return Spot{spot.column, spot.row - kSmooth};
    };
    const Spot stone = smooth(PaintBox::of_plate(make.walls(), false)), worn = smooth(PaintBox::of_plate(make.walls(), true));
    struct Point {
        Vector at, faces;
        double light;
    };
    const auto face = [&](const Point& a, const Point& b, const Point& c, const Point& d, const Spot& shows) {
        make.panel({{a.at, shows, a.light}, {b.at, shows, b.light}, {c.at, shows, c.light}, {d.at, shows, d.light}}, {a.faces, b.faces, c.faces, d.faces}, Matter::kStone);
    };
    // The corners of its outline, so far inside of that, from the left end of its front on around it as a clock goes seen from below
    struct Dot {
        double x, y;
    };
    const auto corner = [&](int number, double inside) {
        const double wide = kWide - inside, deep = kDeep - inside, cut = kCut - 0.586 * inside;
        const Dot dots[] = {{-wide + cut, deep}, {wide - cut, deep}, {wide, deep - cut}, {wide, -deep + cut}, {wide - cut, -deep}, {-wide + cut, -deep}, {-wide, -deep + cut}, {-wide, deep - cut}};
        return dots[number % 8];
    };
    make.lie();
    for (int i = 0; i < 8; i++) {
        const Dot from = corner(i, 0), to = corner(i + 1, 0), in_from = corner(i, kRound), in_to = corner(i + 1, kRound);
        const double x = to.y - from.y, y = from.x - to.x, long_as = -std::hypot(x, y);
        const Vector out{x / long_as, y / long_as, 0}, bent{out.x * 0.80, out.y * 0.80, 0.60}, level{out.x * 0.30, out.y * 0.30, 0.95};
        const auto at = [&](const Dot& dot, double z, const Vector& faces, double light) { return Point{{kX + dot.x, kY + dot.y, z}, faces, light}; };
        face(at(from, kHigh - kRound, out, 0.62), at(to, kHigh - kRound, out, 0.62), at(to, 0, out, 0.30), at(from, 0, out, 0.30), stone);
        face(at(in_from, kHigh, level, 1), at(in_to, kHigh, level, 1), at(to, kHigh - kRound, bent, 0.95), at(from, kHigh - kRound, bent, 0.95), worn);
    }
    const auto level = [&](const Dot& a, const Dot& b, const Dot& c, const Dot& d) {
        const auto at = [&](const Dot& dot) { return Point{{kX + dot.x, kY + dot.y, kHigh}, {0, 0, 1}, kLit}; };
        face(at(a), at(b), at(c), at(d), stone);
    };
    constexpr double kIn = kWide - kRound, kInDeep = kDeep - kRound, kFrom = kGroove + kHalf, kTo = kGroove - kHalf;
    // Where it stood the stone is worn: a round place whose edge goes down. Its points go around it from the front on, to the right first.
    const auto way = [](int number) { return Dot{std::sin(2 * kPi * number / kSides), std::cos(2 * kPi * number / kSides)}; };
    const auto seat = [&](double wide, int number) { return Dot{wide * way(number).x, kPlateY - kY + wide * way(number).y}; };
    const auto rim = [&](double wide, int number, double light) {
        const Dot dot = seat(wide, number), out = way(number);
        return Point{{kX + dot.x, kY + dot.y, kHigh}, {-0.45 * out.x, -0.45 * out.y, 0.89}, light};
    };
    for (int i = 0; i < kSides; i++) face(rim(kInside, i, kLit), rim(kInside, i + 1, kLit), rim(kStood, i + 1, 0.62), rim(kStood, i, 0.62), stone);
    for (int i = 0; i < kSides / 2 - 1; i++) level(seat(kInside, kSides - 2 - i), seat(kInside, i + 1), seat(kInside, i), seat(kInside, kSides - 1 - i));
    // And the field around that, as far as the grooves and the edge. Everything of the top lies in one plane and nothing of it on anything else.
    const Dot field[] = {{kIn - kFrom, kInDeep}, {kIn, kInDeep - kFrom}, {kIn, -kInDeep + kFrom}, {kIn - kFrom, -kInDeep},
                         {-kIn + kFrom, -kInDeep}, {-kIn, -kInDeep + kFrom}, {-kIn, kInDeep - kFrom}, {-kIn + kFrom, kInDeep}};
    for (int quarter = 0; quarter < 4; quarter++) {
        const int first = 3 * quarter;
        const Dot &from = field[2 * quarter], &to = field[2 * quarter + 1], &next = field[(2 * quarter + 2) % 8];
        level(seat(kStood, first + 1), seat(kStood, first + 2), to, from);
        level(seat(kStood, first + 2), seat(kStood, first + 3), next, to);
        level(seat(kStood, first + 3), seat(kStood, first + 4), next, next);
    }
    for (const int to_front : {-1, 1}) {
        for (const int to_right : {-1, 1}) {
            // In a mirror they go around the other way.
            const bool turns = to_front * to_right < 0;
            const auto on = [&](double far, bool on_front) {
                const Dot dot = on_front ? Dot{to_right * (kIn - far), to_front * kInDeep} : Dot{to_right * kIn, to_front * (kInDeep - far)};
                return dot;
            };
            // Both sides of the groove look into it.
            const auto side = [&](double outer, double outer_light, double inner, double inner_light, double looks) {
                const Vector faces = {looks * to_right * 0.36, looks * to_front * 0.36, 0.86};
                const auto at = [&](double far, bool on_front, double light) {
                    const Dot dot = on(far, on_front);
                    return Point{{kX + dot.x, kY + dot.y, kHigh}, faces, light};
                };
                const Point a = at(inner, true, inner_light), b = at(inner, false, inner_light), c = at(outer, false, outer_light), d = at(outer, true, outer_light);
                if (turns) face(a, d, c, b, stone);
                else face(a, b, c, d, stone);
            };
            side(kGroove, kDim, kFrom, kLit, 1);
            side(kTo, kLit, kGroove, kDim, -1);
            constexpr double kTip = kCut - 0.586 * kRound;
            const Dot a = on(kTo, true), b = on(kTo, false), c = on(kTip, false), d = on(kTip, true);
            if (turns) level(a, d, c, b);
            else level(a, b, c, d);
        }
    }
    // Around it, for it would lie in the shade of its own foot
    for (const int side : {-1, 1}) {
        make.add_foot(kX + side * (kWide + kBeside), kY, kDark, kDeep + kDark, false);
        make.add_foot(kX, kY + side * (kDeep + kBeside), kWide + kDark, kDark, false);
    }
}

// The knob of a switch, which lies on such a plate and hides its dome: copper with a golden rim, on a dark red foot in a black slot. Each part has the
// colour of one pixel of its picture. Under somebody's feet it goes down by one row, and one has to see that at once: its field is as wide as itself then,
// and gold is only its steep side. So whoever stands before it sees a lip of that, and nobody sees any behind the field or beside it.
void add_knob(ShapeMaker& make, int frame) {
    constexpr double kX = 8, kY = -7.5, kWide = 4.4, kSlot = 5.3, kInSlot = 0.5, kHigh = 2.9;
    constexpr double kField = 4, kLow = kHigh - kSolidRise, kUnder = 0.1, kSpread = 0.3;
    constexpr Matter::Kind kPolished = Matter::kClay;  // as the pots beside it: copper would mirror the dark above it
    constexpr Window kFront = {7.2, 10.2, 7.8, 10.8}, kCopper = {7.2, 6.2, 7.8, 6.8}, kBack = {7.2, 3.2, 7.8, 3.8}, kCorner = {5.2, 4.2, 5.8, 4.8};
    constexpr Level kUp[] = {
        {kSlot, 0, 0.30, kSoft, kFront}, {kSlot - 0.3, kInSlot, 0.15, kSharp, kFront}, {kWide, kInSlot, 0.10, kSharp, kFront},
        {kWide, kInSlot, 0.55, kSoft, kFront}, {kWide, kHigh - 0.6, 1, kSharp, kFront},
        {kWide, kHigh - 0.6, 1, kSoft, kBack}, {kWide - 0.3, kHigh - 0.1, 1, kSoft, kBack}, {kWide - 0.9, kHigh, 1, kSharp, kBack},
        {kWide - 0.9, kHigh, 1, kSoft, kCopper}, {0, kHigh + 0.1, 1, kSoft, kCopper},
    };
    constexpr Level kDown[] = {
        {kSlot, 0, 0.45, kSoft, kCorner}, {kSlot - 0.3, kInSlot, 0.45, kSharp, kCorner}, {kField + kSpread, kUnder, 0.10, kSharp, kCorner},
        {kField + kSpread, kUnder, 0.45, kSoft, kFront}, {kField, kLow, 1, kSharp, kFront},
        {kField, kLow, 1, kSoft, kCopper}, {0, kLow + 0.1, 1, kSoft, kCopper},
    };
    if (frame > 0) make.turn(kDown, kPolished, kX, kY);
    else make.turn(kUp, kPolished, kX, kY);
    make.add_foot(kX, kY, kSlot + 0.4, kSlot + 0.4, true);
}

// A heavy block of dark steel with a groove around it, whose upper edge is worn bright. On it lies a smaller one, and twelve white points stick out of that:
// two to each side and one to each corner. On top is a white frame around a grey field. Each part has the colour of one of its pixels. What is dark takes
// that of its body: a pixel of a black line has another colour by then (outlines.h).
void add_spikes(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.6, kTop = 5.2, kStep = kTop + 0.8, kPlateTop = kStep + 0.7;
    constexpr Matter::Kind kBlade = Matter::kBlade;
    constexpr Window kDark = {4.4, 4.4, 4.6, 4.6}, kSilver = {0.4, 0.4, 0.6, 0.6}, kWhite = {5.4, 5.4, 5.6, 5.6}, kFace = {7.4, 7.4, 7.6, 7.6};
    constexpr ShapeMaker::Ring kBlock[] = {
        {5.8, 5.2, 0.9, 0, 0, kBlade, kSoft, kDark},           {5.8, 5.2, 0.9, 0.5, 0.10, kBlade, kSharp, kDark},
        {6.2, 5.6, 1.1, 0.5, 0, kBlade, kSoft, kSilver},       {6.2, 5.6, 1.1, 2.0, 0.08, kBlade, kSharp, kSilver},
        {5.7, 5.1, 0.9, 2.3, 0, kBlade, kSoft, kDark},         {5.7, 5.1, 0.9, 3.4, 0, kBlade, kSharp, kDark},
        {6.2, 5.6, 1.1, 3.6, 0.10, kBlade, kSoft, kSilver},    {6.2, 5.6, 1.1, kTop - 0.4, 0.25, kBlade, kSharp, kSilver},
        {6.2, 5.6, 1.1, kTop - 0.4, 0.85, kBlade, kSoft, kSilver}, {5.8, 5.2, 0.8, kTop, 0.85, kBlade, kSharp, kSilver},
        {5.8, 5.2, 0.8, kTop, 0.20, kBlade, kSoft, kDark},     {4.4, 3.9, 0.5, kTop, 0, kBlade, kSharp, kDark},
    };
    constexpr ShapeMaker::Ring kUpper[] = {
        {4.5, 4.0, 0.7, kTop - 0.1, 0, kBlade, kSoft, kDark},  {4.5, 4.0, 0.7, kStep - 0.3, 0.20, kBlade, kSharp, kDark},
        {4.2, 3.7, 0.6, kStep, 0.95, kBlade, kSharp, kDark},   {4.2, 3.7, 0.6, kStep, 0.70, kBlade, kSoft, kDark},
        {3.0, 2.5, 0.4, kStep, 0.35, kBlade, kSharp, kDark},
    };
    constexpr ShapeMaker::Ring kPlate[] = {
        {3.1, 2.6, 0.4, kStep - 0.1, 0.10, kBlade, kSoft, kFace},    {3.1, 2.6, 0.4, kPlateTop - 0.3, 0.70, kBlade, kSharp, kFace},
        {2.8, 2.3, 0.3, kPlateTop, 1, kBlade, kSharp, kWhite},       {1.9, 1.4, 0.2, kPlateTop, 1, kBlade, kSharp, kWhite},
        {1.9, 1.4, 0.2, kPlateTop, 0.30, kBlade, kSharp, kFace},     {1.5, 1.0, 0.2, kPlateTop, 0.70, kBlade, kSharp, kFace},
        {0, 0, 0.2, kPlateTop, 0.80, kBlade, kSharp, kFace},
    };
    make.turn(kBlock, kX, kY);
    make.begin_layer();
    make.turn(kUpper, kX, kY);
    make.turn(kPlate, kX, kY);
    constexpr double kAside = 1.6, kFoot = kTop + 0.1, kRadius = 0.92, kPoint = 0.20, kFar = 8.4;
    constexpr ShapeMaker::Spot kSides[] = {{5.5, 5.5}, {5.5, 5.5}, {5.5, 5.5}};
    const auto add = [&](double x, double y, double to_x, double to_y, double rises) {
        make.add_spike({{kX + x, kY + y, kFoot}, {kX + to_x, kY + to_y, kTop + rises}, kRadius, {}, {}, kPoint, kSides}, kBlade);
    };
    for (const double side : {-1.0, 1.0}) {
        // Those that point at us rise less, or one would see nothing but their points.
        const bool is_near = side > 0;
        for (const double other : {-1.0, 1.0}) {
            add(side * 3.7, other * kAside, side * kFar, other * kAside, 2.4);
            add(other * kAside, side * 3.2, other * kAside, side * kFar, is_near ? 0.8 : 3.0);
            add(other * 3.6, side * 3.1, other * 7.5, side * 7.3, is_near ? 1.0 : 2.6);
        }
    }
    make.add_foot(kX, kY, 8, 8, true);
}

// A tray of iron with a round rim, and in a hole of its floor a cup that holds the fire. It stands on four feet that spread, and what is between them is dark. It has
// the colour of the tray's side: what is black in the drawing is too deep for the light, and the tray's floor is drawn red as long as it burns. Only its rim, the slope
// inside that and the rim of the cup are paler, as they are drawn: hands and pokers have rubbed them bare.
void add_torch(ShapeMaker& make) {
    constexpr double kX = 8, kY = -6.9;
    constexpr Matter::Kind kMetal = Matter::kIron, kRubbed = Matter::kSteel;  // where hands and pokers have rubbed it bright
    // The game darkens its drawing pixel by pixel, so in a dark room each side shows a pixel near it. All of a row or a column have one colour, whether it burns or not.
    constexpr double kPlain = Modeller::kPlain;
    constexpr Window kAlways = {2.5, 11.5 + kPlain, 13.5, 11.5 + kPlain}, kBare = {1.5, 1.5 + kPlain, 1.5, 9.5 + kPlain}, kLip = {1.5, 5.5 + kPlain, 1.5, 5.5 + kPlain};
    constexpr ShapeMaker::Spot kSame = {5.5, 11.5 + kPlain};
    constexpr double kUnder = 3.2;  // its lower side above the floor
    for (const double back : {-1.0, 1.0}) {
        for (const double side : {-1.0, 1.0}) {
            const double x = kX + side * 6.6, y = kY + back * 5.2;
            const ShapeMaker::Ring foot[] = {{1.45, 1.4, ShapeMaker::kAll, 0, 0.72, kMetal, kSoft, kAlways},
                                             {1.45, 1.4, ShapeMaker::kAll, 0.9, 0.94, kMetal, kRounded, kAlways},
                                             {0, 0, ShapeMaker::kAll, 1.5, 1, kMetal, kSoft, kAlways}};
            make.turn(foot, x, y);
            make.add_spike({{x, y, 1}, {kX + side * 4.2, kY + back * 3.2, kUnder + 1.4}, 1.05, kSame, kSame, 1.3}, kMetal);
        }
    }
    constexpr ShapeMaker::Ring kBetween[] = {{5.2, 3.6, 1.6, 0, 0.14, kMetal, kSoft, kAlways}, {5.0, 3.6, 1.6, kUnder + 0.2, 0.26, kMetal, kSoft, kAlways}};
    make.turn(kBetween, kX, kY);
    make.begin_layer();
    constexpr ShapeMaker::Ring kRings[] = {
        {4.2, 3.6, 1.6, kUnder, 0.26, kMetal, kSoft, kAlways},
        {5.4, 4.6, 2.0, kUnder + 0.6, 0.46, kMetal, kSoft, kAlways},
        {6.6, 5.4, 2.4, 5.6, 0.74, kMetal, kSoft, kAlways},
        {6.9, 5.7, 2.5, 7.2, 0.84, kMetal, kRounded, kAlways},
        {7.4, 6.2, 2.8, 7.7, 0.92, kMetal, kSoft, kAlways},
        {7.4, 6.2, 2.8, 7.7, 0.74, kRubbed, kSoft, kBare},
        {7.4, 6.2, 2.8, 8.7, 0.90, kRubbed, kRounded, kBare},
        {7.0, 5.8, 2.6, 9.1, 0.90, kRubbed, kSoft, kBare},
        {6.5, 5.2, 2.2, 9.1, 0.90, kRubbed, kRounded, kBare},
        {6.2, 4.9, 2.0, 8.7, 0.70, kMetal, kSoft, kBare},
        {5.6, 4.3, 1.8, 7.9, 0.64, kMetal, kSharp, kBare},
        {5.6, 4.3, 1.8, 7.9, 0.92, kMetal, kSharp, kAlways},
        {3.9, 3.4, ShapeMaker::kAll, 7.8, 0.86, kMetal, kSharp, kAlways},
        {3.8, 3.3, ShapeMaker::kAll, 6.8, 0.22, kMetal, kSharp, kAlways},
        {3.1, 2.7, ShapeMaker::kAll, 6.8, 0.22, kMetal, kSharp, kAlways},
        {3.0, 2.6, ShapeMaker::kAll, 8.4, 0.90, kRubbed, kRounded, kLip},
        {2.3, 2.0, ShapeMaker::kAll, 8.4, 0.90, kMetal, kRounded, kLip},
        {2.0, 1.7, ShapeMaker::kAll, 7.2, 0.26, kMetal, kSharp, kAlways},
        {0, 0, ShapeMaker::kAll, 7.1, 0.20, kMetal, kSoft, kAlways},
    };
    make.turn(kRings, kX, kY);
    make.add_foot(kX, kY, 10, 8.4, false);
}

// --- What miners look for --------------------------------------------------------------------------------------------

// Where a gem grows in the picture of its rock, half as wide as it is and how high.
struct Gem {
    double column, row, radius, high;
};
// The colours of the rock and those of its gems, from the light ones to the dark: pixels of the picture.
struct GemRock {
    Spot stone[3], tones[6];
    Gem gems[6];
};
constexpr GemRock kGemRocks[] = {
    {{{2.5, 7.5}, {3.5, 10.5}, {3.5, 12.5}}, {{11.5, 6.5}, {12.5, 6.5}, {4.5, 5.5}, {9.5, 7.5}, {13.5, 6.5}, {13.5, 9.5}},
     {{4.5, 4.4, 2.8, 5.2}, {11.7, 7.5, 3, 5.3}, {6.5, 9.7, 2.1, 3.8}}},
    {{{5.5, 8.5}, {10.5, 9.5}, {3.5, 12.5}}, {{11.5, 4.5}, {13.5, 4.5}, {13.5, 4.5}, {3.5, 4.5}, {14.5, 5.5}, {13.5, 7.5}},
     {{3, 3, 2.5, 4.6}, {5.6, 4.8, 1.8, 3.4}, {11.7, 5.4, 2.8, 5.2}, {6.2, 10, 1.7, 3.2}}},
    {{{10.5, 7.5}, {2.5, 9.5}, {4.5, 12.5}}, {{8.5, 3.5}, {8.5, 4.5}, {8.5, 4.5}, {7.5, 8.5}, {3.5, 5.5}, {9.5, 6.5}},
     {{3.6, 4.1, 2.5, 4.6}, {9.6, 4.1, 2.7, 5}, {7.2, 8.2, 1.4, 2.7}, {4.9, 10.2, 2.1, 3.8}}},
    {{{7.5, 9.5}, {9.5, 10.5}, {13.5, 11.5}}, {{4.5, 4.5}, {4.5, 5.5}, {5.5, 5.5}, {5.5, 6.5}, {2.5, 5.5}, {5.5, 8.5}},
     {{4.8, 6, 3.1, 5.3}, {8.6, 4.1, 2.8, 5}, {10.6, 7.2, 3, 5.3}}},
    {{{4.5, 7.5}, {10.5, 7.5}, {2.5, 11.5}}, {{5.5, 9.5}, {5.5, 3.5}, {9.5, 5.5}, {11.5, 5.5}, {7.5, 4.5}, {9.5, 11.5}},
     {{4.4, 3.8, 2.2, 4}, {10.1, 3.7, 2.8, 5.2}, {6.9, 10.1, 3.1, 5.5}}},
    {{{11.5, 8.5}, {6.5, 10.5}, {8.5, 12.5}}, {{3.5, 6.5}, {9.5, 4.5}, {2.5, 6.5}, {8.5, 7.5}, {9.5, 5.5}, {11.5, 5.5}},
     {{3, 6.9, 1.8, 3.4}, {9.5, 4.4, 2.5, 7.5}, {5.5, 9.5, 1.5, 2.9}, {11.5, 11.5, 1.6, 3.1}}},
    {{{6.5, 8.5}, {5.5, 8.5}, {8.5, 12.5}}, {{11.5, 7.5}, {12.5, 6.5}, {12.5, 7.5}, {2.5, 8.5}, {11.5, 6.5}, {2.5, 9.5}},
     {{4.5, 4.5, 2.7, 5}, {2.5, 8.4, 1.3, 2.3}, {5.7, 10.7, 2.1, 3.8}, {11.9, 7.8, 3.1, 5.5}}},
    {{{10.5, 6.5}, {2.5, 10.5}, {2.5, 11.5}}, {{4.5, 7.5}, {4.5, 7.5}, {5.5, 7.5}, {5.5, 7.5}, {11.5, 7.5}, {10.5, 10.5}},
     {{10.2, 3, 2.8, 5.2}, {6.2, 5.8, 1.4, 2.5}, {4.7, 7.9, 2.2, 4}, {8.6, 7.9, 1.3, 2.5}, {11.7, 9.2, 2.4, 4.4}, {5, 12.3, 1.9, 3.6}}},
    {{{11.5, 6.5}, {4.5, 10.5}, {4.5, 12.5}}, {{8.5, 3.5}, {9.5, 4.5}, {9.5, 4.5}, {7.5, 9.5}, {6.5, 7.5}, {10.5, 10.5}},
     {{5.2, 4, 2.4, 4.4}, {9.6, 4.3, 2.6, 4.8}, {6, 9.3, 2.7, 5}, {12, 9.5, 2.3, 4.2}}},
    {{{7.5, 6.5}, {8.5, 9.5}, {1.5, 9.5}}, {{2.5, 7.5}, {2.5, 7.5}, {13.5, 7.5}, {13.5, 7.5}, {8.5, 9.5}, {1.5, 9.5}},
     {{3.8, 2.8, 2.2, 5}, {10.6, 3.2, 2.2, 5}, {12.9, 8.4, 1.6, 3.2}, {2.8, 8.4, 1.6, 3.2}, {7.8, 9.8, 1.9, 3.6}}},
};

// A stone with three rows of sides, each with a colour of its own.
struct Rough {
    static constexpr double kFoot = 0.80, kWaist = 0.5, kNeck = 0.82;  // how wide it is at its foot, where it is widest and where its top begins
    double x, y, foot, radius, high, narrow, lean_x, lean_y;           // `narrow` is how wide it still is there
    const Spot *low, *middle, *top;                                    // the colours of each row
    Matter::Kind side, tip;
};
void add_rough(ShapeMaker& make, const Rough& stone) {
    const auto at = [&](double part) {
        return ShapeMaker::Vector{stone.x + part * stone.lean_x, stone.y + part * stone.lean_y, stone.foot + part * stone.high};
    };
    constexpr double kWaist = Rough::kWaist, kNeck = Rough::kNeck;
    const double neck = stone.radius * stone.narrow;
    make.add_spike({at(0), at(kWaist), stone.radius * Rough::kFoot, {}, {}, stone.radius, stone.low}, stone.side);
    make.add_spike({at(kWaist), at(kNeck), stone.radius, {}, {}, neck, stone.middle}, stone.side);
    make.add_spike({at(kNeck), at(1), neck, {}, {}, 0, stone.top}, stone.tip);
}

// Lumps of stone around a low hill, and gems that stand on it. Every one of all these leans outwards.
void add_gem_rock(ShapeMaker& make, int frame) {
    constexpr double kX = 8, kY = -7.2, kRows = 16, kLean = 0.05, kReach = 5.6, kLonger = 1.19, kSunk = 0.3, kBlunt = 0.76;
    constexpr Matter::Kind kRough = Matter::kRough;
    constexpr struct {
        double x, y, radius, high;
    } kLumps[] = {{5.3, -10.0, 3.0, 4.8}, {10.8, -10.1, 3.1, 5.0}, {3.7, -7.0, 2.8, 4.0}, {12.5, -7.2, 2.7, 3.9},
                  {5.1, -4.4, 3.1, 3.6},  {11.1, -4.3, 3.0, 3.8}, {8.0, -3.6, 2.8, 3.3}};
    const GemRock& rock = kGemRocks[std::clamp(frame, 0, static_cast<int>(std::size(kGemRocks)) - 1)];
    const auto only = [](const Spot& spot) { return Window{spot.column - 0.3, spot.row - 0.3, spot.column + 0.3, spot.row + 0.3}; };
    const Spot &brown = rock.stone[0], &grey = rock.stone[1], &dark = rock.stone[2];
    const Spot feet[] = {grey, dark, dark}, sides[] = {grey, grey, dark}, tops[] = {brown, grey, grey};
    const Window low = only(dark), top = only(brown);
    const ShapeMaker::Ring rings[] = {
        {5.6, 4.6, kAll, 0, 0.6, kRough, kSoft, low},    {5.9, 4.9, kAll, 1.0, 0.85, kRough, kSoft, low}, {5.6, 4.7, kAll, 2.0, 1, kRough, kSoft, low},
        {4.9, 4.1, kAll, 2.8, 1, kRough, kRounded, low}, {4.9, 4.1, kAll, 2.8, 0.9, kRough, kSoft, top},  {2.8, 2.4, kAll, 3.4, 0.95, kRough, kSoft, top},
        {0, 0, kAll, 3.6, 0.95, kRough, kSoft, top},
    };
    make.turn(rings, kX, kY);
    for (const auto& lump : kLumps) {
        add_rough(make, {lump.x, lump.y, kSunk, lump.radius, lump.high, kBlunt, kLean * (lump.x - kX), kLean * (lump.y - kY - 0.5), feet, sides, tops, kRough, kRough});
    }
    const auto height_at = [&](double x, double y) {
        const double away = std::hypot(x - kX, (y - kY) * kLonger);
        size_t inner = 2;
        while (away < rings[inner].wide) inner++;
        const ShapeMaker::Ring &from = rings[inner - 1], &to = rings[inner];
        double height = from.z + (to.z - from.z) * std::clamp((from.wide - away) / std::max(from.wide - to.wide, 0.01), 0.0, 1.0);
        for (const auto& lump : kLumps) {
            const double out = std::hypot(x - lump.x, y - lump.y) / lump.radius;
            if (out < kBlunt) height = std::max(height, kSunk + lump.high * (1 - (1 - Rough::kNeck) * out / kBlunt));
        }
        return height;
    };
    for (const Gem& gem : rock.gems) {
        if (gem.radius <= 0) break;
        // It stands on the rock, at the row of its picture or as near to that as there is rock.
        const double reach = std::sqrt(std::max(kReach * kReach - (gem.column - kX) * (gem.column - kX), 0.0)) / kLonger;
        double y = kY, foot = 3;
        for (int i = 0; i < 10; i++) {
            y = std::clamp((gem.row - kRows + (foot + 0.42 * gem.high) * kTowardsY) / kTowardsZ, kY - reach, kY + reach);
            foot = (foot + height_at(gem.column, y + 0.7 * gem.radius)) / 2;
        }
        add_rough(make, {gem.column, y, foot - kSunk, gem.radius, gem.high + kSunk, 0.55, kLean * gem.high * (gem.column - kX), kLean * gem.high * (y - kY - 0.5),
                         &rock.tones[3], &rock.tones[2], &rock.tones[0], Matter::kGlass, Matter::kCrystal});
    }
    make.add_foot(kX, kY, 9, 8, true);
}

// --- What a carpenter builds -----------------------------------------------------------------------------------------

// A board in a frame that leans against a post, so that light falls onto the writing, under a beam with thick ends. Everything has the colour of
// its wood in the picture, but the board is dark, and as in the picture a line of it is left around the frame: in a small picture that is what keeps
// it apart from a floor of the same colour. The words on it are as large as they are drawn there.
void add_sign(ShapeMaker& make) {
    constexpr double kX = 8, kLong = 13.8, kThick = 1, kFrame = 1, kRaised = 0.5, kLine = 0.7;
    constexpr struct Paint {
        double row, open;  // a row of the picture that has one colour, and how much light gets there
    } kPale = {4.5, 1}, kDark = {8.5, 0.24};
    constexpr Matter::Kind kWood = Matter::kWood;
    constexpr Window kPlain = {10.2, 4.2, 13.8, 4.8}, kFoot = {7.1, 13.1, 8.9, 14.9};
    constexpr ShapeMaker::Vector kBeamAt = {kX - kLong / 2, -4.7, 15.8}, kPostAt = {kX, -3.8, 0};
    constexpr ShapeMaker::Ring kBeam[] = {
        {0, 0, 0.4, 0, 0.9, kWood, kSharp, kPlain},            {2.0, 1.5, 0.4, 0, 0.9, kWood, kRounded, kPlain},
        {2.3, 1.8, 0.6, 0.4, 1, kWood, kSoft, kPlain},         {2.3, 1.8, 0.6, 1.5, 1, kWood, kRounded, kPlain},
        {2.0, 1.4, 0.5, 1.9, 1, kWood, kSoft, kPlain},         {2.0, 1.4, 0.5, kLong - 1.9, 1, kWood, kRounded, kPlain},
        {2.3, 1.8, 0.6, kLong - 1.5, 1, kWood, kSoft, kPlain}, {2.3, 1.8, 0.6, kLong - 0.4, 1, kWood, kRounded, kPlain},
        {2.0, 1.5, 0.4, kLong, 0.9, kWood, kSharp, kPlain},    {0, 0, 0.4, kLong, 0.9, kWood, kSoft, kPlain},
    };
    constexpr ShapeMaker::Ring kPost[] = {
        {1.5, 1.3, 0.4, 0, 0.65, kWood, kSoft, kFoot},
        {1.5, 1.3, 0.4, 4, 0.85, kWood, kSoft, kFoot},
        {1.5, 1.3, 0.4, 7, 0.60, kWood, kSoft, kFoot},
    };
    constexpr ShapeMaker::Ring kEnd[] = {
        {1.4, 1.2, 0.4, 15.8, 0.8, kWood, kSoft, kPlain},
        {1.4, 1.2, 0.4, 18.6, 1, kWood, kRounded, kPlain},
        {1.0, 0.8, 0.3, 19.0, 1, kWood, kSoft, kPlain},
        {0, 0, 0.3, 19.2, 1, kWood, kSoft, kPlain},
    };
    make.turn(kBeam, 0, 0);
    make.lay_down(true, kBeamAt);
    if (AllAround::is_on()) {
        // Behind the board one sees that the post carries the beam.
        constexpr ShapeMaker::Ring kWhole[] = {{1.5, 1.3, 0.4, 0, 0.65, kWood, kSoft, kFoot}, {1.5, 1.3, 0.4, 4, 0.85, kWood, kSoft, kFoot}, {1.5, 1.3, 0.4, 16.4, 0.8, kWood, kSoft, kFoot}};
        make.turn(kWhole, kPostAt.x, kPostAt.y - 2.1);
        // A short cleat under the lower edge holds the board at its angle.
        make.draw_out({{-1.95, 9.0, kPale.row, 0.72}, {-5.2, 9.0, kPale.row, 0.60}}, {kX - 1, kX + 1, 4.2, 11.8}, kWood, 1, 0);
    } else {
        make.turn(kPost, kPostAt.x, kPostAt.y);
    }
    make.turn(kEnd, kPostAt.x, kPostAt.y);
    // Down the board there are six rows of the picture. `above` is how far something is before its back.
    const auto lath = [&](double left, double right, double first, double last, double above, double thick, const Paint& paint, int layer) {
        // From the side the back of the board must meet the post and tuck under the beam.
        const double back = AllAround::is_on() ? -4.95 : -4.3, top = AllAround::is_on() ? 14.5 : 13.2;
        constexpr double kDown = 1.22, kForward = 0.54, kOut = 0.914, kUp = 0.406;
        const auto step = [&](double at, double out) {
            return ShapeMaker::Step{back + kForward * at + kOut * out, top - kDown * at + kUp * out, paint.row, paint.open};
        };
        make.draw_out({step(first, above), step(last, above)}, {left, right, 4.2, 11.8}, kWood, thick, layer);
        if (AllAround::is_on()) make.draw_out({step(last, above + thick), step(last, above)}, {left, right, 4.2, 11.8}, kWood, 0, layer);
    };
    lath(2 - kLine, 14 + kLine, 0, 6 + kLine, 0, kThick, kDark, 0);
    // What lies on it ends below the beam.
    for (const double left : {2.0, 14 - kFrame}) lath(left, left + kFrame, 0.8, 6, kThick, kRaised, kPale, 1);
    lath(2 + kFrame, 14 - kFrame, 5, 6, kThick, kRaised, kPale, 1);
    for (const double line : {1.1, 3.1}) {
        for (const double left : {4.0, 7.0, 10.0}) lath(left, left + 2, line, line + 1, kThick, 0.15, kPale, 1);
    }
    if (AllAround::is_on()) {
        make.add_foot(kPostAt.x, kPostAt.y - 2.1, 4.6, 3, true);
    } else {
        make.add_foot(kPostAt.x, kPostAt.y + 1.8, 7, 3.6, true);
    }
}

}  // namespace

// Everything on it has the colour of one pixel of its picture.
void add_roller(double wide, double deep, double turned, int frame, const SolidPlace& place, int detail, ShapeFaces& to) {
    constexpr double kKnob = 3.5, kAxle = 1.3, kBar = 5.3, kBand = 5.7, kEnd = 8, kApart = 8, kTip = 8.1;
    constexpr Matter::Kind kBlade = Matter::kBlade;
    const bool across = wide >= deep;
    const double length = std::max(wide, deep), last = length - kEnd;
    const auto one = [&](double along, double aside) {
        const Spot at = across ? Spot{along, aside} : Spot{aside, along};
        return Window{at.column - 0.2, at.row - 0.2, at.column + 0.2, at.row + 0.2};
    };
    const Window gold = one(9, 5.5), steel = one(6.5, 5.5), dark = one(3.5, 0.5);
    const Window white = one(2.5, across == (frame == 0) ? 4.5 : 6.5);  // the band on its knobs, which rolls with it
    const Spot point = {white.left, white.top};
    const Level levels[] = {
        {0, 0.3, 1, kSoft, gold}, {kKnob - 0.7, 0.3, 1, kSoft, gold}, {kKnob, 1, 1, kSharp, gold}, {kKnob, 1, 1, kSoft, white}, {kKnob, 4.2, 1, kSharp, white},
        {kKnob, 4.2, 1, kSoft, gold}, {kKnob - 0.7, 5, 1, kSharp, gold},
        {kAxle, 5, 1, kSoft, steel}, {kAxle, kEnd, 1, kSharp, steel}, {kBand - 0.4, kEnd, 1, kSoft, dark}, {kBand, kEnd + 0.4, 1, kSoft, dark},
        {kBand, kEnd + 1.2, 1, kSharp, dark}, {kBar, kEnd + 1.2, 1, kSharp, gold}, {kBar, last - 1.2, 1, kSharp, gold}, {kBand, last - 1.2, 1, kSoft, dark},
        {kBand, last - 0.4, 1, kSoft, dark}, {kBand - 0.4, last, 1, kSharp, dark}, {kAxle, last, 1, kSoft, steel}, {kAxle, length - 5, 1, kSharp, steel},
        {kKnob - 0.7, length - 5, 1, kSoft, gold}, {kKnob, length - 4.2, 1, kSharp, gold}, {kKnob, length - 4.2, 1, kSoft, white}, {kKnob, length - 1, 1, kSharp, white},
        {kKnob, length - 1, 1, kSoft, gold}, {kKnob - 0.7, length - 0.3, 1, kSoft, gold},
        {0, length - 0.3, 1, kSoft, gold},
    };
    ShapeMaker make(place, detail, to);
    make.turn(levels, kBlade, 0, 0);
    const int spikes = static_cast<int>((last - kEnd) / kApart);
    const double first = kEnd + (last - kEnd - (spikes - 1) * kApart) / 2;
    for (int i = 0; i < 4 * spikes; i++) {
        const double angle = kPi / 2 * (i % 4 + turned), x = std::cos(angle), y = std::sin(angle), z = first + i / 4 * kApart;
        const double up = across ? y : x, facing = up * kTowardsZ + (across ? x * kTowardsY : 0);
        const double tip = up < 0 ? std::min(kTip, kBand / -up) : kTip;  // not into the floor
        make.add_spike({{x * (kBar - 0.4), y * (kBar - 0.4), z}, {x * tip, y * tip, z}, 1.5, point, point}, kBlade, facing > 0 ? 1 : -1);
    }
    make.lay_down(across, across ? ShapeMaker::Vector{0, -kBand, kBand} : ShapeMaker::Vector{kBand, -length, kBand});
    make.add_foot(across ? length / 2 : kBand, across ? -kBand : -length / 2, across ? length / 2 + 1 : kBand, across ? kBand : length / 2 + 1, false);
    make.finish();
}

void add_shape(ThingShape shape, const SolidPlace& place, int detail, ShapeFaces& to, int frame) {
    const bool is_fine = detail >= kFineShapes;
    if (is_arcade_machine(shape)) return add_arcade_machine(shape, place, is_fine, to);
    if (is_arcade_furniture(shape)) return add_arcade_furniture(shape, place, is_fine, to);
    if (is_fair(shape)) return add_fair(shape, place, is_fine, to);
    if (shape == ThingShape::kArcadePorch) return add_arcade_porch(place, is_fine, to);
    if (shape == ThingShape::kBook) return add_library_book(place, is_fine, to);
    if (shape == ThingShape::kPoolTable) return add_pool_table(place, is_fine, to);
    if (shape == ThingShape::kPoolTablePlayed) return add_played_table(place, to);
    if (is_snow_globe(shape)) return add_snow_globe(shape, place, is_fine, to);
    if (is_still_thing(shape)) return add_still_thing(shape, place, frame, is_fine, to);
    if (is_mine_cart(shape)) return add_mine_cart(shape, place, MineCart::of(frame), is_fine, to);
    ShapeMaker make(place, detail, to);
    switch (shape) {
        default:
        case ThingShape::kNone:
        case ThingShape::kStoreSign:
        case ThingShape::kHouseDoor:
        case ThingShape::kRoller:
        case ThingShape::kSwitchWall: return;
        case ThingShape::kPot: add_pot(make, {}, detail >= kFineShapes); break;
        case ThingShape::kSkull: add_skull(make); break;
        case ThingShape::kBlock: add_block(make); break;
        case ThingShape::kPlate: add_plate(make); break;
        case ThingShape::kKnob: add_knob(make, frame); break;
        case ThingShape::kSpikes: add_spikes(make); break;
        case ThingShape::kTorch: add_torch(make); break;
        case ThingShape::kOrb: add_orb(make); break;
        case ThingShape::kEye: add_eye(make); break;
        case ThingShape::kTent: add_tent(make); break;
        case ThingShape::kFirewood: add_firewood(make); break;
        case ThingShape::kSign: add_sign(make); break;
        case ThingShape::kKeyBlock: add_key_block(make, frame); break;
        case ThingShape::kGemRock: add_gem_rock(make, frame); break;
        case ThingShape::kFairyPost: add_fairy_post(make); break;
    }
    make.finish();
    if (shape == ThingShape::kFirewood) add_camp(place, is_fine, to);
}

}  // namespace beyond
