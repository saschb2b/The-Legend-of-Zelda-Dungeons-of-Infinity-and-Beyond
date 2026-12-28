#include "view/draught.h"

#include <algorithm>
#include <cmath>

#include "view/wall_frame.h"

namespace beyond {

// It goes to that place from all sides, so each flame leans its own way: further than it ever goes by itself, or nobody would notice.
float Draught::lean_at(double at_x, double at_y) const {
    constexpr float kFar = 104, kSoft = 72, kMost = 0.5f;
    if (air == 0) return 0;
    const float across = x - static_cast<float>(at_x), far = std::hypot(across, y - static_cast<float>(at_y));
    const float near = std::clamp((kFar - far) / kSoft, 0.0f, 1.0f);
    return air * kMost * across / std::max(far, 8.0f) * near * near * (3 - 2 * near);
}

bool Draught::is_behind(const WallFrame& hung) const {
    constexpr double kClose = 16;
    if (air == 0) return false;
    const WallFrame::Place foot = hung.at(hung.wide() / 2, hung.tall(), 0);
    return std::hypot(foot.x - static_cast<double>(x), foot.y - static_cast<double>(y)) < kClose;
}

Matrix Draught::stir(const WallFrame& hung, float time) const {
    constexpr float kFast = 0.13f;
    constexpr double kAside = 3.2, kInto = 0.9;  // pixels
    const double middle = hung.wide() / 2, aside = kAside * static_cast<double>(std::fabs(air) * std::sin(time * kFast)), out = -kInto * static_cast<double>(air);
    const WallFrame::Place top = hung.at(middle, 0, 0), foot = hung.at(middle, hung.tall(), 0), along = hung.way(1, 0, 0), away = hung.way(0, 0, 1);
    const double down[] = {foot.x - top.x, foot.y - top.y, foot.z - top.z}, from[] = {top.x, top.y, top.z};
    const double to[] = {along.x * aside + away.x * out, along.y * aside + away.y * out, along.z * aside + away.z * out};
    const double size = down[0] * down[0] + down[1] * down[1] + down[2] * down[2];
    Matrix matrix;
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            const double part = down[row] * to[column] / size;
            matrix.at[row * 4 + column] += static_cast<float>(part);
            matrix.at[12 + column] -= static_cast<float>(part * from[row]);
        }
    }
    return matrix;
}

}  // namespace beyond
