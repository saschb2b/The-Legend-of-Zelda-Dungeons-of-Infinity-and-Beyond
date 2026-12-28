#include "view/pot_form.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

double mix(double from, double to, double part) { return from + (to - from) * part; }

// The way to a knot, its distance from the axis, its height, and how much light from above gets there. The first ones are its foot and its ball, then come its neck,
// the ring of its lip and its inner side.
struct Knot {
    double way, wide, high, light;
};
constexpr Knot kKnots[] = {
    {0.00, 3.60, 0, 0.5}, {1.22, 4.64, 0.63, 0.62}, {2.47, 5.52, 1.52, 0.74}, {3.71, 6.09, 2.6, 0.86}, {4.72, 6.25, 3.6, 0.94}, {5.73, 6.11, 4.6, 0.98},
    {6.86, 5.66, 5.63, 1}, {7.96, 4.99, 6.49, 1}, {8.92, 4.26, 7.11, 0.93}, {9.82, 3.56, 7.67, 0.66}, {10.38, 3.28, 8.15, 0.5}, {11.16, 3.99, 8.46, 0.58},
    {11.82, 4.55, 8.82, 0.8}, {12.46, 4.77, 9.42, 0.96}, {13.10, 4.55, 10.02, 1}, {13.77, 3.99, 10.38, 1}, {14.46, 3.31, 10.44, 1}, {15.18, 2.65, 10.16, 0.97},
    {15.84, 2.31, 9.6, 0.8}, {16.69, 2.36, 8.75, 0.55}, {17.46, 2.52, 8, 0.44}, {18.42, 3.17, 7.3, 0.34}, {19.86, 4.32, 6.45, 0.28}, {21.42, 5.18, 5.15, 0.24},
    {22.95, 5.41, 3.64, 0.21}, {24.37, 4.99, 2.29, 0.18}, {25.92, 3.85, 1.25, 0.15}, {27.33, 2.50, 0.86, 0.13}, {29.85, 0.00, 0.75, 0.12},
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

}  // namespace

PotLine::Spot PotLine::at(double way) {
    const Place here = place_on(way);
    const double all = std::max(std::hypot(here.wide.grows, here.high.grows), 1e-9);
    return {std::max(here.wide.is, 0.0), here.high.is, here.high.grows / all, -here.wide.grows / all, here.light};
}

double PotLine::inside_of(double way) {
    // Foot, widest place and neck lie right behind each other, and so does everything between them.
    constexpr double kPairs[][2] = {{0, kAll}, {1.22, 26.7}, {2.47, 25.4}, {3.71, 24.0}, {4.72, 23.0}, {5.73, 21.9}, {6.86, 20.7}, {7.96, 19.5}, {8.92, 18.6}, {9.82, 17.8}, {10.38, 17.3}, {11.82, 16.7}, {12.46, 16.0}, {13.10, 15.6}, {kTop, kTop}};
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
    enum { kFirst = 720, kTurned };
    const auto own = [&](int which) { return chance(tile_of(x) * 256 + tile_of(y), floor, which); };
    PotForm form;
    form.floor = floor;
    form.name = name_of(x, y);
    // Two that stand near each other never show the same picture.
    const int first = static_cast<int>(chance(floor, 0, kFirst) * PotKind::kKinds);
    form.number = ((first + tile_of(x) * 5 + tile_of(y) * 3) % PotKind::kKinds + PotKind::kKinds) % PotKind::kKinds;
    form.kind = PotKind::of(floor, form.number);
    form.turned = std::min(static_cast<int>(own(kTurned) * kSides), kSides - 1);
    return form;
}

PotForm::Spot PotForm::at(double angle, double way) const {
    const PotLine::Spot spot = PotLine::at(way);
    const double to = 2 * kPi * (angle + static_cast<double>(turned) / kSides), across = std::sin(to), down = std::cos(to);
    return {{across * spot.wide, down * spot.wide, spot.high}, unit({across * spot.out, down * spot.out, spot.up}), spot.light};
}

}  // namespace beyond
