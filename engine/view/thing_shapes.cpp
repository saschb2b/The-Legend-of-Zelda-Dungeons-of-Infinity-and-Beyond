#include "view/thing_shapes.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/arcade_shapes.h"
#include "view/built_shapes.h"
#include "view/mine_carts.h"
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

// --- What a potter turns ---------------------------------------------------------------------------------------------

// Its rim and what is in it have one colour each, those of the picture there. A ring of single pixels would not go around it.
void add_pot(ShapeMaker& make) {
    constexpr double kX = 8, kY = -3.9;
    constexpr Window kRim = {6.1, 5.1, 9.9, 5.9}, kNeck = {6.1, 6.1, 8.9, 6.9}, kDark = {7.1, 2.1, 8.9, 3.9};
    constexpr Level kBelly[] = {
        {3.4, 0, 0.62}, {3.6, 0.6, 0.66}, {4.9, 2.0, 0.76}, {5.8, 3.9, 0.88}, {6.0, 5.5, 0.96}, {5.6, 7.3, 1}, {5.2, 8.0, 0.98},
    };
    constexpr Level kTop[] = {
        {5.6, 7.4, 1, kSoft, kNeck}, {5.2, 8.0, 0.98, kSoft, kNeck}, {4.4, 8.7, 0.86, kSoft, kNeck}, {3.5, 9.1, 0.66, kSharp, kNeck},
        {3.6, 9.1, 0.76, kSoft, kRim}, {4.0, 9.7, 0.90, kSoft, kRim}, {4.1, 10.5, 1, kSoft, kRim}, {3.8, 11.3, 1, kSoft, kRim}, {3.3, 11.6, 1, kSoft, kRim},
        {2.7, 11.4, 0.92, kSoft, kRim}, {2.4, 10.7, 0.70, kSharp, kRim},
        {2.4, 10.7, 0.45, kSoft, kDark}, {2.7, 9.4, 0.34, kSoft, kDark}, {0, 8.6, 0.30, kSoft, kDark},
    };
    make.turn(kBelly, Matter::kClay, kX, kY, true);
    make.fit({3.02, 5.05, 12.98, 11.98});
    make.turn(kTop, Matter::kClay, kX, kY);
    make.add_foot(kX, kY, 6.4, 5.4, true);
}

// It leans back and looks at us. Everything on it has the colour of one pixel of its picture: it is golden, and its holes are black.
void add_skull(ShapeMaker& make) {
    constexpr double kX = 8, kY = -4.2, kWide = 5.6, kDeep = 5.0, kHigh = 4.7, kMiddle = 6.8;
    constexpr Matter::Kind kBone = Matter::kBone;
    constexpr Window kGolden = {8.2, 2.2, 8.8, 2.8}, kBrown = {8.2, 1.2, 8.8, 1.8};
    constexpr Spot kWhite = {7.5, 3.5}, kDark = {5.5, 6.5};
    constexpr ShapeMaker::Ring kRings[] = {
        {3.2, 2.6, 1.4, 0, 0.70, kBone, kSoft, kBrown},      {3.7, 3.1, 1.6, 0.7, 0.90, kBone, kSoft, kBrown},
        {3.8, 3.3, 1.8, 2.4, 0.86, kBone, kSoft, kGolden},   {3.7, 3.2, 2.4, 3.1, 0.80, kBone, kSoft, kGolden},
        {4.7, 4.0, kAll, 4.2, 0.84, kBone, kSoft, kGolden},  {5.5, 4.8, kAll, 5.6, 0.92, kBone, kSoft, kGolden},
        {5.6, 5.0, kAll, 7.0, 1, kBone, kSoft, kGolden},     {5.1, 4.6, kAll, 8.8, 1, kBone, kSoft, kGolden},
        {3.9, 3.6, kAll, 10.3, 1, kBone, kSoft, kGolden},    {2.1, 1.9, kAll, 11.2, 1, kBone, kSoft, kGolden},
        {0, 0, kAll, 11.5, 1, kBone, kSoft, kGolden},
    };
    make.turn(kRings, kX, kY);
    // A round spot, so far to the right of the middle of its face and above that
    const auto spot = [&](double right, double up, double radius, double raised, const Spot& shows) {
        const double out = std::sqrt(1 - right * right - up * up);
        const ShapeMaker::Vector way = {right, out * kTowardsY - up * kTowardsZ, out * kTowardsZ + up * kTowardsY};
        const ShapeMaker::Vector at = {kX + way.x * kWide, kY + way.y * kDeep, kMiddle + way.z * kHigh};
        make.add_spike({at, {at.x + way.x * raised, at.y + way.y * raised, at.z + way.z * raised}, radius, shows, shows}, kBone, 1);
    };
    for (const double side : {-1.0, 1.0}) {
        spot(side * 0.44, -0.02, 1.75, 0.25, kDark);
        spot(side * 0.80, 0.32, 0.75, 0.2, kWhite);
    }
    spot(0, -0.44, 0.95, 0.2, kDark);
    spot(0, 0.50, 1.0, 0.2, kWhite);
    // Its teeth
    constexpr double kFront = kY + 3.3, kThin = 0.32;
    for (const double x : {6.4, 8.0, 9.6}) {
        make.draw_out({{kFront - 0.2, 2.7, kDark.row, 0.8}, {kFront - 0.3, 0.5, kDark.row, 0.7}}, {x - kThin, x + kThin, 5, 6}, kBone, 0.25, 1);
    }
    make.add_foot(kX, kY, 6, 5, true);
}

// A ball of crystal on a dark face of iron: white claws hold it at both sides, and below it are two eyes in its colour, a white nose and a pale lip. All
// but the ball have the colour of one pixel of the picture.
void add_switch(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.4, kWide = 7.3, kNarrow = 6, kLipHigh = 1.2, kHigh = 5.6;
    constexpr Matter::Kind kBone = Matter::kBone;  // iron would mirror the room, and be no longer dark
    constexpr Window kGrey = {2.2, 10.2, 2.8, 10.8}, kLip = {4.2, 14.2, 4.8, 14.8};
    constexpr Spot kWhite = {1.5, 8.5}, kNose = {7.5, 11.5}, kEye = {4.5, 12.5};
    constexpr Level kBall[] = {{4.9, 5.0, 0.62}, {5.4, 6.6, 0.80}, {5.4, 8.2, 0.92}, {4.7, 10.2, 1}, {3.4, 11.7, 1}, {1.8, 12.5, 1}, {0, 12.8, 1}};
    constexpr uint8_t kMargins[] = {6, 6, 4, 3, 3, 2, 2, 2, 3, 4};  // of the ball in the picture
    constexpr Level kFace[] = {
        {6.9, 0, 0.60, kSoft, kLip}, {kWide, 0.7, 0.85, kRounded, kLip}, {kWide - 0.2, kLipHigh, 0.95, kSharp, kLip}, {kWide - 0.2, kLipHigh, 0.18, kSoft, kGrey},
        {kNarrow, kHigh, 0.32, kRounded, kGrey}, {kNarrow - 0.4, kHigh + 0.3, 0.50, kSharp, kGrey}, {4.7, kHigh - 0.6, 0.15, kSoft, kGrey},
    };
    make.turn(kBall, Matter::kCrystal, kX, kY);
    make.fit({2, 0.3, 14, 9.4}, kMargins);
    make.turn(kFace, kBone, kX, kY);
    // A round spot on the face, so far to the right of its middle
    const auto spot = [&](double right, double high, double radius, const Spot& shows) {
        constexpr double kRaised = 0.3;
        const double out = kWide - 0.2 - (kWide - kNarrow) * (high - kLipHigh) / (kHigh - kLipHigh), down = std::sqrt(1 - right * right);
        const ShapeMaker::Vector at = {kX + right * out, kY + down * out, high};
        make.add_spike({at, {at.x + right * kRaised, at.y + down * kRaised, at.z + kRaised * 0.3}, radius, shows, shows}, kBone, 1);
    };
    for (const double side : {-1.0, 1.0}) {
        spot(side * 0.46, 3.0, 1.25, kEye);
        make.add_spike({{kX + side * 6.9, kY + 1.6, 3.4}, {kX + side * 5.9, kY + 1.2, 8.6}, 1.5, kWhite, kWhite}, kBone, 1);
    }
    spot(0, 3.6, 1.2, kNose);
    make.add_foot(kX, kY, 9, 8.4, true);
}

// Logs that lie on ashes and lean against each other in the middle. Each has the colours along one line of its picture.
void add_firewood(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.6, kThick = 1.35, kFar = 7.1, kNear = 0.5, kHigh = 5.2;
    constexpr Window kAsh = {2.2, 7.2, 2.8, 7.8}, kEarth = {1.2, 13.2, 1.8, 13.8};
    constexpr Level kHeap[] = {
        {7.6, 0, 0.6, kSoft, kEarth}, {7.0, 0.7, 0.8, kSoft, kEarth}, {6.4, 0.8, 0.8, kSharp, kEarth}, {6.4, 0.8, 0.7, kSoft, kAsh}, {3, 1.6, 0.8, kSoft, kAsh}, {0, 2, 0.8, kSoft, kAsh},
    };
    struct Log {
        double x, y;  // the way to its foot
        Spot from, to;
    };
    constexpr double kAslant = 0.7071;
    constexpr Log kLogs[] = {
        {0, -1, {7.5, 1.5}, {8.5, 1.5}}, {-kAslant, -kAslant, {2.5, 2.5}, {5.5, 3.5}}, {kAslant, -kAslant, {13.5, 2.5}, {10.5, 3.5}}, {-1, 0, {2.5, 5.5}, {5.5, 5.5}},
        {1, 0, {13.5, 5.5}, {10.5, 5.5}}, {-kAslant, kAslant, {1.5, 11.5}, {5.5, 7.5}}, {kAslant, kAslant, {14.5, 11.5}, {10.5, 7.5}}, {0, 1, {7.5, 12.5}, {7.5, 8.5}},
    };
    make.turn(kHeap, Matter::kRough, kX, kY);
    for (const Log& log : kLogs) {
        const ShapeMaker::Vector foot = {kX + log.x * kFar, kY + log.y * kFar, kThick}, out = {foot.x + log.x * 0.3, foot.y + log.y * 0.3, kThick};
        make.add_spike({foot, {kX + log.x * kNear, kY + log.y * kNear, kHigh}, kThick, log.from, log.to, kThick * 0.8}, Matter::kWood, 1);
        make.add_spike({foot, out, kThick, log.to, log.to}, Matter::kWood, 1);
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

// The blue eye on the machine that charges rods: half a ball of glass in a ring of steel
void add_eye(ShapeMaker& make) {
    constexpr double kX = 5, kY = -5.2, kBall = 4, kRing = 1.6;
    const int pieces = make.detail() + 1;
    std::vector<ShapeMaker::Ring> rings = {{4.4, 4.4, kAll, 0, 0.6, Matter::kSteel}, {4.7, 4.7, kAll, 1, 0.8, Matter::kSteel}, {kBall, kBall, kAll, kRing, 0.9, Matter::kGlass}};
    for (int i = 1; i <= pieces; i++) {
        const double angle = kPi / 2 * i / pieces, radius = i == pieces ? 0 : std::cos(angle) * kBall;
        rings.push_back({radius, radius, kAll, kRing + 4.7 * std::sin(angle), 0.9 + 0.1 * std::sin(angle), Matter::kGlass});
    }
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

// A pale slab with a dark edge and a low dome, on which a pot stands. The lowest rows of its picture are its front.
void add_plate(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.5, kWide = 7.4, kDeep = 7, kHigh = kSolidRise, kBeside = 0.6, kDark = 1.5;
    constexpr Matter::Kind kStone = Matter::kStone;
    constexpr ShapeMaker::Ring kRings[] = {
        {kWide, kDeep, 1.2, 0, 0.20, kStone, kSoft, {1.05, 1.05, 14.95, 14.95}},
        {kWide, kDeep, 1.2, kHigh - 0.6, 0.30, kStone, kSharp, {1.05, 1.05, 14.95, 14.2}},
        {kWide - 0.8, kDeep - 0.8, 1.0, kHigh, 1, kStone, kSoft, {1.3, 1.3, 14.7, 13.7}},
        {4.7, 4.7, kAll, kHigh, 0.95, kStone, kSharp, {3.3, 2.8, 12.7, 12.2}},
        {4.3, 4.3, kAll, kHigh + 0.5, 1, kStone, kSoft, {3.7, 3.2, 12.3, 11.8}},
        {3.2, 3.2, kAll, kHigh + 0.8, 1, kStone, kSoft, {4.8, 4.3, 11.2, 10.7}},
        {0, 0, kAll, kHigh + 0.9, 1, kStone, kSoft, {8, 7.5, 8, 7.5}},
    };
    make.lie();
    make.turn(kRings, kX, kY);
    // Around it, for it would lie in the shade of its own foot.
    for (const int side : {-1, 1}) {
        make.add_foot(kX + side * (kWide + kBeside), kY, kDark, kDeep + kDark, false);
        make.add_foot(kX, kY + side * (kDeep + kBeside), kWide + kDark, kDark, false);
    }
}

// The knob of a switch, which lies on such a plate and hides its dome: copper with a golden rim, on a dark red foot in a black slot. Under somebody's
// feet it goes down until hardly more than the rim is left. Each part has the colour of one pixel of its picture.
void add_knob(ShapeMaker& make, int frame) {
    constexpr double kX = 8, kY = -7.5, kWide = 4.4, kSlot = 5.3, kInSlot = 0.5;
    constexpr Matter::Kind kPolished = Matter::kClay;  // as the pots beside it: copper would mirror the dark above it
    const bool is_down = frame > 0;
    const double high = is_down ? 1.2 : 2.9;
    const Window front = {7.2, 10.2, 7.8, 10.8}, copper = {7.2, 6.2, 7.8, 6.8};
    const Window red = is_down ? Window{5.2, 4.2, 5.8, 4.8} : front, gold = is_down ? front : Window{7.2, 3.2, 7.8, 3.8};
    const Level levels[] = {
        {kSlot, 0, 0.30, kSoft, red}, {kSlot - 0.3, kInSlot, 0.15, kSharp, red}, {kWide, kInSlot, 0.10, kSharp, red},
        {kWide, kInSlot, 0.55, kSoft, red}, {kWide, high - 0.6, 1, kSharp, red},
        {kWide, high - 0.6, 1, kSoft, gold}, {kWide - 0.3, high - 0.1, 1, kSoft, gold}, {kWide - 0.9, high, 1, kSharp, gold},
        {kWide - 0.9, high, 1, kSoft, copper}, {0, high + 0.1, 1, kSoft, copper},
    };
    make.turn(levels, kPolished, kX, kY);
    make.add_foot(kX, kY, kSlot + 0.4, kSlot + 0.4, true);
}

// A square body of steel with a light plate on its top. As in its picture thin spikes run from this plate to all sides and over the edges of the body,
// two to each and one to every corner, with a dark groove around their feet. Each part has the colour of one of its pixels. What is dark takes that of
// its body: a pixel of a black line has another colour by then (outlines.h).
void add_spikes(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.6, kTop = 5.2, kPlateTop = kTop + 1.1;
    constexpr Matter::Kind kBlade = Matter::kBlade;
    constexpr Window kDark = {4.4, 4.4, 4.6, 4.6}, kSilver = {0.4, 0.4, 0.6, 0.6}, kWhite = {5.4, 5.4, 5.6, 5.6}, kFace = {7.4, 7.4, 7.6, 7.6};
    constexpr ShapeMaker::Ring kBox[] = {
        {5.6, 5.2, 0.9, 0, 0, kBlade, kSoft, kDark},
        {5.6, 5.2, 0.9, 0.7, 0.20, kBlade, kSharp, kDark},
        {5.5, 5.1, 0.8, 0.7, 0.60, kBlade, kSoft, kSilver},
        {5.5, 5.1, 0.8, kTop - 0.6, 1, kBlade, kSharp, kSilver},
    };
    constexpr ShapeMaker::Ring kBevel[] = {
        {5.5, 5.1, 0.8, kTop - 0.6, 1, kBlade, kSharp, kWhite},
        {4.6, 4.2, 0.5, kTop, 1, kBlade, kSharp, kWhite},
    };
    // Between the spikes it is dark.
    constexpr ShapeMaker::Ring kLid[] = {
        {4.6, 4.2, 0.5, kTop, 0.45, kBlade, kSharp, kDark},
        {3.6, 3.1, 0.4, kTop, 0.20, kBlade, kSharp, kDark},
        {3.0, 2.5, 0.4, kTop, 0, kBlade, kSharp, kDark},
    };
    constexpr ShapeMaker::Ring kPlate[] = {
        {3.1, 2.6, 0.4, kTop - 0.2, 0.20, kBlade, kSoft, kFace},
        {3.1, 2.6, 0.4, kPlateTop - 0.3, 0.80, kBlade, kSharp, kFace},
        {2.8, 2.3, 0.3, kPlateTop, 1, kBlade, kSharp, kWhite},
        {1.9, 1.4, 0.2, kPlateTop, 1, kBlade, kSharp, kWhite},
        {1.9, 1.4, 0.2, kPlateTop - 0.1, 0.80, kBlade, kSoft, kFace},
        {0, 0, 0.2, kPlateTop - 0.1, 1, kBlade, kSoft, kFace},
    };
    make.turn(kBox, kX, kY);
    make.turn(kBevel, kX, kY);
    make.turn(kLid, kX, kY);
    make.begin_layer();
    make.turn(kPlate, kX, kY);
    constexpr double kAside = 1.6, kFoot = kTop - 0.2, kRadius = 0.92, kPoint = 0.20, kFar = 8.4;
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

// A basin of pale stone with a square rim and a deep hollow. It stands on four feet that spread, and what is between them is dark.
void add_torch(ShapeMaker& make) {
    constexpr double kX = 8, kY = -6.9;
    constexpr Matter::Kind kPale = Matter::kMarble;
    constexpr Window kBand = {2.2, 9.1, 13.8, 10.9};  // rows of its picture below the rim
    constexpr double kUnder = 3.2;                     // its lower side above the floor
    for (const double back : {-1.0, 1.0}) {
        for (const double side : {-1.0, 1.0}) {
            const double column = side < 0 ? 1.5 : 14.5, x = kX + side * 6.6, y = kY + back * 5.2;
            const Window shows = {column - 0.4, 12.1, column + 0.4, 12.9};
            const ShapeMaker::Ring foot[] = {{1.45, 1.4, ShapeMaker::kAll, 0, 0.72, kPale, kSoft, shows},
                                             {1.45, 1.4, ShapeMaker::kAll, 0.9, 0.94, kPale, kRounded, shows},
                                             {0, 0, ShapeMaker::kAll, 1.5, 1, kPale, kSoft, shows}};
            make.turn(foot, x, y);
            make.add_spike({{x, y, 1}, {kX + side * 4.2, kY + back * 3.2, kUnder + 1.4}, 1.05, {column, 12.5}, {column - side * 1.4, 11.5}, 1.3}, kPale);
        }
    }
    constexpr ShapeMaker::Ring kBetween[] = {{5.2, 3.6, 1.6, 0, 0.14, kPale, kSoft, kBand}, {5.0, 3.6, 1.6, kUnder + 0.2, 0.26, kPale, kSoft, kBand}};
    make.turn(kBetween, kX, kY);
    make.begin_layer();
    constexpr ShapeMaker::Ring kRings[] = {
        {4.2, 3.6, 1.6, kUnder, 0.26, kPale, kSoft, kBand},
        {5.4, 4.6, 2.0, kUnder + 0.6, 0.46, kPale, kSoft, kBand},
        {6.6, 5.4, 2.4, 5.6, 0.74, kPale, kSoft, kBand},
        {6.9, 5.7, 2.5, 7.2, 0.84, kPale, kRounded, {1.6, 1.4, 14.4, 11}},
        {7.4, 6.2, 2.8, 7.7, 0.92, kPale, kSoft, {1.1, 0.4, 14.9, 10.9}},
        {7.4, 6.2, 2.8, 8.7, 1, kPale, kRounded, {1.1, 0.2, 14.9, 10.4}},
        {7.0, 5.8, 2.6, 9.1, 1, kPale, kSoft, {1.5, 0.4, 14.5, 10.1}},
        {6.5, 5.2, 2.2, 9.1, 1, kPale, kRounded, {2.0, 0.9, 14.0, 9.9}},
        {6.2, 4.9, 2.0, 8.7, 0.90, kPale, kSoft, {2.2, 1.1, 13.8, 9.7}},
        {5.6, 4.3, 1.8, 7.4, 0.70, kPale, kSharp, {3, 2, 13, 9}},
        {0, 0, 1.8, 7.2, 0.70, kPale, kSoft, {8, 5.5, 8, 5.5}},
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
// its wood in the picture, but the dark board. The words on it are as large as they are drawn there.
void add_sign(ShapeMaker& make) {
    constexpr double kX = 8, kLong = 13.8, kThick = 1, kFrame = 1, kRaised = 0.5;
    constexpr struct Paint {
        double row, open;  // a row of the picture that has one colour, and how much light gets there
    } kPale = {4.5, 0.95}, kDark = {8.5, 0.24};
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
    make.turn(kPost, kPostAt.x, kPostAt.y);
    make.turn(kEnd, kPostAt.x, kPostAt.y);
    // Down the board there are six rows of the picture. `above` is how far something is before its back.
    const auto lath = [&](double left, double right, double first, double last, double above, double thick, const Paint& paint, int layer) {
        constexpr double kUpper[] = {-4.3, 13.2}, kDown = 1.22, kForward = 0.54, kOut = 0.914, kUp = 0.406;
        const auto step = [&](double at) {
            return ShapeMaker::Step{kUpper[0] + kForward * at + kOut * above, kUpper[1] - kDown * at + kUp * above, paint.row, paint.open};
        };
        make.draw_out({step(first), step(last)}, {left, right, 4.2, 11.8}, kWood, thick, layer);
    };
    lath(2, 14, 0, 6, 0, kThick, kDark, 0);
    // What lies on it ends below the beam.
    for (const double left : {2.0, 14 - kFrame}) lath(left, left + kFrame, 0.8, 6, kThick, kRaised, kPale, 1);
    lath(2 + kFrame, 14 - kFrame, 5, 6, kThick, kRaised, kPale, 1);
    for (const double line : {1.1, 3.1}) {
        for (const double left : {4.0, 7.0, 10.0}) lath(left, left + 2, line, line + 1, kThick, 0.15, kPale, 1);
    }
    make.add_foot(kPostAt.x, kPostAt.y + 1.2, 4.6, 3, true);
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
    if (shape == ThingShape::kArcadePorch) return add_arcade_porch(place, is_fine, to);
    if (is_snow_globe(shape)) return add_snow_globe(shape, place, is_fine, to);
    if (is_still_thing(shape)) return add_still_thing(shape, place, frame, is_fine, to);
    if (is_mine_cart(shape)) return add_mine_cart(shape, place, MineCart::of(frame), is_fine, to);
    ShapeMaker make(place, detail, to);
    switch (shape) {
        default:
        case ThingShape::kNone:
        case ThingShape::kStoreSign:
        case ThingShape::kHouseDoor:
        case ThingShape::kRoller: return;
        case ThingShape::kPot: add_pot(make); break;
        case ThingShape::kSkull: add_skull(make); break;
        case ThingShape::kBlock: add_block(make); break;
        case ThingShape::kPlate: add_plate(make); break;
        case ThingShape::kKnob: add_knob(make, frame); break;
        case ThingShape::kSpikes: add_spikes(make); break;
        case ThingShape::kTorch: add_torch(make); break;
        case ThingShape::kSwitch: add_switch(make); break;
        case ThingShape::kOrb: add_orb(make); break;
        case ThingShape::kEye: add_eye(make); break;
        case ThingShape::kTent: add_tent(make); break;
        case ThingShape::kFirewood: add_firewood(make); break;
        case ThingShape::kSign: add_sign(make); break;
        case ThingShape::kKeyBlock: add_key_block(make, frame); break;
        case ThingShape::kGemRock: add_gem_rock(make, frame); break;
        case ThingShape::kPoolTable: add_pool_table(make); break;
        case ThingShape::kFairyPost: add_fairy_post(make); break;
    }
    make.finish();
}

}  // namespace beyond
