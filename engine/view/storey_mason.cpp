#include "view/storey_mason.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/corner_light.h"
#include "view/wall_mass.h"
#include "view/wall_styles.h"
#include "view/wood_grain.h"

namespace beyond {

using Run = UpperStorey::Run;

StoreyMason::StoreyMason(const StoreySite& site, const Run& run, std::vector<Corner>& to, const Dusk& dusk)
    : site_(site), run_(run), to_(to), dusk_(dusk), floor_(site.walls.base()), crown_(site.walls.base() + site.walls.high()), fill_(site.walls, site.runs) {}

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
    // A paler tone is the same stone in the light from above, as on the wall below (own_tone). Only joints and hollows stay as dark as they are.
    constexpr int kShade = 1;
    Paint paint = tone > kShade ? own_paint(site_.kind, light) : wall_paint(site_.kind, tone, light);
    paint.foot = 1;
    return paint;
}

StoreyMason::Paint StoreyMason::own_stone(double light, double dice) const {
    Paint paint = tinted(site_.kind, own_paint(site_.kind, light), dice);
    paint.foot = 1;
    return paint;
}

Vector StoreyMason::place_of(const Corner& corner) const {
    const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), up = static_cast<double>(corner.z) - crown_;
    if (is_north()) return {x, y - run_.at, up};
    return run_.side == WallFrame::kWest ? Vector{-y, x - run_.at, up} : Vector{y, run_.at - x, up};
}

Vector StoreyMason::facing_of(const Corner& corner) const {
    const auto way = [&](int shift) { return ((corner.colour >> shift & 255) - 128.0) / 127; };
    const double x = way(0), y = way(8), up = std::sqrt(std::max(1 - x * x - y * y, 0.0));
    if (is_north()) return {x, y, up};
    return run_.side == WallFrame::kWest ? Vector{-y, x, up} : Vector{y, -x, up};
}

// Four corners of one face
void StoreyMason::keep_light(Corner* corners, const double (&much)[4]) {
    constexpr double kLeast = 0.02, kAll = 60;  // all of it, in the pixels of a grain (body_shaders.h)
    if (*std::max_element(std::begin(much), std::end(much)) < kLeast) return;
    WoodPlace places[4];
    for (int i = 0; i < 4; i++) {
        places[i].along = kAll * std::clamp(much[i], 0.0, 1.0);
        corners[i].colour |= static_cast<uint32_t>(kBeats) << 24;
        // Of the place of its colour only whole pixels are left. That beside the middle one says that it is the wall's own stone (own_paint).
        if (is_lit_from_above(static_cast<double>(corners[i].u))) corners[i].u -= 1;
    }
    WoodGrain::tell(corners, places, false);
}

// The end of what stands so far out, if that is at one end of the wall. Two walls that meet end in the line between them. But what lies back goes on to the edge around a
// corner, or one would see past it.
double StoreyMason::meets(double place, double out) const {
    const auto way = [out](double meets) { return meets < 0 ? meets * std::max(out, 0.0) : meets * out; };
    return place == run_.from ? place + way(run_.begins) : place == run_.to ? place - way(run_.ends) : place;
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
    // One looks along a wall at the side. A level joint and a worn edge would be thinner there than a pixel, so each row is darker at its foot, and no more.
    const bool has_lines = is_north(), is_worn = site_.fine && has_lines;
    // In the lighter qualities an upright one is as short as a pixel there. In the dark of the whole wall that would be a black dot, and a wall is full of them.
    const double joint = has_lines ? blocks.joint : 0, between = has_lines || site_.fine ? blocks.joint : 0;
    const size_t first = to_.size();
    flat(from, to, low, high, out - blocks.worn, stone(1, paint.light * 0.70));
    Modeller model = at(0.82);
    for (int row = 0; row < rows; row++) {
        const bool moved = row % 2;
        const double foot = low + row * tall + joint, top = foot + tall - 2 * joint;
        for (int i = 0; i < whole + moved; i++) {
            const double begin = std::max(i - (moved ? 0.5 : 0.0), 0.0), end = std::min(i + (moved ? 0.5 : 1.0), static_cast<double>(whole));
            const double west = left + wide * begin / whole + (begin > 0 ? between : 0), east = left + wide * end / whole - (end < whole ? between : 0);
            // No two of them are quite alike. A long one has a corner in its middle, so that only its ends are dark.
            const auto dice = [&](double which) { return std::fabs(std::fmod(std::sin((west + 7.3 * row) * 12.9898) * which, 1)); };
            Paint own = tinted(site_.kind, paint, dice(91.3458));
            own.light *= 0.94 + 0.12 * dice(43.7585);
            const int halves = east - west > wide * 0.6 ? 2 : 1;
            const double edge = is_worn ? top - blocks.edge : top;
            const size_t begun = to_.size();
            model.surface(halves, 1, own, [&](double across, double below) { return Vector{west + (east - west) * across, out, edge + (foot - edge) * below}; });
            darken(to_, begun, [&](const Corner& corner) { return kLeast + (1 - kLeast) * (corner.z - crown_ - foot) / (edge - foot); });
            if (is_worn) model.surface(halves, 1, own, [&](double across, double below) { return Vector{west + (east - west) * across, out - blocks.worn * (1 - below), top + (edge - top) * below}; });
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
        if (from >= to || WallMass::is_built(walls, column, row) || fill_.at(column, row)) continue;
        if (!gaps.empty() && gaps.back().to == from) gaps.back().to = to;
        else gaps.push_back({from, to});
    }
    return gaps;
}

bool StoreyMason::stands_on(const WallFill::Place& stone) const {
    constexpr double kSame = 0.01;
    const double middle = (stone.top + stone.bottom) / 2, line = run_.side == WallFrame::kWest ? stone.left - UpperStorey::kBehind : stone.right + UpperStorey::kBehind;
    return !is_north() && std::fabs(line - run_.at) < kSame && middle > run_.from && middle < run_.to;
}

// It stands on the stone that is level with the crown there (wall_fill.h), and between both lies a narrow ledge.
void StoreyMason::foot(const WallFill::Place& place) const {
    constexpr double kLongest = 24;  // The light of a lamp is reckoned at corners only.
    const double begin = place.top - (place.begins ? WallFill::kBefore : 0), from = std::min(right_of(begin), right_of(place.bottom)), wide = place.bottom - begin;
    at(0.82).surface(static_cast<int>(std::ceil(wide / kLongest)), 1, stone(3, 0.86), [&](double across, double below) { return Vector{from + wide * across, UpperStorey::kBehind * below, 0}; });
}

// The same ledge goes on, and below it the wall does. That lies behind all others (StoreyBuilder::sink).
void StoreyMason::foot(const Stretch& gap) const {
    constexpr double kLedge = UpperStorey::kBehind;
    const double low = floor() + Walls::kLowRise, from = std::min(right_of(gap.from), right_of(gap.to)), to = std::max(right_of(gap.from), right_of(gap.to));
    const size_t first = to_.size();
    const auto lay = [&](double begin, double end) {
        if (wall_roughness(site_.kind) > 0.5) courses(begin, end, low, 0, kLedge, stone(2, 0.5), {16, 11.8, 0.3, 0.5, 0.3});
        else face(begin, end, low, 0, kLedge, stone(2, 0.4));
    };
    // In a long recess its beginning is a piece of its own (sink in upper_storey.cpp).
    const bool is_last = gap.to > run_.to - 1;
    const double joint = !is_last && UpperStorey::is_long(gap.to - gap.from) ? gap.from + UpperStorey::kBegins : gap.from;
    if (joint > gap.from) lay(gap.from, joint);
    lay(joint, gap.to);
    darken(to_, first, [&](const Corner& corner) { return WallMass::light_down(site_.walls, static_cast<double>(corner.z)); });
    at(0.82).surface(1, 1, stone(3, 0.86), [&](double across, double below) { return Vector{from + (to - from) * across, kLedge * below, 0}; });
}

void StoreyMason::finish(double light) const {
    if (is_north()) return;
    const std::vector<Stretch> open = gaps();
    for (const Stretch& gap : open) foot(gap);
    for (const WallFill::Place& place : fill_.places()) {
        if (stands_on(place)) foot(place);
    }
    if (run_.ends != 0) return;
    const double end = run_.to + UpperStorey::kGoesOn;
    // Where the last of the wall has nothing below it, its light has got lost already (lose_in_gaps).
    if (light <= 0 || (!open.empty() && open.back().to >= run_.to - 0.01)) return flat(run_.to, end, -crown_, top(), 0, stone(0, 0));
    // Rows where the light changes: over the crown, and below it as beside solid stone, as far down as the wall goes
    std::vector<double> rows{top()};
    for (const double row : {110.0, 50.0, 0.0, -24.0, -33.0, -42.0}) {
        if (row > -crown_) rows.push_back(row);
    }
    rows.push_back(-crown_);
    const int count = static_cast<int>(rows.size()) - 1;
    const double left = std::min(right_of(run_.to), right_of(end));
    const size_t first = to_.size();
    at(0.82).surface(site_.fine ? 5 : 3, count, own_stone(light), [&](double across, double below) { return Vector{left + (end - run_.to) * across, 0, rows[static_cast<size_t>(std::lround(below * count))]}; });
    darken(to_, first, [&](const Corner& corner) {
        return (1 - eased((static_cast<double>(corner.y) - run_.to) / UpperStorey::kGoesOn)) * WallMass::light_down(site_.walls, static_cast<double>(corner.z));
    });
}

void StoreyMason::lose_in_gaps(size_t first) const {
    constexpr double kLost = 26, kSame = 0.01;
    if (is_north()) return;
    const std::vector<Stretch> all = gaps();
    if (all.empty()) return;
    // Another wall in the north is as good as one below it.
    const auto way_to = [&](const Stretch& gap, double y) {
        const bool from_north = run_.begins != 0 || gap.from > run_.from + kSame, from_south = gap.to < run_.to - kSame;
        return std::min(from_north ? y - gap.from : kLost, from_south ? gap.to - y : kLost);
    };
    darken(to_, first, [&](const Corner& corner) {
        const double y = static_cast<double>(corner.y);
        for (const Stretch& gap : all) {
            if (y > gap.from && y <= gap.to) return 1 - eased(way_to(gap, y) / kLost);
        }
        return 1.0;
    });
}

std::vector<double> ends_of(const Run& run, const std::vector<UpperStorey::Bay>& bays) {
    std::vector<double> places{run.from};
    for (const UpperStorey::Bay& bay : bays) places.push_back(bay.from);
    if (!bays.empty()) places.push_back(bays.back().to);
    places.push_back(run.to);
    return places;
}

}  // namespace beyond
