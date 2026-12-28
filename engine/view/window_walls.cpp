#include "view/window_walls.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/relief.h"
#include "view/sunlight.h"
#include "view/windows.h"

namespace beyond {

namespace {

// What is solid in a room, tile by tile
class Masses {
public:
    explicit Masses(const Relief& relief) : upper_(*relief.walls), lower_(relief.below.get()) {}
    int column(double x) const { return static_cast<int>(std::floor((x - upper_.x()) / kTile)); }
    int row(double y) const { return static_cast<int>(std::floor((y - upper_.y()) / kTile)); }
    double x(int column) const { return upper_.x() + column * kTile; }
    double y(int row) const { return upper_.y() + row * kTile; }
    // How high it rises there. A floor counts as one, too
    double top(int column, int row) const {
        const Walls::Kind kind = upper_.kind(column, row);
        const bool is_mass = kind == Walls::kEmpty || kind == Walls::kBeyond;
        if (kind == Walls::kHigh || kind == Walls::kLow) return upper_.base() + rise(upper_, column, row);
        const double here = upper_.base() + (is_mass ? upper_.high() : 0);
        if (!lower_) return here;
        const Walls::Tile& under = lower_->tile(column, row);
        if (under.steps) return lower_->base();
        if (under.kind == Walls::kOpen) return under.beneath == Walls::kNotBeneath ? lower_->base() : here;
        return under.kind == Walls::kEmpty || under.kind == Walls::kBeyond ? here : lower_->base() + rise(*lower_, column, row);
    }

private:
    double rise(const Walls& walls, int column, int row) const { return walls.height_at(x(column) + kTile / 2, y(row) + kTile / 2); }

    const Walls& upper_;
    const Walls* const lower_;
};

// A place of a floor that has the light of a window if nothing is in its way
struct Place {
    float x, y, z, across, down;  // and so far to the right and down that light goes there for every pixel that it falls
    int column, row;              // of what is in its way, or -1: nothing is
    size_t window;
};

// Its own wall is not in the way (UpperStorey stands behind the crown of it): so far from its middle that has its foot.
double foot_of(const RoomWindow& window, const Masses& masses) {
    constexpr double kFurthest = 80;
    const auto top = [&](double out) { return masses.top(masses.column(window.middle.x + window.out.x * out), masses.row(window.middle.y + window.out.y * out)); };
    const double own = top(0);
    double foot = 0;
    while (foot < kFurthest && top(foot) > own - 1) foot += kTile / 4.0;
    return foot;
}

// Every few pixels of a floor, back from there to the window
void follow(const RoomWindows& windows, size_t number, double foot, const Masses& masses, double floor, std::vector<Place>& places) {
    constexpr double kOver = 1, kUp = 1.5, kPlaces = 160, kFinest = 3, kCrown = 110;
    constexpr float kLeast = 0.2f;
    const RoomWindow& window = windows.all[number];
    const RoomWindow::Way& middle = window.middle;
    RoomWindows alone{{window}, windows.across, windows.down, windows.near, windows.below};
    const float at_x = static_cast<float>(middle.x), at_y = static_cast<float>(middle.y);
    const Sunlight light = windows.is_below(window) ? sunlight_below(alone, at_x, at_y) : sunlight_of(alone, {}, 1, at_x, at_y);
    const bool side = window.pitch > 0 && window.side != WallFrame::kNorth;
    const bool east = window.side == WallFrame::kEast && (side || window.style == RoomWindow::kStained);
    const double across = static_cast<double>(side ? light.down : light.across) * (east ? -1 : 1), down = static_cast<double>(side ? light.across : light.down), near = static_cast<double>(light.near);
    const double half = static_cast<double>(shape_of(window.style).half) + 1, tall = static_cast<double>(shape_of(window.style).tall) + 1;
    double left = middle.x, right = left, top = middle.y, bottom = top;
    bool is_first = true;
    for (const auto& [aside, below] : {std::pair{-half, -tall}, std::pair{half, -tall}, std::pair{-half, tall}, std::pair{half, tall}}) {
        const RoomWindow::Way from = window.at(aside, below, 0);
        const double fallen = std::max(from.z - floor, 0.0) / (1 + near * below), x = from.x + (across + near * window.along.x * aside) * fallen, y = from.y + (down + near * window.along.y * aside) * fallen;
        left = is_first ? x : std::min(left, x), right = is_first ? x : std::max(right, x), top = is_first ? y : std::min(top, y), bottom = is_first ? y : std::max(bottom, y);
        is_first = false;
    }
    const double step = std::max(std::sqrt((right - left) * (bottom - top) / kPlaces), kFinest);
    for (double y = top; y <= bottom; y += step) {
        for (double x = left; x <= right; x += step) {
            const auto out = [&](double here_x, double here_y) { return (here_x - middle.x) * window.out.x + (here_y - middle.y) * window.out.y; };
            if (out(x, y) < foot || std::fabs(masses.top(masses.column(x), masses.row(y)) - floor) > 0.5) continue;
            if (light.through(static_cast<float>(x), static_cast<float>(y), static_cast<float>(floor)) < kLeast) continue;
            const double grown = 1 + near * (middle.z - floor), aside = (across + near * (x - middle.x)) / grown, away = (down + near * (y - middle.y)) / grown;
            Place place{static_cast<float>(x), static_cast<float>(y), static_cast<float>(floor), static_cast<float>(aside), static_cast<float>(away), -1, -1, number};
            for (double up = kUp; place.column < 0 && up < middle.z - floor + kCrown; up += kUp) {
                const double back_x = x - aside * up, back_y = y - away * up;
                if (out(back_x, back_y) < foot) break;
                const int column = masses.column(back_x), row = masses.row(back_y);
                if (masses.top(column, row) > floor + up + kOver) place.column = column, place.row = row;
            }
            places.push_back(place);
        }
    }
}

// As much as is solid around a tile, and no lower, on this side of the foot of the window's own wall
LightWall grow(const Masses& masses, const Place& from, const RoomWindow& window, double foot, bool is_across_first) {
    constexpr int kFurthest = 40;
    const double high = masses.top(from.column, from.row);
    int left = from.column, right = left, upper = from.row, lower = upper;
    const auto has = [&](int first, int last, int begin, int end) {
        for (int row = begin; row <= end; row++) {
            for (int column = first; column <= last; column++) {
                const double x = masses.x(column) + kTile / 2, y = masses.y(row) + kTile / 2;
                if ((x - window.middle.x) * window.out.x + (y - window.middle.y) * window.out.y < foot || masses.top(column, row) < high - 0.5) return false;
            }
        }
        return true;
    };
    const auto widen = [&] {
        while (from.column - left < kFurthest && has(left - 1, left - 1, upper, lower)) left--;
        while (right - from.column < kFurthest && has(right + 1, right + 1, upper, lower)) right++;
    };
    const auto lengthen = [&] {
        while (from.row - upper < kFurthest && has(left, right, upper - 1, upper - 1)) upper--;
        while (lower - from.row < kFurthest && has(left, right, lower + 1, lower + 1)) lower++;
    };
    if (is_across_first) widen(), lengthen();
    else lengthen(), widen();
    return {static_cast<float>(masses.x(left)), static_cast<float>(masses.x(right + 1)), static_cast<float>(masses.y(upper)), static_cast<float>(masses.y(lower + 1)), static_cast<float>(high)};
}

}  // namespace

float LightWall::past(float x, float y, float z, float across, float down) const {
    constexpr float kThin = 0.0003f;
    const float back_x = 1 / (across + kThin), back_y = 1 / (down + kThin);
    const float a = (x - left) * back_x, b = (x - right) * back_x, c = (y - top) * back_y, d = (y - bottom) * back_y;
    const float enters = std::max(std::min(a, b), std::min(c, d)), leaves = std::min(std::max(a, b), std::max(c, d));
    const float kept = std::clamp(std::min(leaves - enters, high - z - enters) / (2 + 0.12f * std::max(enters, 0.0f)), 0.0f, 1.0f);
    return 1 - kept * std::clamp(2 * enters + 0.6f, 0.0f, 1.0f);
}

std::vector<LightWall> find_light_walls(const RoomWindows& windows, const Relief& relief) {
    constexpr size_t kMost = 8;
    constexpr int kFew = 2;  // places, of a hundred and more that a window has
    std::vector<LightWall> walls;
    if (!relief.walls) return walls;
    const Masses masses(relief);
    std::vector<Place> places;
    std::vector<double> feet(windows.all.size());
    for (size_t i = 0; i < windows.all.size(); i++) {
        if (!windows.all[i].sunny || windows.all[i].is_above()) continue;
        feet[i] = foot_of(windows.all[i], masses);
        for (const double floor : {0.0, static_cast<double>(kLowerFloor)}) follow(windows, i, feet[i], masses, floor, places);
    }
    std::vector<Place> hidden, lit;
    for (const Place& place : places) (place.column >= 0 ? hidden : lit).push_back(place);
    const auto keeps = [](const LightWall& wall, const Place& place) { return wall.past(place.x, place.y, place.z, place.across, place.down) < 0.5f; };
    while (walls.size() < kMost && !hidden.empty()) {
        int most = kFew - 1;
        LightWall best;
        std::vector<std::pair<int, int>> asked;
        for (const Place& place : hidden) {
            const std::pair<int, int> tile{place.column, place.row};
            if (std::find(asked.begin(), asked.end(), tile) != asked.end()) continue;
            asked.push_back(tile);
            for (const bool is_across_first : {true, false}) {
                const LightWall wall = grow(masses, place, windows.all[place.window], feet[place.window], is_across_first);
                // What the light gets to has to keep it.
                const int much = static_cast<int>(std::count_if(hidden.begin(), hidden.end(), [&](const Place& one) { return keeps(wall, one); }) - 2 * std::count_if(lit.begin(), lit.end(), [&](const Place& one) { return keeps(wall, one); }));
                if (much > most) most = much, best = wall;
            }
        }
        if (most < kFew) break;
        walls.push_back(best);
        hidden.erase(std::remove_if(hidden.begin(), hidden.end(), [&](const Place& one) { return keeps(best, one); }), hidden.end());
    }
    return walls;
}

}  // namespace beyond
