#include "view/storey_mason.h"

#include <algorithm>
#include <cmath>

#include "view/corner_light.h"
#include "view/wall_mass.h"

namespace beyond {

using Run = UpperStorey::Run;

StoreyMason::StoreyMason(const StoreySite& site, const Run& run, std::vector<Corner>& to, const Dusk& dusk)
    : site_(site), run_(run), to_(to), dusk_(dusk), floor_(site.walls.base()), crown_(site.walls.base() + site.walls.high()) {}

Modeller StoreyMason::at(double light) const {
    ModelSpace space{};
    const bool north = is_north(), west = run_.side == WallFrame::kWest;
    space.corner = north ? Vector{0, run_.at, crown_} : Vector{run_.at, 0, crown_};
    space.right = north ? Vector{1, 0, 0} : Vector{0, west ? -1.0 : 1.0, 0};
    space.down = north ? Vector{0, 1, 0} : Vector{west ? 1.0 : -1.0, 0, 0};
    space.out = {0, 0, 1};
    space.light = light;
    space.light_out = -dusk_.up;
    space.light_down = dusk_.in;
    space.least = dusk_.least;
    return {space, site_.fine, to_};
}

StoreyMason::Paint StoreyMason::stone(int tone, double light) const {
    Paint paint = wall_paint(site_.kind, tone, light);
    paint.foot = 1;
    return paint;
}

// The end of what stands so far out, if that is at one end of the wall. Two walls that meet end in the line between them.
double StoreyMason::meets(double place, double out) const {
    return place == run_.from ? place + run_.begins * out : place == run_.to ? place - run_.ends * out : place;
}

void StoreyMason::flat(double from, double to, double low, double high, double out, const Paint& paint) const { face(meets(from, out), meets(to, out), low, high, out, paint); }

void StoreyMason::face(double from, double to, double low, double high, double out, const Paint& paint) const {
    const double left = std::min(right_of(from), right_of(to)), right = std::max(right_of(from), right_of(to));
    at(0.82).surface(1, 1, paint, [&](double across, double below) { return Vector{left + (right - left) * across, out, high + (low - high) * below}; });
}

// Each block has a worn edge on top that takes the light, and the dark of the joints is behind them. In every second course they are moved by half of one. Each is
// darker towards its foot, so that one reads the rows.
void StoreyMason::courses(double from, double to, double low, double high, double out, const Paint& paint, const Blocks& blocks) const {
    constexpr double kLeast = 0.74;
    const int rows = std::max(static_cast<int>(std::lround((high - low) / blocks.tall)), 1);
    const double left = std::min(right_of(meets(from, out)), right_of(meets(to, out))), right = std::max(right_of(meets(from, out)), right_of(meets(to, out))), wide = right - left, tall = (high - low) / rows;
    const int whole = std::max(static_cast<int>(std::lround(wide / blocks.wide)), 1);
    const size_t first = to_.size();
    flat(from, to, low, high, out - blocks.worn, stone(1, paint.light * 0.70));
    Modeller model = at(0.82);
    for (int row = 0; row < rows; row++) {
        const bool moved = row % 2;
        const double foot = low + row * tall + blocks.joint, top = foot + tall - 2 * blocks.joint;
        for (int i = 0; i < whole + moved; i++) {
            const double begin = std::max(i - (moved ? 0.5 : 0.0), 0.0), end = std::min(i + (moved ? 0.5 : 1.0), static_cast<double>(whole));
            const double west = left + wide * begin / whole + (begin > 0 ? blocks.joint : 0), east = left + wide * end / whole - (end < whole ? blocks.joint : 0);
            // No two of them are quite alike. A long one has a corner in its middle, so that only its ends are dark.
            Paint own = paint;
            own.light *= 0.94 + 0.12 * std::fabs(std::fmod(std::sin((west + 7.3 * row) * 12.9898) * 43.7585, 1));
            const int halves = east - west > wide * 0.6 ? 2 : 1;
            const double edge = site_.fine ? top - blocks.edge : top;
            const size_t begun = to_.size();
            model.surface(halves, 1, own, [&](double across, double below) { return Vector{west + (east - west) * across, out, edge + (foot - edge) * below}; });
            darken(to_, begun, [&](const Corner& corner) { return kLeast + (1 - kLeast) * (corner.z - crown_ - foot) / (edge - foot); });
            if (site_.fine) model.surface(halves, 1, own, [&](double across, double below) { return Vector{west + (east - west) * across, out - blocks.worn * (1 - below), top + (edge - top) * below}; });
        }
    }
    const double begin = std::min(from, to), end = std::max(from, to);
    darken(to_, first, [&](const Corner& corner) {
        const double along = is_north() ? corner.x : corner.y, up = corner.z - crown_;
        return (0.60 + 0.40 * eased(std::min(along - begin, end - along) / 11)) * (0.68 + 0.32 * eased((high - up) / tall));
    });
}

void StoreyMason::moulding(const std::vector<Point>& points, const std::vector<double>& places, const Paint& paint) const {
    const int count = static_cast<int>(places.size()) - 1;
    const bool west = run_.side == WallFrame::kWest;
    at(0.82).mantle(count, static_cast<int>(points.size()) - 1, paint, [&](double across, double above) {
        const int column = static_cast<int>(std::lround(across * count));
        const Point& point = points[static_cast<size_t>(std::lround(above * static_cast<double>(points.size() - 1)))];
        const size_t index = static_cast<size_t>(west ? count - column : column);
        double place = places[index];
        if (index == 0 || index + 1 == places.size()) place = meets(place, point.out);
        return Vector{right_of(place), point.out, point.high};
    });
}

// Beside a floor that ends further in, and behind the low wall in the south
std::vector<StoreyMason::Stretch> StoreyMason::gaps() const {
    const Walls& walls = site_.walls;
    const bool west = run_.side == WallFrame::kWest;
    const double aside = walls.lean_aside() * kTile + UpperStorey::kBehind, foot = (west ? run_.at + aside : run_.at - aside) - walls.x();
    const int column = static_cast<int>(std::lround(foot / kTile)) - west;
    const auto y_of = [&](int row) { return walls.y() + row * kTile; };
    std::vector<Stretch> gaps;
    for (int row = 0; y_of(row) < run_.to; row++) {
        // The ends of walls are cut back a little.
        const auto cut = [&](int beside) { return WallMass::is_built(walls, column, beside) ? Walls::kCut : 0; };
        const double from = std::max(y_of(row) - cut(row - 1), run_.from), to = std::min(y_of(row + 1) + cut(row + 1), run_.to);
        if (from >= to || WallMass::is_built(walls, column, row)) continue;
        if (!gaps.empty() && gaps.back().to == from) gaps.back().to = to;
        else gaps.push_back({from, to});
    }
    return gaps;
}

// The same ledge goes on.
void StoreyMason::foot(const Stretch& gap) const {
    constexpr double kLedge = UpperStorey::kBehind;
    const double low = floor() + Walls::kLowRise, from = std::min(right_of(gap.from), right_of(gap.to)), to = std::max(right_of(gap.from), right_of(gap.to));
    face(gap.from, gap.to, low, 0, kLedge, stone(2, 0.4));
    at(0.82).surface(1, 1, stone(3, 0.86), [&](double across, double below) { return Vector{from + (to - from) * across, kLedge * below, 0}; });
}

void StoreyMason::finish() const {
    if (is_north()) return;
    for (const Stretch& gap : gaps()) foot(gap);
    if (run_.ends == 0) flat(run_.to, run_.to + UpperStorey::kGoesOn, -crown_, top(), 0, stone(0, 0));
}

std::vector<double> ends_of(const Run& run, const std::vector<UpperStorey::Bay>& bays) {
    std::vector<double> places{run.from};
    for (const UpperStorey::Bay& bay : bays) places.push_back(bay.from);
    if (!bays.empty()) places.push_back(bays.back().to);
    places.push_back(run.to);
    return places;
}

}  // namespace beyond
