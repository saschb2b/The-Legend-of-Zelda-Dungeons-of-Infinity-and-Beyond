#include "view/valley.h"

#include <algorithm>
#include <cmath>

#include "view/kept_floor.h"

namespace beyond {

namespace {

constexpr double kMiddle = (KeptFloor::kLeft + KeptFloor::kRight) / 2;
constexpr double kLeft = KeptFloor::kLeft - kRim * kTile, kRight = KeptFloor::kRight + kRim * kTile;  // so far the rooms' ground reaches

double smooth(double low, double high, double at) {
    const double part = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

double Valley::ground(double x, double y) {
    const double aside = std::max(kLeft - x, x - kRight);
    if (aside <= 0) return 0;
    const double waves = 7 * std::sin(x * 0.041 + 1.3 * std::sin(y * 0.017)) + 6 * std::sin(y * 0.029 + x * 0.013);
    return 8 * smooth(0, 50, aside) + 60 * smooth(30, 220, aside) + 130 * smooth(180, 700, aside) + waves * smooth(60, 200, aside);
}

double Valley::wall_line(double x) { return x < kMiddle ? KeptFloor::kWestLine : KeptFloor::kEastLine; }

double Valley::tree_size(double x, double y) {
    constexpr double kNear = 740, kBeside = 50, kYoung = 0.86;
    return y < kNear && std::fabs(x - KeptFloor::kWallX) < kBeside ? kYoung : 1;
}

double Valley::mist(double x, double y) {
    const double far = 1 - smooth(720, 1460, y), dry = smooth(24, 140, std::hypot(x - KeptFloor::kWallX, (y - KeptFloor::kWallY) * 0.6));
    return (0.10 + 0.90 * far * far) * (0.12 + 0.88 * dry) * (1 - smooth(1460, 1680, y));
}

double Valley::haze(double x, double y) {
    constexpr double kAtWall = 0.22, kSpreads = 280;
    const double from_wall = std::clamp((y - wall_line(x)) / kSpreads, 0.0, 1.0);
    return mist(x, y) * (kAtWall + (1 - kAtWall) * from_wall * from_wall);
}

double Valley::fog(double x, double y) {
    // Nothing of it hangs before the cracked place, which is what one has to see from far away.
    const double before = (1 - smooth(16, 84, std::fabs(x - KeptFloor::kWallX))) * (1 - smooth(860, 1000, y));
    return mist(x, y) * (1 - smooth(kFoggy - 100, kFoggy, std::fabs(x - kMiddle))) * (1 - 0.9 * before);
}

double Valley::seen_past(const std::vector<Crown>& crowns, const TiltedCamera& camera, double x, double y, double z, double far_away) {
    constexpr double kNear = 300, kFar = 700;
    const TiltedCamera::Way eye = camera.eye();
    const double way_x = x - eye.x, way_y = y - eye.y, way_z = z - eye.z, long_ = std::sqrt(way_x * way_x + way_y * way_y + way_z * way_z);
    double seen = 1;
    for (const Crown& crown : crowns) {
        if (crown.inside > 0) continue;
        const double to_x = crown.x - eye.x, to_y = crown.y - eye.y, to_z = crown.z - eye.z, at = (to_x * way_x + to_y * way_y + to_z * way_z) / long_;
        if (at <= 0 || at >= long_) continue;
        const double aside = std::sqrt(std::max(to_x * to_x + to_y * to_y + to_z * to_z - at * at, 0.0)) / crown.wide;
        seen *= 1 - (1 - smooth(0.9, 1.25, aside)) * (1 - (1 - far_away) * smooth(kNear, kFar, at));
    }
    return seen;
}

// --- For the rain ----------------------------------------------------------------------------------------------------

Cover Valley::seen(const std::vector<Crown>& crowns, const TiltedCamera& camera, double across, double down) {
    // The way from the eye through that place of the picture
    const TiltedCamera::Way eye = camera.eye();
    const TiltedCamera::Point lens = camera.lens();
    const double right = (across - lens.x) / camera.focal(), below = (down - lens.y) / camera.focal();
    const double south = below * camera.cosine() - camera.sine(), up = -camera.cosine() - below * camera.sine();
    const double length = right * right + south * south + up * up;
    const Crown* nearest = nullptr;
    double far = 1e9;
    for (size_t i = 0; i < crowns.size(); i++) {
        const Crown& crown = crowns[i];
        const double x = crown.x - eye.x, y = crown.y - eye.y, z = crown.z - eye.z, at = (x * right + y * south + z * up) / length;
        if (at <= 0 || x * x + y * y + z * z - at * at * length > crown.wide * crown.wide) {
            i += static_cast<size_t>(crown.inside);
        } else if (crown.inside == 0 && at < far) {
            nearest = &crown;
            far = at;
        }
    }
    const auto place = [&](Cover::On on, double at) {
        return Cover{on, static_cast<float>(eye.x + right * at), static_cast<float>(eye.y + south * at), static_cast<float>(eye.z + up * at)};
    };
    if (nearest) return place(Cover::kLeaves, far - nearest->wide * 0.7);
    if (up >= 0) return {};
    // Step by step to the ground, which rises at both sides
    constexpr int kSteps = 12;
    constexpr double kPart = 0.75;
    double at = -eye.z / up;
    for (int i = 0, near = 0; i < kSteps && !near; i++) {
        const double way = (ground(eye.x + right * at, eye.y + south * at) - eye.z) / up - at;
        at += way * kPart;
        near = std::fabs(way) < 1;
    }
    const double x = eye.x + right * at, y = eye.y + south * at, z = eye.z + up * at;
    // The way over the wall never meets the ground, and that search ends anywhere if the slopes are as high as the eye.
    if (at <= 0 || y < wall_line(x) || std::fabs(ground(x, y) - z) > 2) return {};
    return place(std::fabs(x - 888) < 26 ? Cover::kEarth : Cover::kGrass, at);
}

Cover Valley::rim(const std::vector<Crown>& crowns, double which, double around) {
    constexpr double kNear = 230, kFrom = 1150;
    if (crowns.empty()) return {};
    const Crown* const picked = &crowns[static_cast<size_t>(which * static_cast<double>(crowns.size()))];
    const Crown& crown = picked->inside > 0 ? picked[1] : *picked;
    if (std::fabs(crown.x - kMiddle) > kNear || crown.y < kFrom) return {};
    const double turn = around * 6.283185307, wide = crown.wide * 0.95;
    return {Cover::kLeaves, static_cast<float>(crown.x + wide * std::cos(turn)), static_cast<float>(crown.y + wide * std::sin(turn)), crown.z};
}

}  // namespace beyond
