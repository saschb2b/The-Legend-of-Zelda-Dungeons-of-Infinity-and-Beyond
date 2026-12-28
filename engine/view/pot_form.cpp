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
// the bead of its lip and its inner side.
struct Knot {
    double way, wide, high, light;
};
constexpr Knot kKnots[] = {
    {0, 3.40, 0, 0.56},        {0.39, 3.62, 0.28, 0.60},  {0.76, 3.58, 0.65, 0.63},   {1.96, 4.30, 1.55, 0.71},  {3.84, 5.35, 3.10, 0.82},  {5.63, 5.92, 4.80, 0.92},
    {6.83, 5.98, 6.00, 0.97},  {8.08, 5.62, 7.20, 1},     {9.41, 4.80, 8.25, 0.97},   {10.54, 3.85, 8.85, 0.80}, {11.15, 3.35, 9.20, 0.56}, {11.55, 3.50, 9.55, 0.58},
    {12.23, 3.95, 9.95, 0.76}, {12.92, 4.10, 10.60, 0.96}, {13.62, 3.85, 11.25, 1},   {14.36, 3.25, 11.60, 1},   {15.06, 2.65, 11.35, 0.97}, {15.74, 2.35, 10.75, 0.72},
    {16.39, 2.40, 10.10, 0.52}, {17.31, 2.58, 9.20, 0.42}, {19.06, 3.90, 8.00, 0.32}, {21.11, 5.05, 6.30, 0.26}, {22.41, 5.12, 5.00, 0.22}, {24.31, 4.52, 3.20, 0.18},
    {26.86, 2.80, 1.30, 0.14}, {29.70, 0, 0.90, 0.12},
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
    constexpr double kPairs[][2] = {{0, kAll}, {0.76, 27.4}, {1.96, 26.1}, {3.84, 24.2}, {5.63, 22.4}, {6.83, 21.5}, {8.08, 20.4}, {9.41, 19.1}, {10.54, 18.1}, {11.15, 17.2}, {12.23, 16.6}, {12.92, 15.9}, {kTop, kTop}};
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
