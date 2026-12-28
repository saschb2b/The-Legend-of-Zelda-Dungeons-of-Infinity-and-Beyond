#include "view/brinks.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

// How high the boulders are along an edge, from 0 to 1. It runs to the east or to the south, so one number says where one is on it.
double boulders_at(int along) {
    const auto row = [&](double wide, int which) {
        const double place = along / wide, number = std::floor(place), aside = 2 * (place - number) - 1, own = chance(static_cast<int>(number), which, 71);
        return own < 0.12 ? 0 : (0.45 + 0.55 * own) * std::sqrt(1 - aside * aside);
    };
    return std::max(row(12.6, 1), 0.6 * row(7.7, 2));
}

}  // namespace

void Brinks::find(const HeightMap& heights, float high) {
    constexpr int kEdge = 5 * HeightMap::kSteps, kDrop = 24 * HeightMap::kSteps, kFar = 4;  // Its face falls by less than that so far away.
    points_.clear();
    found_ = true;
    const int least = static_cast<int>(high * HeightMap::kSteps) - kEdge, width = heights.width, height = heights.height;
    if (heights.rises.empty()) return;
    const auto rise_at = [&](int column, int row) { return int{heights.rises[static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column)]}; };
    for (int row = kFar; row < height - kFar; row++) {
        for (int column = kFar; column < width - kFar; column++) {
            const int rise = rise_at(column, row);
            if (rise < least || (rise & HeightMap::kBits)) continue;
            const auto drops = [&](int across, int down) { return rise_at(column + across * kFar, row + down * kFar) < rise - kDrop; };
            const int behind_x = drops(1, 0) - drops(-1, 0), behind_y = drops(0, 1) - drops(0, -1);
            if (!behind_x && !behind_y) continue;
            const int along = static_cast<int>(heights.x) + column + static_cast<int>(heights.y) + row;
            points_.push_back({static_cast<uint32_t>(row * width + column), static_cast<int16_t>(rise), static_cast<int8_t>(behind_x), static_cast<int8_t>(behind_y),
                               static_cast<uint8_t>(std::lround(255 * boulders_at(along)))});
        }
    }
}

void Brinks::raise(HeightMap& heights, const Slant& fall, const Slant& noon) const {
    constexpr float kSoon = 3;  // where the light comes over the edge at an angle
    const float far = std::hypot(fall.across, fall.down), least = std::hypot(noon.across, noon.down);
    const float low = least > 0 ? std::clamp(far / least - 1, 0.0f, 1.0f) * kMost * HeightMap::kSteps / 255 : 0;
    for (const Point& point : points_) {
        const float over = low > 0 ? -(static_cast<float>(point.behind_x) * fall.across + static_cast<float>(point.behind_y) * fall.down) / far : 0;
        const int more = static_cast<int>(low * std::clamp(over * kSoon, 0.0f, 1.0f) * static_cast<float>(point.much));
        heights.rises[point.at] = static_cast<int16_t>((point.rise + more) & ~HeightMap::kBits);
    }
}

}  // namespace beyond
