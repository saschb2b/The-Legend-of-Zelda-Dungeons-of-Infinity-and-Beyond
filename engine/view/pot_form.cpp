#include "view/pot_form.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/model_files.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

double mix(double from, double to, double part) { return from + (to - from) * part; }

using Knot = PotLine::Knot;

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
Place place_on(const PotLine::Profile& profile, double way) {
    const auto* knots = profile.knots.data();
    const int kLast = static_cast<int>(profile.knots.size()) - 1;
    way = std::clamp(way, 0.0, knots[kLast].way);
    int from = 0;
    while (from + 2 <= kLast && knots[from + 1].way < way) from++;
    // It goes on past both ends as it comes there.
    const auto knot = [&](int number) {
        if (number >= 0 && number <= kLast) return knots[number];
        const Knot &end = knots[number < 0 ? 0 : kLast], &next = knots[number < 0 ? 1 : kLast - 1];
        return Knot{2 * end.way - next.way, 2 * end.wide - next.wide, 2 * end.high - next.high, end.light};
    };
    const Knot around[4] = {knot(from - 1), knot(from), knot(from + 1), knot(from + 2)};
    const double part = (way - around[1].way) / (around[2].way - around[1].way);
    return {curve(around, &Knot::wide, part), curve(around, &Knot::high, part), mix(around[1].light, around[2].light, part)};
}

}  // namespace

const PotLine::Profile& PotLine::profile() {
    const auto& pot = ModelFiles::get(ModelFiles::kPot);
    static const Profile missing{};
    return pot.profile ? *pot.profile : missing;
}

PotLine::Spot PotLine::at(double way) { return at(profile(), way); }

PotLine::Spot PotLine::at(const Profile& line, double way) {
    if (line.middle == 0) return {};
    const Place here = place_on(line, way);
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

namespace {

constexpr double kTile = 16;
constexpr int kMostRows = 4096;
int tile_of(double place) { return static_cast<int>(std::floor(place / kTile)); }

}  // namespace

int PotForm::name_of(double x, double y) { return 1 + (tile_of(x) & (kMostRows - 1)) * kMostRows + (tile_of(y) & (kMostRows - 1)); }

PotForm PotForm::of(int floor, double x, double y) {
    constexpr int kTurned = 721;
    PotForm form;
    form.floor = floor;
    form.name = name_of(x, y);
    form.turned = std::min(static_cast<int>(chance(tile_of(x) * 256 + tile_of(y), floor, kTurned) * kSides), kSides - 1);
    return form;
}

PotForm::Spot PotForm::at(double angle, double way) const {
    const PotLine::Spot spot = PotLine::at(way);
    const double to = 2 * kPi * (angle + static_cast<double>(turned) / kSides), across = std::sin(to), down = std::cos(to);
    return {{across * spot.wide, down * spot.wide, spot.high}, unit({across * spot.out, down * spot.out, spot.up}), spot.light};
}

}  // namespace beyond
