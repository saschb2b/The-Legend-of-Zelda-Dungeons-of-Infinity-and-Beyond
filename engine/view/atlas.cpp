#include "view/atlas.h"

#include <cmath>

namespace beyond {

namespace {
// Some of the light is known for 2 x 2 pixels, and always for the same ones. So nothing swims when the camera moves.
float together(double at) { return 2 * static_cast<float>(std::floor(at / 2)); }

// Where a side of it begins that is so long. What does not fit goes with the player, in large steps, because what has been drawn finely lasts as long as
// this stays (structure.h).
float begin_of(float from, float to, double at, float last, int length, int before, int after) {
    constexpr float kStep = 64, kLeast = 260;
    const float first = from - static_cast<float>(before), end = to + static_cast<float>(after) - static_cast<float>(length);
    if (end <= first) return together((static_cast<double>(first) + static_cast<double>(end)) / 2);
    const float ahead = static_cast<float>(at) - last;
    if (last >= first && last <= end && (ahead > kLeast || last <= first) && (ahead < static_cast<float>(length) - kLeast || last >= end)) return last;
    return together(static_cast<double>(std::clamp(std::round((static_cast<float>(at) - static_cast<float>(length) / 2) / kStep) * kStep, first, end)));
}
}  // namespace

void Atlas::look_at(double camera_x, double camera_y) {
    x = together(camera_x) - static_cast<float>(left);
    y = together(camera_y) - static_cast<float>(top);
    above = {x, y, x + static_cast<float>(part.width), y + static_cast<float>(part.height)};
}

void Atlas::show(const Rectangle& room, double at_x, double at_y) {
    x = begin_of(room.left, room.right, at_x, x, part.width, kLeft, kLeft);
    y = begin_of(room.top, room.bottom, at_y, y, part.height, kTop, kTop);
    above = {x, y, x + static_cast<float>(part.width), y + static_cast<float>(part.height)};
    see_all();
}

// In steps, because the maps of the game keep the tiles that they have shown (TileMap).
void Atlas::see(const Rectangle& in_room) {
    constexpr float kStep = 32;
    const auto from = [](float at, int most) { return std::clamp(static_cast<int>(std::floor(at / kStep) * kStep), 0, most - 1); };
    const auto to = [](float at, int most) { return std::clamp(static_cast<int>(std::ceil(at / kStep) * kStep), 1, most); };
    drawn.x = from(in_room.left - x, part.width), drawn.y = from(in_room.top - y, part.height);
    drawn.width = std::max(to(in_room.right - x, part.width) - drawn.x, 1), drawn.height = std::max(to(in_room.bottom - y, part.height) - drawn.y, 1);
}

void Atlas::show_around(const Size& size) {
    is_around = true;
    beyond = {};
    left = kLeft;
    top = kTop;
    columns = kColumns;
    part = light = size;
}

void Atlas::show_beside(const TiltedCamera::Sides& more) {
    // The game's camera needs a part of its margins, too, because it sees more of the floor at the far end of its picture.
    constexpr int kBelow = kHeight - kTop - static_cast<int>(TiltedCamera::kHeight), kSeen = 10, kAcross = 32, kDown = 16;
    constexpr int kWidest = 1024, kFurthest = (kWidest - static_cast<int>(TiltedCamera::kWidth)) / 2;  // Further away it is dark.
    is_around = false;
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

// Of the lower floor one sees more than of what lies higher, so that says it for both.
Area FloorPair::seen(const TiltedCamera& camera, const Rectangle& all, const Area& there, float more) {
    const Rectangle floor = camera.floor_seen(kLowerFloor, all);
    const float across = static_cast<float>(there.width) / (all.right - all.left), down = static_cast<float>(there.height) / (all.bottom - all.top);
    const auto from = [&](float at, float first, float part) { return std::max(static_cast<int>(std::floor((at - more - first) * part)), 0); };
    const auto to = [&](float at, float first, float part, int most) { return std::min(static_cast<int>(std::ceil((at + more - first) * part)), most); };
    const int left = from(floor.left, all.left, across), top = from(floor.top, all.top, down);
    const int right = to(floor.right, all.left, across, there.width), bottom = to(floor.bottom, all.top, down, there.height);
    return {there.x + left, there.y + top, std::max(right - left, 1), std::max(bottom - top, 1)};
}

}  // namespace beyond
