#include "view/lake_life.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace beyond {

namespace {

using Run = UpperStorey::Run;
constexpr float kBends = 1.6f;  // waves along the spine in one crossing

// All walls of one side together
struct Reach {
    double from = std::numeric_limits<double>::infinity(), to = -std::numeric_limits<double>::infinity();
    double length() const { return std::max(to - from, 0.0); }
};
Reach reach_of(const UpperStorey& storey, WallFrame::Side side) {
    Reach reach;
    for (const Run& run : storey.runs) {
        if (run.side == side) reach.from = std::min(reach.from, run.from), reach.to = std::max(reach.to, run.to);
    }
    return reach;
}

// In a hall as long as two pictures one sees it go along behind the panes from end to end. Its shadow keeps pace below.
bool is_long(const UpperStorey& storey) { return reach_of(storey, WallFrame::kNorth).length() > 320; }

// Where it goes along: at one side and the next time at the other, if there is enough of a wall
WallFrame::Side side_of(const UpperStorey& storey, int times) {
    constexpr double kEnough = 120;
    if (is_long(storey)) return WallFrame::kNorth;
    const WallFrame::Side side = times % 2 ? WallFrame::kEast : WallFrame::kWest;
    return reach_of(storey, side).length() > kEnough ? side : WallFrame::kNorth;
}

}  // namespace

LakeLife::Behind LakeLife::behind(const UpperStorey& storey, int times, double age) {
    Behind behind;
    behind.side = side_of(storey, times);
    const int lasts = is_long(storey) ? kLasts : kPasses;
    if (age < 0 || age >= lasts) return behind;
    const Reach reach = reach_of(storey, behind.side);
    if (reach.length() <= 0) return behind;
    // To the north at a side, from where one sees more of it, and in the north each time the other way
    const double part = age / lasts, way = behind.side == WallFrame::kNorth && times % 2 == 0 ? 1 : -1, all = reach.length() + kLong;
    behind.along = (reach.from + reach.to) / 2 + way * all * (part - 0.5);
    behind.way = static_cast<float>(way);
    behind.bend = static_cast<float>(part) * kBends;
    return behind;
}

// A bed of weed in patches along the wall. Also in the shader of the lake and the light of a row.
float LakeLife::clear(double along) { return 0.675f + 0.325f * static_cast<float>(std::sin(std::fabs(along) * 0.072 + 0.35)); }

float LakeLife::daylight(const Behind& fish, WallFrame::Side side, double along) {
    if (fish.way == 0 || fish.side != side) return 1;
    constexpr double kTrail = 16, kSoft = 24;
    const double away = std::fabs(along - fish.along + kTrail * static_cast<double>(fish.way));
    const float part = static_cast<float>(std::clamp((away - kLong / 2 + kSoft) / kSoft, 0.0, 1.0));
    return part * part * (3 - 2 * part);
}

LakeLife::Over LakeLife::over(const UpperStorey& storey, int times, double age) {
    Over over;
    const bool hall = is_long(storey);
    const int begins = hall ? 0 : kPasses + kTurns;
    if (storey.runs.empty() || age < begins || age >= kLasts) return over;
    const Reach north = reach_of(storey, WallFrame::kNorth), west = reach_of(storey, WallFrame::kWest), east = reach_of(storey, WallFrame::kEast);
    if (north.length() <= 0) return over;
    const double low = std::min({storey.runs.front().at, west.from, east.from}), high = std::max({west.to, east.to, low + 1});
    // The side walls go on behind the south wall. The shadow belongs over the walk before it.
    const double middle = (low + high) / 2 - (hall ? std::min(UpperStorey::kFades, (high - low) / 4) : 0);
    // In a long hall the light falls from the north across the carpet. In a short room it turns over the glass roof.
    const bool from_west = times % 2 == 0;
    const double beyond = hall ? kLong / 2 : kBeyond, left = north.from - beyond, right = north.to + beyond;
    const double falls = hall ? 0 : 0.14 * (high - low) * (times % 3 - 1);
    over.steps = kLasts - begins;
    over.from_x = from_west ? left : right, over.to_x = from_west ? right : left;
    over.from_y = middle - falls, over.to_y = middle + falls;
    over.part = static_cast<float>((age - begins) / over.steps);
    return over;
}

bool LakeLife::goes(const UpperStorey&, int, int age, Lamp&) { return age < kLasts; }

void LakeLife::shadow(const UpperStorey& storey, int times, int age, PassingShade& shade) {
    const Over now = over(storey, times, age);
    if (now.part < 0) return;
    shade.strength = 1;
    shade.swim(now.from_x, now.from_y, now.to_x, now.to_y, now.part, now.steps);
    if (now.steps == kLasts) {
        shade.bend *= kBends;
        shade.bends *= kBends;
    }
}

}  // namespace beyond
