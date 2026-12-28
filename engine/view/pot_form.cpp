#include "view/pot_form.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

double mix(double from, double to, double part) { return from + (to - from) * part; }
double softly(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// The way to a knot, its distance from the axis, its height, and how much light from above gets there. The first ones are its foot and its ball, then come its neck,
// the ring of its lip and its inner side.
struct Knot {
    double way, wide, high, light;
};
constexpr Knot kKnots[] = {
    {0, 3.50, 0, 0.50},         {1.14, 4.46, 0.61, 0.62},  {2.34, 5.30, 1.46, 0.74},  {3.52, 5.85, 2.50, 0.86},  {4.50, 6.00, 3.46, 0.94},  {5.47, 5.87, 4.42, 0.98},
    {6.56, 5.44, 5.41, 1},      {7.61, 4.79, 6.24, 1},     {8.53, 4.09, 6.84, 0.93},  {9.40, 3.42, 7.38, 0.66},  {9.95, 3.15, 7.86, 0.50},  {10.68, 3.82, 8.15, 0.58},
    {11.31, 4.34, 8.50, 0.80},  {11.92, 4.55, 9.07, 0.96}, {12.53, 4.34, 9.64, 1},    {13.16, 3.82, 9.99, 1},    {13.81, 3.17, 10.04, 1},   {14.50, 2.54, 9.77, 0.97},
    {15.12, 2.22, 9.24, 0.74},  {15.92, 2.28, 8.45, 0.55}, {16.69, 2.42, 7.70, 0.44}, {17.62, 3.05, 7.02, 0.34}, {18.99, 4.15, 6.20, 0.28}, {20.50, 4.98, 4.95, 0.24},
    {21.97, 5.20, 3.50, 0.21},  {23.34, 4.80, 2.20, 0.18}, {24.83, 3.70, 1.20, 0.15}, {26.18, 2.40, 0.86, 0.13}, {28.59, 0, 0.75, 0.12},
};

// Through all knots, without a corner: what it is there, and how much more it gets with each pixel
struct Curve {
    double is, grows;
};
Curve curve(const Knot (&around)[4], double Knot::*what, double part) {
    const double long_ = around[2].way - around[1].way;
    const double begins = (around[2].*what - around[0].*what) / (around[2].way - around[0].way) * long_, ends = (around[3].*what - around[1].*what) / (around[3].way - around[1].way) * long_;
    const double square = part * part, cube = square * part, from = around[1].*what, to = around[2].*what;
    return {from * (2 * cube - 3 * square + 1) + begins * (cube - 2 * square + part) + to * (3 * square - 2 * cube) + ends * (cube - square),
            ((to - from) * 6 * (part - square) + begins * (3 * square - 4 * part + 1) + ends * (3 * square - 2 * part)) / long_};
}

struct Place {
    Curve wide, high;
    double light;
};
Place place_on(double way) {
    constexpr int kLast = static_cast<int>(std::size(kKnots)) - 1;
    way = std::clamp(way, 0.0, kKnots[kLast].way);
    int from = 0;
    while (from + 2 <= kLast && kKnots[from + 1].way < way) from++;
    // It goes on past both ends as it comes there.
    const auto knot = [](int number) {
        if (number >= 0 && number <= kLast) return kKnots[number];
        const Knot &end = kKnots[number < 0 ? 0 : kLast], &next = kKnots[number < 0 ? 1 : kLast - 1];
        return Knot{2 * end.way - next.way, 2 * end.wide - next.wide, 2 * end.high - next.high, end.light};
    };
    const Knot around[4] = {knot(from - 1), knot(from), knot(from + 1), knot(from + 2)};
    const double part = (way - around[1].way) / (around[2].way - around[1].way);
    return {curve(around, &Knot::wide, part), curve(around, &Knot::high, part), mix(around[1].light, around[2].light, part)};
}

// Whether this one is among the first `count` of its floor's kinds, when they stand in an order of their own for each question.
bool is_among(int floor, int kind, int which, int count) {
    int before = 0;
    const double own = chance(floor, kind, which);
    for (int other = 0; other < PotKind::kKinds; other++) before += other != kind && chance(floor, other, which) < own;
    return before < count;
}

// How far it is from one angle to another around the pot, from -0.5 to 0.5
double apart(double angle, double from) {
    const double way = angle - from;
    return way - std::floor(way + 0.5);
}

}  // namespace

PotLine::Spot PotLine::at(double way) {
    const Place here = place_on(way);
    const double all = std::max(std::hypot(here.wide.grows, here.high.grows), 1e-9);
    return {std::max(here.wide.is, 0.0), here.high.is, here.high.grows / all, -here.wide.grows / all, here.light};
}

double PotLine::inside_of(double way) {
    // Foot, widest place and neck lie right behind each other, and so does everything between them.
    constexpr double kPairs[][2] = {{0, kAll}, {1.14, 25.6}, {2.34, 24.3}, {3.52, 23.0}, {4.50, 22.0}, {5.47, 21.0}, {6.56, 19.8}, {7.61, 18.7}, {8.53, 17.8}, {9.40, 17.0}, {9.95, 16.5}, {11.31, 15.9}, {11.92, 15.3}, {12.53, 14.9}, {kTop, kTop}};
    size_t next = 1;
    while (next + 1 < std::size(kPairs) && kPairs[next][0] < way) next++;
    const double part = std::clamp((way - kPairs[next - 1][0]) / (kPairs[next][0] - kPairs[next - 1][0]), 0.0, 1.0);
    return mix(kPairs[next - 1][1], kPairs[next][1], part);
}

PotKind PotKind::of(int floor, int kind) {
    enum { kCarving = 700, kChip, kChipDeep, kCrack, kCrackAt, kBald, kBaldAt, kCloud, kCloudAt, kEdge, kTongues, kChipAt };
    constexpr int kPrison = 3, kChips = 2, kChipsThere = 4, kCracks = 2, kBalds = 3, kClouds = 1, kWaves = 4, kWithRings = 6;
    const auto own = [&](int which) { return chance(floor, kind, which); };
    PotKind made;
    made.carving = is_among(floor, kind, kCarving, kWithRings) ? PotKind::kRings : is_among(floor, kind, kCarving, kWithRings + kWaves) ? kWave : kTwoLines;
    if (is_among(floor, kind, kChip, floor == kPrison ? kChipsThere : kChips)) {
        // Where two sides meet, and the coarse shape has a corner there as well
        made.chip = std::floor(own(kChipAt) * PotForm::kSides / 2) * 2 / PotForm::kSides;
        made.chip_deep = mix(0.40, 0.65, own(kChipDeep));
    }
    if (is_among(floor, kind, kCrack, kCracks)) made.crack = own(kCrackAt);
    if (is_among(floor, kind, kBald, kBalds)) made.bald = own(kBaldAt);
    if (is_among(floor, kind, kCloud, kClouds)) made.cloud = own(kCloudAt);
    made.edge = mix(-0.35, 0.30, own(kEdge));
    made.tongues = 7 + std::min(static_cast<int>(own(kTongues) * 4), 3);
    return made;
}

namespace {

constexpr double kTile = 16;
constexpr int kMostRows = 4096;
int tile_of(double place) { return static_cast<int>(std::floor(place / kTile)); }

}  // namespace

int PotForm::name_of(double x, double y) { return 1 + (tile_of(x) & (kMostRows - 1)) * kMostRows + (tile_of(y) & (kMostRows - 1)); }

PotForm PotForm::of(int floor, double x, double y) {
    enum { kFirst = 720, kTurned, kWide, kHigh, kBelly, kRises, kRisesTo, kOval, kOvalAt };
    constexpr double kMostWider = 0.04, kMostHigher = 0.05, kMostRise = 0.035, kMostBelly = 0.30, kMostOval = 0.012;
    const auto own = [&](int which) { return chance(tile_of(x) * 256 + tile_of(y), floor, which); };
    PotForm form;
    form.floor = floor;
    form.name = name_of(x, y);
    // Two that stand near each other never show the same picture.
    const int first = static_cast<int>(chance(floor, 0, kFirst) * PotKind::kKinds);
    form.number = ((first + tile_of(x) * 5 + tile_of(y) * 3) % PotKind::kKinds + PotKind::kKinds) % PotKind::kKinds;
    form.kind = PotKind::of(floor, form.number);
    form.turned = std::min(static_cast<int>(own(kTurned) * kSides), kSides - 1);
    form.wide = 1 + kMostWider * (2 * own(kWide) - 1);
    form.high = 1 + kMostHigher * (2 * own(kHigh) - 1);
    form.belly = kMostBelly * (2 * own(kBelly) - 1);
    const double rises = kMostRise * own(kRises), to = 2 * kPi * own(kRisesTo);
    form.rises_x = rises * std::sin(to);
    form.rises_y = rises * std::cos(to);
    form.oval = kMostOval * own(kOval);
    form.oval_at = own(kOvalAt);
    return form;
}

PotForm::Spot PotForm::at(double angle, double way) const {
    const PotLine::Spot spot = PotLine::at(way);
    double wide_ = spot.wide * wide * (1 + oval * std::cos(4 * kPi * (angle - oval_at))), high_ = spot.high;
    if (high_ < 9.2) high_ += belly * std::sin(kPi * std::clamp(high_ / 9.2, 0.0, 1.0));
    double light = spot.light;
    // Where something has broken out of the edge of its lip, that goes down and in.
    if (kind.chip >= 0 && way > PotLine::kNeck && way < PotLine::kTop) {
        const double gone = (1 - softly(std::fabs(apart(angle, kind.chip)) / PotKind::kChipHalf)) * softly((spot.high - 10.1) / 0.6);
        high_ -= kind.chip_deep * gone;
        wide_ -= 0.35 * gone;
        light = mix(light, std::min(light, 0.88), gone);
    }
    const double to = 2 * kPi * (angle + static_cast<double>(turned) / kSides), across = std::sin(to), down = std::cos(to);
    Spot made;
    made.at = {across * wide_, down * wide_, high_ * high};
    // Its lip leans, and the more of that something has the higher it lies.
    made.at.z += (rises_x * made.at.x + rises_y * made.at.y) * softly((spot.high - 6.5) / 3.5);
    made.faces = unit({across * spot.out, down * spot.out, spot.up});
    made.light = light;
    return made;
}

}  // namespace beyond
