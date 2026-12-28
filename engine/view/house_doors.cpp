// The leaf in the door of a village house (village_signs.h): one shell without anything that lies in something else. Its joints, rails and heart are steps in it.
#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/house_door.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/village_signs.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

double mix(double a, double b, double part) { return a + (b - a) * part; }

// The leaf of a house door stands upright: x to the right, y down from its foot, so that what is above that is less than nothing, and z out of its boards. It is so far
// behind the line of the wall, and as high as the rim of the roof, which throws a dark shade onto its upper end.
constexpr double kBehind = 2.0, kLeafHigh = HouseDoor::kHigh, kMiddle = HouseDoor::kMiddle, kHalf = HouseDoor::kHalf, kRound = HouseDoor::kRound, kThick = 1.2;
constexpr double kRail = 1.9, kOut = 0.6, kSlope = 0.35, kSill = -2.5;  // the rails: how wide, how far they stand out, what of that slopes, and where the boards begin
constexpr double kSide = 4.7, kSideHigh = -13.3, kTip = -9.2;           // the heart: where it is widest, and its lower end

struct Station {
    double x, z;
};

// The lower edge of the upper rail there. It goes around the upper corners of the leaf.
double under_rail(const Station& at) {
    const double in = kRail - kSlope * std::max(at.z, 0.0) / kOut, round = kRound - in, over = std::max(std::fabs(at.x - kMiddle) - (kHalf - kRound), 0.0);
    return -(kLeafHigh - kRound + std::sqrt(std::max(round * round - over * over, 0.0)));
}
double over_sill(const Station& at) { return at.z < 0 ? kSill + 0.7 : kSill + kSlope * at.z / kOut; }  // one looks down into a joint as well
double heart_below(const Station& at) { return kTip + (kSideHigh - kTip) * std::fabs(at.x - kMiddle) / (kMiddle - kSide); }
double heart_above(const Station& at) {
    constexpr Dot kLine[] = {{0, -14.3}, {1, -15.4}, {2.1, -15.6}, {3, -14.7}, {kMiddle - kSide, kSideHigh}};
    const double out = std::fabs(at.x - kMiddle);
    for (int i = 1; i < 5; i++) {
        if (out <= kLine[i].x) return mix(kLine[i - 1].y, kLine[i].y, (out - kLine[i - 1].x) / (kLine[i].x - kLine[i - 1].x));
    }
    return kSideHigh;
}

// A piece of it from one line up to another. Its edges are told for the left half, and on the right one they are the other way around.
using Line = double (*)(const Station& at);
void put_piece(Modeller& leaf, const std::vector<Station>& left, bool is_right, const Paint& paint, Line low, Line high) {
    const int last = static_cast<int>(left.size()) - 1;
    leaf.mantle(last, 1, paint, [&](double across, double above) {
        const int i = static_cast<int>(std::lround(across * last));
        const Station at = left[static_cast<size_t>(is_right ? last - i : i)];
        return Vector{is_right ? 2 * kMiddle - at.x : at.x, above > 0.5 ? high(at) : low(at), at.z};
    });
}

void add_upper_rail(Modeller& leaf, const Paint& paint) {
    const int bends = HouseDoor::bends(leaf.is_fine()), last = 2 * bends + 3;
    constexpr struct { double in, z; } kRows[] = {{kRail, 0}, {kRail - kSlope, kOut}, {0, kOut}, {0, -kThick}};
    leaf.mantle(last, 3, paint, [&](double across, double above) {
        const int i = static_cast<int>(std::lround(across * last)), from_end = std::min(i, last - i);
        const auto& row = kRows[std::lround(above * 3)];
        // Its ends slope down onto the boards.
        const Dot corner = HouseDoor::shoulder(static_cast<double>(std::max(from_end - 1, 0)) / bends, row.in);
        return Vector{kMiddle + (i < last - i ? -corner.x : corner.x), -corner.y + (from_end ? 0 : kSlope), from_end ? row.z : std::min(row.z, 0.0)};
    });
}

// Four boards from the lower rail to the upper one, and a strip over the joint in the middle. The heart is sawn through all of them: one sees how thick they are where
// the light falls onto its lower edge, and behind it the light of the room.
void add_leaf_of_boards(Modeller& leaf, const Paint& heart) {
    constexpr double kJoint = 3.8, kDeep = -0.45;
    const double worn = 0.35 / leaf.space().right.x;
    const Paint brown = painted(Box::kBark, Matter::kWood, 1.05, 0.8);
    const auto flat = [&](double left, double top, double right, double bottom, double z, const Paint& paint) {
        leaf.surface(1, 1, paint, [&](double across, double below) { return Vector{mix(left, right, across), mix(top, bottom, below), z}; });
    };
    const double side = AllAround::is_on() ? kSide - kThick : kSide;  // from the side one sees farther behind the cut
    flat(side, -16, 2 * kMiddle - side, kTip, -kThick, heart);
    const bool day = heart.light == 0;
    if (day) {
        const double light = AllAround::is_on() ? 0.41 : 0.09;
        leaf.gleam({kMiddle, -11.85, -kThick + 0.05}, {3.55, 0, 0}, {0, 3.62, 0}, painted(Box::kHoney, Matter::kShade, light));
    }
    const auto tan = [](int board, int half) { return painted(Box::kDarkRope, Matter::kWood, (board == half ? 0.96 : 0.82) + 0.08 * chance(board, half, 221), 0.5, kGrownUp); };
    const auto rail = [](const Station& at) { return under_rail({at.x, at.z}) - 0.3; };  // the boards go on a little behind it
    for (const bool is_right : {false, true}) {
        put_piece(leaf, {{0.6, -kThick}, {0.6, 0}, {2.5, 0}, {kJoint - worn, 0}, {kJoint, kDeep}}, is_right, tan(0, is_right), over_sill, rail);
        put_piece(leaf, {{kJoint, kDeep}, {kJoint + worn, 0}, {kSide, 0}, {7, 0}}, is_right, tan(1, is_right), over_sill, heart_below);
        put_piece(leaf, {{kJoint, kDeep}, {kJoint + worn, 0}, {kSide, 0}, {5, 0}, {5.9, 0}, {7, 0}}, is_right, tan(1, is_right), heart_above, rail);
    }
    const std::vector<Station> strip{{7, 0}, {7.3, 0.5}, {kMiddle, 0.5}, {8.7, 0.5}, {9, 0}};
    const Paint grown = painted(Box::kBark, Matter::kWood, 1.05, 0.8, kGrownUp);
    put_piece(leaf, strip, false, grown, over_sill, heart_below);
    put_piece(leaf, strip, false, grown, heart_above, under_rail);
    std::vector<Station> edge{{kSide, 0}};
    edge.insert(edge.end(), strip.begin(), strip.end());
    edge.push_back({2 * kMiddle - kSide, 0});
    const bool bevel = day && AllAround::is_on();
    if (bevel) {
        // A little of the sawn wood shows even at eye level. The upper lobes are in the shade of the rail.
        const std::vector<Station> head{{kSide, 0}, {5, 0}, {5.9, 0}, {7, 0}, {7.3, 0.5}, {kMiddle, 0.5}};
        for (const bool east : {false, true}) {
            leaf.surface(5, 1, painted(Box::kBark, Matter::kWood, 0.58), [&](double across, double below) {
                const Station& at = head[static_cast<size_t>(std::lround(5 * (east ? 1 - across : across)))];
                const double x = kMiddle + (east ? -1 : 1) * (at.x - kMiddle);
                return Vector{mix(x, kMiddle, 0.09 * below), heart_above(at) + 0.27 * below, mix(at.z, -kThick, below)};
            });
        }
    }
    leaf.mantle(static_cast<int>(edge.size()) - 1, 1, painted(Box::kCream, Matter::kWood, 0.95, 0.7), [&](double across, double above) {
        const Station& at = edge[static_cast<size_t>(std::lround(across * static_cast<double>(edge.size() - 1)))];
        const double in = bevel ? above : 0;
        return Vector{mix(at.x, kMiddle, 0.09 * in), heart_below(at) - 0.45 * in, above > 0.5 ? -kThick : at.z};
    });
    add_upper_rail(leaf, brown);
    leaf.mantle(3, 2, brown, [&](double across, double above) {
        const int column = static_cast<int>(std::lround(across * 3)), row = static_cast<int>(std::lround(above * 2));
        const double y[] = {-0.35, kSill + kSlope, kSill};
        return Vector{column < 2 ? 0.6 : 2 * kMiddle - 0.6, y[row], column == 0 || column == 3 ? -kThick : row == 2 ? 0 : kOut};
    });
    leaf.block({10.6, -8.6, 0}, {14, -3.4, 0.9}, 0.3, painted(Box::kSoot, Matter::kIron, 1, 0.8));
    leaf.block({11.3, -6.7, 0.9}, {13.3, -5.5, 1.8}, 0.3, painted(Box::kGold, Matter::kGold));
}

}  // namespace

// Of upright boards with a heart in them. That of the jeweller is golden (houses.h).
void add_house_door(Modeller& to, int frame, bool lit, double size) {
    if (frame < 0 || frame >= kHouseDoors) return;
    // Enlarge the whole drawing about the centre of its foot. Depth stays put, as does the size of the grain (Modeller::grow_grid).
    Modeller leaf = AllAround::is_on() ? to.set({kMiddle * (1 - size), -3.1, frame == 1 ? HouseDoor::kGoldFoot * size : 0}, {size, 0, 0}, {0, 0, -size}, {0, 1, 0})
                                       : to.upright({0, -kBehind, 0});
    // By day the deep cut lets much less light through than a pane. At dusk the lamp shines through both.
    const Paint lamp = painted(Box::kDimGlow, Matter::kFire);
    Paint heart = painted(Box::kSootyStone, Matter::kFire, 0);
    if (lit) heart = AllAround::is_on() ? of_window(lamp, 0) : lamp;  // a pane's full light would spill onto the roof from above
    if (frame == 1) add_golden_leaf(leaf, heart);
    else add_leaf_of_boards(leaf, heart);
}

}  // namespace beyond
