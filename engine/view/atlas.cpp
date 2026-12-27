#include "view/atlas.h"

#include <cmath>

namespace beyond {

void Atlas::look_at(double camera_x, double camera_y) {
    // Some of the light is known for 2 x 2 pixels, and always for the same ones. So nothing swims when the camera moves. The margins are even, too.
    constexpr double kTogether = 2;
    x = static_cast<float>(std::floor(camera_x / kTogether) * kTogether - left);
    y = static_cast<float>(std::floor(camera_y / kTogether) * kTogether - top);
    above = {x, y, x + static_cast<float>(part.width), y + static_cast<float>(part.height)};
}

void Atlas::show_beside(const TiltedCamera::Sides& more) {
    // The game's camera needs a part of its margins, too, because it sees more of the floor at the far end of its picture.
    constexpr int kBelow = kHeight - kTop - static_cast<int>(TiltedCamera::kHeight), kSeen = 10, kAcross = 32, kDown = 16;
    constexpr int kWidest = 1024, kFurthest = (kWidest - static_cast<int>(TiltedCamera::kWidth)) / 2;  // Further away it is dark.
    TiltedCamera camera;
    camera.aim(0);
    camera.widen(more);
    beyond = {std::max(-camera.west(), 0.0), std::max(-camera.north(), 0.0), std::max(camera.east() - TiltedCamera::kWidth, 0.0), std::max(camera.floor() - TiltedCamera::kHeight, 0.0)};
    const auto margin = [](double seen, int least) { return least + 2 * static_cast<int>(std::ceil(std::max(seen, 0.0) / 2)); };
    const auto aside = [&](double seen) { return std::min(margin(seen - kSeen, kLeft), kFurthest); };
    left = aside(beyond.left);
    const int right = aside(beyond.right), below = margin(beyond.bottom, kBelow);
    top = std::min(margin(beyond.top, kTop), kWidest - static_cast<int>(TiltedCamera::kHeight) - below);
    const auto whole = [](int size, int step) { return (size + step - 1) / step * step; };
    part.width = std::min(whole(left + static_cast<int>(TiltedCamera::kWidth) + right, kAcross), kWidest);
    part.height = std::min(whole(top + static_cast<int>(TiltedCamera::kHeight) + below, kDown), kWidest);
    columns = 2 * part.width > kCanvasWidth ? 2 : kColumns;
    light = part;
}

}  // namespace beyond
