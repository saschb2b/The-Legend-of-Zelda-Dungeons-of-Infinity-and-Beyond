#include "view/thing_shapes.h"

#include <algorithm>
#include <cmath>

#include "view/built_shapes.h"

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
        {5.6, 7.4, 1, kSoft, kNeck}, {5.2, 8.0, 0.98, kSoft, kNeck}, {4.5, 8.8, 0.92, kSoft, kNeck}, {3.5, 9.5, 0.76, kSoft, kNeck}, {3.3, 10.1, 0.74, kSharp, kNeck},
        {3.3, 10.1, 0.74, kSoft, kRim}, {3.6, 10.6, 0.92, kSoft, kRim}, {3.8, 11.1, 1, kSoft, kRim}, {3.5, 11.5, 1, kSoft, kRim},
        {3.0, 11.5, 1, kSoft, kRim}, {2.7, 11.0, 0.70, kSharp, kRim},
        {2.7, 11.0, 0.62, kSoft, kNeck}, {2.6, 10.2, 0.40, kSoft, kDark}, {2.9, 9.0, 0.30, kSoft, kDark}, {0, 8.4, 0.30, kSoft, kDark},
    };
    make.turn(kBelly, Matter::kClay, kX, kY, true);
    make.fit({3.02, 5.05, 12.98, 11.98});
    make.turn(kTop, Matter::kClay, kX, kY);
    make.add_foot(kX, kY, 6.4, 5.4, true);
}

void add_skull(ShapeMaker& make) {
    constexpr double kX = 8, kY = -3.4;
    constexpr ShapeMaker::Ring kRings[] = {
        {2.9, 2.5, kAll, 0, 0.62, Matter::kBone},     {3.2, 2.8, kAll, 1.2, 0.70, Matter::kBone},   {3.3, 2.9, kAll, 3.0, 0.70, Matter::kBone},
        {4.6, 4.0, kAll, 4.0, 0.78, Matter::kBone},   {5.7, 4.9, kAll, 5.3, 0.90, Matter::kBone},   {5.9, 5.1, kAll, 6.8, 1, Matter::kBone},
        {5.5, 4.9, kAll, 8.5, 1, Matter::kBone},      {4.4, 4.0, kAll, 10.0, 1, Matter::kBone},     {2.6, 2.4, kAll, 11.0, 1, Matter::kBone},
        {0, 0, kAll, 11.4, 1, Matter::kBone},
    };
    constexpr uint8_t kMargins[] = {6, 6, 5, 3, 3, 3, 3, 3, 3, 5, 5, 5, 5};
    make.turn(kRings, kX, kY);
    make.fit({3, 1, 13, 11.98}, kMargins);
    make.add_foot(kX, kY, 6, 5, true);
}

// A half ball of crystal in a bowl of iron.
void add_switch(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.4;
    constexpr Level kBowl[] = {{7.0, 0, 0.62}, {7.4, 0.9, 0.72, kRounded}, {7.2, 1.6, 0.86}, {6.7, 3.0, 1, kRounded}, {6.1, 3.5, 1}};
    constexpr Level kSeat[] = {{6.1, 3.5, 1, kSoft, {7.1, 10.1, 8.9, 10.9}}, {5.0, 3.1, 0.4, kSoft, {7.1, 10.1, 8.9, 10.9}}};
    constexpr Level kBall[] = {{5.2, 3.0, 0.62}, {5.6, 4.8, 0.80}, {5.5, 6.6, 0.92}, {4.8, 8.6, 1}, {3.4, 10.2, 1}, {1.8, 11.0, 1}, {0, 11.3, 1}};
    constexpr uint8_t kMargins[] = {6, 4, 3, 3, 2, 2, 2, 1, 0, 0, 1, 1, 1, 2, 3, 4};
    make.turn(kBowl, Matter::kIron, kX, kY, true);
    make.turn(kBall, Matter::kCrystal, kX, kY);
    make.fit({0.5, 1, 15.5, 15}, kMargins);
    make.turn(kSeat, Matter::kIron, kX, kY);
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

// --- What a mason cuts and a smith forges ----------------------------------------------------------------------------

void add_block(ShapeMaker& make) {
    constexpr double kX = 8, kY = -6.6, kWide = 7.8, kDeep = 6.4;
    constexpr Matter::Kind kStone = Matter::kStone;
    constexpr ShapeMaker::Ring kRings[] = {
        {kWide, kDeep, 0.9, 0, 0.62, kStone, kSoft, {1.05, 1.05, 14.95, 14.95}},
        {kWide, kDeep, 0.9, 5.2, 0.90, kStone, kRounded, {1.05, 1.05, 14.95, 13.6}},
        {kWide - 0.35, kDeep - 0.35, 0.9, 5.8, 1, kStone, kSoft, {1.3, 1.3, 14.7, 13.3}},
        {5.1, 3.9, 0.6, 8.6, 1, kStone, kRounded, {3.95, 2.95, 12.05, 11.05}},
        {4.6, 3.4, 0.5, 8.9, 1, kStone, kSoft, {4.3, 3.3, 11.7, 10.7}},
        {0, 0, 0.5, 8.9, 1, kStone, kSoft, {8, 7, 8, 7}},
    };
    make.turn(kRings, kX, kY);
    make.add_foot(kX, kY, kWide + 2, kDeep + 2, false);
}

// A slab with a low dome, on which a pot stands. The lowest rows of its picture are its front.
void add_plate(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.5, kWide = 7.4, kDeep = 7, kHigh = kSolidRise, kBeside = 0.6, kDark = 1.5;
    constexpr Matter::Kind kStone = Matter::kStone;
    constexpr ShapeMaker::Ring kRings[] = {
        {kWide, kDeep, 1.2, 0, 0.50, kStone, kSoft, {1.05, 1.05, 14.95, 14.95}},
        {kWide, kDeep, 1.2, kHigh - 0.5, 0.66, kStone, kRounded, {1.05, 1.05, 14.95, 14.2}},
        {kWide - 0.5, kDeep - 0.5, 1.2, kHigh, 0.72, kStone, kSoft, {1.1, 1.05, 14.9, 13.9}},
        {4.7, 4.7, kAll, kHigh, 0.68, kStone, kSharp, {3.3, 2.8, 12.7, 12.2}},
        {4.3, 4.3, kAll, kHigh + 0.5, 0.72, kStone, kSoft, {3.7, 3.2, 12.3, 11.8}},
        {3.2, 3.2, kAll, kHigh + 0.8, 0.72, kStone, kSoft, {4.8, 4.3, 11.2, 10.7}},
        {0, 0, kAll, kHigh + 0.9, 0.72, kStone, kSoft, {8, 7.5, 8, 7.5}},
    };
    make.lie();
    make.turn(kRings, kX, kY);
    // Around it, for it would lie in the shade of its own foot.
    for (const int side : {-1, 1}) {
        make.add_foot(kX + side * (kWide + kBeside), kY, kDark, kDeep + kDark, false);
        make.add_foot(kX, kY + side * (kDeep + kBeside), kWide + kDark, kDark, false);
    }
}

void add_spikes(ShapeMaker& make) {
    constexpr double kX = 8, kY = -7.6, kHigh = 3.6, kTip = 7.8;
    constexpr Matter::Kind kSteel = Matter::kSteel;
    constexpr ShapeMaker::Ring kRings[] = {
        {5.4, 5.4, 1.2, 0, 0.55, kSteel, kSoft, {3, 3, 13, 13}},
        {5.6, 5.6, 1.2, 4.4, 0.85, kSteel, kRounded, {3, 3, 13, 12}},
        {5.2, 5.2, 1.2, 5.0, 1, kSteel, kSoft, {3.6, 3.6, 12.4, 11.4}},
        {3.4, 3.0, 0.5, 7.0, 1, kSteel, kRounded, {5.05, 5.05, 10.95, 9.95}},
        {3.0, 2.6, 0.4, 7.3, 1, kSteel, kSoft, {5.6, 5.6, 10.4, 9.4}},
        {0, 0, 0.4, 7.3, 1, kSteel, kSoft, {8, 7.5, 8, 7.5}},
    };
    make.turn(kRings, kX, kY);
    // Two on each side and one at each corner. Each has the white line that the picture draws there.
    constexpr double kRadius = 1.15, kFoot = 5.2, kInCorner = 4.6;
    for (const double side : {-1.0, 1.0}) {
        const double near = 8 + side * 4.6, far = 8 + side * 7.4, row = 7.5 + side * 4.1, last = 7.5 + side * 6.9;
        for (const double other : {-1.0, 1.0}) {
            const double beside = other * 1.5, column = 8 + beside, across = 8 + other * 4.6, end = 8 + other * 7.4;
            const auto add = [&](double x, double y, double to_x, double to_y, const Spot& from, const Spot& to) {
                make.add_spike({{kX + x, kY + y, kHigh}, {kX + to_x, kY + to_y, kHigh}, kRadius, from, to}, kSteel);
            };
            add(side * kFoot, beside, side * kTip, beside, {near, 7 + beside}, {far, 7 + beside});
            add(beside, side * kFoot, beside, side * kTip, {column, near}, {column, far});
            add(other * kInCorner, side * kInCorner, other * kTip, side * kTip, {across, row}, {end, last});
        }
    }
    make.add_foot(kX, kY, 8, 8, true);
}

void add_torch(ShapeMaker& make) {
    constexpr double kX = 8, kY = -6.9;
    constexpr Matter::Kind kIron = Matter::kIron;
    constexpr Window kPlain = {2.2, 11.1, 13.8, 11.9};  // a row of its picture without holes
    constexpr ShapeMaker::Ring kRings[] = {
        {7.6, 6.2, 1.8, 0, 0.62, kIron, kSoft, kPlain},
        {7.6, 6.2, 1.8, 0.9, 0.80, kIron, kRounded, kPlain},
        {7.1, 5.7, 1.8, 1.4, 0.95, kIron, kSharp, kPlain},
        {5.9, 4.7, 2.0, 1.9, 0.60, kIron, kSoft, kPlain},
        {5.4, 4.4, 2.0, 5.0, 0.46, kIron, kSoft, kPlain},
        {7.0, 5.8, 2.6, 7.0, 0.84, kIron, kRounded, {1.6, 1.4, 14.4, 11}},
        {7.4, 6.2, 2.8, 7.6, 0.92, kIron, kSoft, {1.1, 0.4, 14.9, 10.9}},
        {7.4, 6.2, 2.8, 8.7, 1, kIron, kRounded, {1.1, 0.2, 14.9, 10.4}},
        {7.0, 5.8, 2.6, 9.1, 1, kIron, kSoft, {1.5, 0.4, 14.5, 10.1}},
        {6.5, 5.2, 2.2, 9.1, 1, kIron, kRounded, {2.0, 0.9, 14.0, 9.9}},
        {6.2, 4.9, 2.0, 8.7, 0.90, kIron, kSoft, {2.2, 1.1, 13.8, 9.7}},
        {5.6, 4.3, 1.8, 7.4, 0.70, kIron, kSharp, {3, 2, 13, 9}},
        {0, 0, 1.8, 7.2, 0.70, kIron, kSoft, {8, 5.5, 8, 5.5}},
    };
    make.turn(kRings, kX, kY);
    make.add_foot(kX, kY, 10, 8.4, false);
}

}  // namespace

// Everything on it has the colour of one pixel of its picture.
void add_roller(double wide, double deep, double turned, int frame, const SolidPlace& place, int detail, ShapeFaces& to) {
    constexpr double kKnob = 3.5, kAxle = 1.3, kBar = 5.3, kBand = 5.7, kEnd = 8, kApart = 8, kTip = 7.7;
    constexpr Matter::Kind kSteel = Matter::kSteel;
    const bool across = wide >= deep;
    const double length = std::max(wide, deep), last = length - kEnd;
    const auto one = [&](double along, double aside) {
        const Spot at = across ? Spot{along, aside} : Spot{aside, along};
        return Window{at.column - 0.2, at.row - 0.2, at.column + 0.2, at.row + 0.2};
    };
    const Window gold = one(9, 5.5), steel = one(6.5, 5.5), dark = one(3.5, 0.5);
    const double spike = across == (frame == 0) ? 7.5 : 4.5;  // where its picture has one, blue and with a white tip
    const Window foot = one(10.5, spike), end = one(11.5, spike);
    const Level levels[] = {
        {0, 0.3, 1, kSoft, gold}, {kKnob - 0.7, 0.3, 1, kSoft, gold}, {kKnob, 1, 1, kSoft, gold}, {kKnob, 4.2, 1, kSoft, gold}, {kKnob - 0.7, 5, 1, kSharp, gold},
        {kAxle, 5, 1, kSoft, steel}, {kAxle, kEnd, 1, kSharp, steel}, {kBand - 0.4, kEnd, 1, kSoft, dark}, {kBand, kEnd + 0.4, 1, kSoft, dark},
        {kBand, kEnd + 1.2, 1, kSharp, dark}, {kBar, kEnd + 1.2, 1, kSoft, gold}, {kBar, last - 1.2, 1, kSharp, gold}, {kBand, last - 1.2, 1, kSoft, dark},
        {kBand, last - 0.4, 1, kSoft, dark}, {kBand - 0.4, last, 1, kSharp, dark}, {kAxle, last, 1, kSoft, steel}, {kAxle, length - 5, 1, kSharp, steel},
        {kKnob - 0.7, length - 5, 1, kSoft, gold}, {kKnob, length - 4.2, 1, kSoft, gold}, {kKnob, length - 1, 1, kSoft, gold}, {kKnob - 0.7, length - 0.3, 1, kSoft, gold},
        {0, length - 0.3, 1, kSoft, gold},
    };
    ShapeMaker make(place, detail, to);
    make.turn(levels, kSteel, 0, 0);
    const int spikes = static_cast<int>((last - kEnd) / kApart);
    const double first = kEnd + (last - kEnd - (spikes - 1) * kApart) / 2;
    for (int i = 0; i < 4 * spikes; i++) {
        const double angle = kPi / 2 * (i % 4 + turned), x = std::cos(angle), y = std::sin(angle), z = first + i / 4 * kApart;
        const double up = across ? y : x, facing = up * kTowardsZ + (across ? x * kTowardsY : 0);
        const double tip = up < 0 ? std::min(kTip, kBand / -up) : kTip;  // not into the floor
        make.add_spike({{x * (kBar - 0.4), y * (kBar - 0.4), z}, {x * tip, y * tip, z}, 1.4, {foot.left, foot.top}, {end.left, end.top}},
                       kSteel, facing > 0 ? 1 : -1);
    }
    make.lay_down(across, across ? ShapeMaker::Vector{0, -kBand, kBand} : ShapeMaker::Vector{kBand, -length, kBand});
    make.add_foot(across ? length / 2 : kBand, across ? -kBand : -length / 2, across ? length / 2 + 1 : kBand, across ? kBand : length / 2 + 1, false);
    make.finish();
}

void add_shape(ThingShape shape, const SolidPlace& place, int detail, ShapeFaces& to) {
    ShapeMaker make(place, detail, to);
    switch (shape) {
        case ThingShape::kNone:
        case ThingShape::kStoreSign:
        case ThingShape::kHouseDoor:
        case ThingShape::kRoller: return;
        case ThingShape::kPot: add_pot(make); break;
        case ThingShape::kSkull: add_skull(make); break;
        case ThingShape::kBlock: add_block(make); break;
        case ThingShape::kPlate: add_plate(make); break;
        case ThingShape::kSpikes: add_spikes(make); break;
        case ThingShape::kTorch: add_torch(make); break;
        case ThingShape::kSwitch: add_switch(make); break;
        case ThingShape::kOrb: add_orb(make); break;
        case ThingShape::kCartAlong: add_cart_along(make, false); break;
        case ThingShape::kCartAlongShaken: add_cart_along(make, true); break;
        case ThingShape::kCartAcross: add_cart_across(make, false); break;
        case ThingShape::kCartAcrossShaken: add_cart_across(make, true); break;
        case ThingShape::kTent: add_tent(make); break;
        case ThingShape::kFirewood: add_firewood(make); break;
        case ThingShape::kCabinet: add_video_cabinet(make); break;
        case ThingShape::kPokerCabinet: add_poker_cabinet(make); break;
        case ThingShape::kClawMachine: add_claw_machine(make); break;
        case ThingShape::kPopMachine: add_pop_machine(make); break;
        case ThingShape::kPoolTable: add_pool_table(make); break;
    }
    make.finish();
}

}  // namespace beyond
