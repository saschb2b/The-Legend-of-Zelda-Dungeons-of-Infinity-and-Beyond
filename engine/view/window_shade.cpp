#include "view/window_shade.h"

#include <algorithm>
#include <cmath>

#include "view/room_shade.h"

namespace beyond {

namespace {

constexpr float kBeside = 2;       // pixels that the softest edge of its light goes beyond that of the window
constexpr float kWall = 12;        // Whatever is as high as this and joined to the wall of a window belongs to it,
constexpr int kThick = 48;         // but goes no further than that.
constexpr float kBefore = 1.5f;    // and so far before it something stands in the room
constexpr float kGap = 4;          // It may begin so far from the glass.

constexpr float in_pixels(int16_t rise) { return static_cast<float>(rise) * (1.0f / HeightMap::kSteps); }

// Eight places of a pixel, no two of them in the same row or column, and as many points of the light, all around its middle
constexpr struct {
    float x, y, across, down;
} kPoints[] = {{-0.4375f, -0.0625f, 0.35f, 0.00f}, {-0.3125f, 0.3125f, -0.45f, 0.41f}, {-0.1875f, -0.3125f, 0.07f, -0.79f}, {-0.0625f, 0.0625f, 0.57f, 0.74f},
               {0.0625f, 0.4375f, -0.98f, -0.17f}, {0.1875f, -0.1875f, 0.82f, -0.52f}, {0.3125f, 0.1875f, -0.26f, 0.88f}, {0.4375f, -0.4375f, -0.42f, -0.60f}};

}  // namespace

bool WindowShade::falls_in(const RoomWindows& windows) {
    return windows.has_sun() && std::any_of(windows.all.begin(), windows.all.end(), [](const RoomWindow& one) { return one.sunny && !one.is_above(); });
}

WindowShade::WindowShade(const HeightMap& heights, const RoomWindows& windows) : heights_(heights), rises_(heights.for_windows()) {
    for (const RoomWindow& window : windows.all) {
        if (!window.sunny || window.is_above()) continue;
        const bool is_below = windows.is_below(window);
        if (is_below) add(window, windows.below.across, windows.below.down, 0);
        else add(window, windows.across, windows.down, windows.near);
    }
}

void WindowShade::add(const RoomWindow& window, float across, float down, float near) {
    const RoomWindow::Shape& shape = shape_of(window.style);
    const float floor = heights_.floor, tall = static_cast<float>(std::fabs(window.down.z)) * shape.tall;
    Light light{};
    light.x = static_cast<float>(window.middle.x);
    light.y = static_cast<float>(window.middle.y);
    light.along_x = window.side == WallFrame::kNorth ? 1.0f : 0.0f;
    light.along_y = 1 - light.along_x;
    light.out_x = window.side == WallFrame::kNorth ? 0.0f : window.side == WallFrame::kWest ? 1.0f : -1.0f;
    light.out_y = window.side == WallFrame::kNorth ? 1.0f : 0.0f;
    light.half = shape.half + kBeside;
    light.low = static_cast<float>(window.middle.z) - floor - tall;
    light.high = static_cast<float>(window.middle.z) - floor + tall;
    light.across = across;
    light.down = down;
    if (near > 0) {
        light.lamp_x = light.x - across / near;
        light.lamp_y = light.y - down / near;
        light.lamp_z = static_cast<float>(window.middle.z) - floor + 1 / near;
    }
    if (across * light.out_x + down * light.out_y < 0.05f || light.high <= 0) return;
    // From its opening to where the light of its upper edge comes down
    float left = light.x, right = light.x, top = light.y, bottom = light.y;
    for (const float side : {-light.half, light.half}) {
        const float x = light.x + light.along_x * side, y = light.y + light.along_y * side, up = light.high + kBeside;
        const float far = near > 0 ? up / std::max(light.lamp_z - up, 1.0f) : up;  // of the way from the lamp to the opening, or of that for every pixel
        const float to_x = near > 0 ? x + (x - light.lamp_x) * far : x + across * far, to_y = near > 0 ? y + (y - light.lamp_y) * far : y + down * far;
        left = std::min({left, x, to_x});
        right = std::max({right, x, to_x});
        top = std::min({top, y, to_y});
        bottom = std::max({bottom, y, to_y});
    }
    light.left = std::clamp(static_cast<int>(left - heights_.x) - 1, 0, heights_.width);
    light.right = std::clamp(static_cast<int>(right - heights_.x) + 2, light.left, heights_.width);
    light.top = std::clamp(static_cast<int>(top - heights_.y) - 1, 0, heights_.height);
    light.bottom = std::clamp(static_cast<int>(bottom - heights_.y) + 2, light.top, heights_.height);
    light.own = own_of(light);
    lights_.push_back(light);
}

// From the opening on, until nothing of the wall is there any more
float WindowShade::own_of(const Light& light) const {
    float most = 0;
    for (const float part : {-0.9f, -0.45f, 0.0f, 0.45f, 0.9f}) {
        for (int far = 0; far < kThick; far++) {
            const float x = light.x + light.along_x * light.half * part + light.out_x * static_cast<float>(far), y = light.y + light.along_y * light.half * part + light.out_y * static_cast<float>(far);
            const double at_x = static_cast<double>(x), at_y = static_cast<double>(y);
            const bool is_wall = is_beside(x - heights_.x, y - heights_.y) || (heights_.at(at_x, at_y) >= kWall && !heights_.has_scenery(at_x, at_y));
            if (is_wall) most = std::max(most, static_cast<float>(far) + 1);
            else if (static_cast<float>(far) > most + kGap) break;
        }
    }
    return most + kBefore;
}

bool WindowShade::step() {
    if (heights_.rises.empty()) return false;
    if (points_.empty()) {
        const size_t size = heights_.rises.size();
        points_.assign(size * 4, 0);
        for (size_t i = 0; i < size; i++) points_[i * 4] = points_[i * 4 + 3] = 255;
        return true;
    }
    if (light_ >= lights_.size()) return false;
    if (most_.empty()) {
        find_most();
        lowest_.assign(heights_.rises.size(), 255);
        return true;
    }
    const Light& light = lights_[light_];
    for (looked_ = 0; looked_ < kWork && row_ < light.bottom - light.top; looked_ += light.right - light.left) find(light, light.top + row_++);
    if (row_ >= light.bottom - light.top) light_++, row_ = 0;
    return true;
}

void WindowShade::find_most() {
    blocks_ = (heights_.width - 1) / kBlock + 1;
    const int rows = (heights_.height - 1) / kBlock + 1;
    std::vector<int16_t> own(static_cast<size_t>(blocks_) * static_cast<size_t>(rows));
    const int16_t* from = rises_.data();
    for (int row = 0; row < heights_.height; row++, from += heights_.width) {
        int16_t* const to = own.data() + static_cast<ptrdiff_t>(row / kBlock) * blocks_;
        for (int column = 0; column < heights_.width; column++) to[column / kBlock] = std::max(to[column / kBlock], from[column]);
    }
    most_.assign(own.size(), 0);
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < blocks_; column++) {
            int16_t& most = most_[static_cast<size_t>(row * blocks_ + column)];
            for (int beside_row = std::max(row - 1, 0); beside_row <= std::min(row + 1, rows - 1); beside_row++) {
                for (int beside = std::max(column - 1, 0); beside <= std::min(column + 1, blocks_ - 1); beside++) most = std::max(most, own[static_cast<size_t>(beside_row * blocks_ + beside)]);
            }
        }
    }
}

// From the middle of a place, counted from the corner of the heights
int16_t WindowShade::most_at(float x, float y) const { return most_[static_cast<size_t>(static_cast<int>(y) / kBlock * blocks_ + static_cast<int>(x) / kBlock)]; }

// So far from there that nothing gets as high as the ray on its way: most of the floor lies free, and one look at every block is enough for it.
bool WindowShade::is_free(float x, float y, const Ray& ray, float far) {
    for (float gone = 0; gone < far; gone += kBlock, looked_++) {
        const float at_x = x + ray.across * gone, at_y = y + ray.down * gone;
        if (is_beside(at_x, at_y)) return true;
        if (in_pixels(most_at(at_x, at_y)) > ray.rises * gone) return false;
    }
    return true;
}

// Up to which height the light of that ray does not come there. It gets below what hangs over all that keeps it from there.
float WindowShade::until(float x, float y, const Ray& ray, float far) {
    float most = 0;
    for (float gone = 1; gone < far; looked_++) {
        const float at_x = x + ray.across * gone, at_y = y + ray.down * gone, up = ray.rises * gone, left = 1 - ray.part * gone, over = up + most * left;
        if (is_beside(at_x, at_y)) break;
        if (in_pixels(most_at(at_x, at_y)) <= over) {
            gone += kBlock;
            continue;
        }
        const size_t at = place_at(at_x, at_y);
        const float rise = in_pixels(rises_[at]);
        if (rise > over && (heights_.under.empty() || in_pixels(heights_.under[at]) <= over + kBefore)) most = (rise - up) / left;
        gone++;
    }
    return most;
}

// How high the ray that would arrive there is where it meets the first thing on its way from the window
float WindowShade::ends(float x, float y, const Ray& ray, float far) {
    float most = 0;
    for (float gone = 1; gone < far; looked_++) {
        const float at_x = x + ray.across * gone, at_y = y + ray.down * gone, up = ray.rises * gone;
        if (is_beside(at_x, at_y)) break;
        if (in_pixels(most_at(at_x, at_y)) <= up) {
            gone += kBlock;
            continue;
        }
        const size_t at = place_at(at_x, at_y);
        if (in_pixels(rises_[at]) > up && (heights_.under.empty() || in_pixels(heights_.under[at]) <= up)) most = up;
        gone++;
    }
    return most;
}

void WindowShade::find(const Light& light, int row) {
    const bool is_near = light.lamp_z > 0;
    const float y = static_cast<float>(row) + 0.5f, from_y = heights_.y + y - light.y;
    const float goes_out = light.across * light.out_x + light.down * light.out_y;
    const auto ray_to = [](float across, float down, float rises, float part) {
        const float far = std::max(std::hypot(across, down), 0.001f);
        return Ray{across / far, down / far, rises / far, part / far};
    };
    for (int column = light.left; column < light.right; column++) {
        const float x = static_cast<float>(column) + 0.5f, from_x = heights_.x + x - light.x;
        const float out = from_x * light.out_x + from_y * light.out_y;
        if (out <= light.own) continue;
        // So much of the way to the lamp, or so many pixels of height, are left to the opening. There the ray is at that place of it, and as high as that.
        const float behind = is_near ? (light.x - light.lamp_x) * light.out_x + (light.y - light.lamp_y) * light.out_y : 0;
        const float left = is_near ? out / (out + behind) : out / goes_out, up = is_near ? left * light.lamp_z : left;
        const float way_x = is_near ? light.lamp_x - light.x - from_x : -light.across, way_y = is_near ? light.lamp_y - light.y - from_y : -light.down;
        const float aside = (from_x + way_x * left) * light.along_x + (from_y + way_y * left) * light.along_y;
        if (std::fabs(aside) > light.half || up > light.high + kBeside) continue;
        const auto way_of = [&](float across, float down) {
            return is_near ? ray_to(way_x + across * light.lamp_z, way_y + down * light.lamp_z, light.lamp_z, 1) : ray_to(way_x - across, way_y - down, 1, 0);
        };
        const Ray middle = way_of(0, 0);
        const float far = (out - light.own) / std::max(middle.across * -light.out_x + middle.down * -light.out_y, 0.05f);
        const size_t at = static_cast<size_t>(row) * static_cast<size_t>(heights_.width) + static_cast<size_t>(column);
        // Of two windows whose light goes over a place that counts which comes further down there.
        const uint8_t lowest = static_cast<uint8_t>(std::clamp(light.low - up, 0.0f, 254.0f));
        if (lowest > lowest_[at]) continue;
        lowest_[at] = lowest;
        uint8_t* const to = &points_[at * 4];
        to[0] = 255;
        to[1] = to[2] = 0;
        if (is_free(x, y, middle, far)) continue;
        to[2] = static_cast<uint8_t>(std::lround(255 * std::min(ends(x, y, middle, far) / RoomShade::kRange, 1.0f)));
        float first = RoomShade::kRange, last = 0;
        int dark = 0;
        for (const auto& point : kPoints) {
            const float until_there = until(x + point.x, y + point.y, way_of(point.across * kSoft, point.down * kSoft), far);
            first = std::min(first, until_there);
            last = std::max(last, until_there);
            dark += until_there > 0;
        }
        if (dark == 0) continue;
        const float lit = 1 - static_cast<float>(dark) / kRays, begins = std::min(first / RoomShade::kRange, 1.0f), ends = std::min(last / RoomShade::kRange, 1.0f);
        to[0] = static_cast<uint8_t>(dark == kRays ? std::min(std::ceil(127.5f - 127.5f * begins), 127.0f) : std::round(127.5f + 127.5f * lit));
        to[1] = static_cast<uint8_t>(std::lround(255 * ends));
    }
}

}  // namespace beyond
