#include "view/sunlight.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

float smooth(float part) {
    part = std::clamp(part, 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

Sunlight::Pane pane_of(const RoomWindow& window, float across, float down) {
    const auto on_floor = [&](const RoomWindow::Way& way, double& x, double& y) {
        x = way.x + across * way.z;
        y = way.y + down * way.z;
    };
    double middle_x = 0, middle_y = 0, along_x = 0, along_y = 0, down_x = 0, down_y = 0;
    on_floor(window.middle, middle_x, middle_y);
    on_floor(window.along, along_x, along_y);
    on_floor(window.down, down_x, down_y);
    Sunlight::Pane pane;
    pane.x = static_cast<float>(middle_x);
    pane.y = static_cast<float>(middle_y);
    pane.z = static_cast<float>(window.middle.z);
    pane.rise = static_cast<float>(window.down.z);
    const double size = along_x * down_y - along_y * down_x, part = std::abs(size) < 0.01 ? 0 : 1 / size;
    pane.turn[0] = static_cast<float>(down_y * part);
    pane.turn[1] = static_cast<float>(-down_x * part);
    pane.turn[2] = static_cast<float>(-along_y * part);
    pane.turn[3] = static_cast<float>(along_x * part);
    pane.window = window;
    return pane;
}

}  // namespace

float Sunlight::through(float at_x, float at_y, float at_z) const {
    constexpr float kSoft = 2.5f, kBars = 0.85f;
    const RoomWindow::Shape& shape = shape_of(style);
    float most = 0;
    for (int i = 0; i < count; i++) {
        const Pane& pane = panes[i];
        const float way_x = at_x + across * at_z - pane.x, way_y = at_y + down * at_z - pane.y;
        const float aside = way_x * pane.turn[0] + way_y * pane.turn[1], below = way_x * pane.turn[2] + way_y * pane.turn[3];
        if (pane.z + below * pane.rise < at_z) continue;
        if (RoomWindow::has_leaves(style)) {
            // Between the leaves
            most = std::max(most, 0.6f * smooth(1.2f - std::hypot(aside / shape.half, below / shape.tall)));
            continue;
        }
        const float inside = std::min(shape.half - std::fabs(aside), shape.tall - std::fabs(below));
        most = std::max(most, kBars * smooth(0.5f + inside / (2 * kSoft)));
    }
    return most;
}

float Sunlight::broad(float at_x, float at_y) const {
    if (wide <= 0) return 1;
    const float part_x = (at_x - x) / wide, part_y = (at_y - y) / tall;
    return pool * smooth(1 - part_x * part_x - part_y * part_y);
}

Sunlight sunlight_of(const RoomWindows& windows, const Rectangle& room, float pool, float x, float y) {
    constexpr float kBeyond = 0.56f, kBelow = 6;  // the walls in the north stand in the picture, those in the south do not
    Sunlight light;
    light.across = windows.across;
    light.down = windows.down;
    light.wide = (room.right - room.left) * kBeyond;
    light.tall = (room.bottom - room.top) * kBeyond;
    light.x = (room.left + room.right) / 2;
    light.y = (room.top + room.bottom) / 2 + kBelow;
    light.pool = pool;
    float far[Sunlight::kMost] = {};
    for (const RoomWindow& window : windows.all) {
        if (!window.sunny) continue;
        light.style = window.style;
        const Sunlight::Pane pane = pane_of(window, light.across, light.down);
        const float away = std::hypot(pane.x - x, pane.y - y);
        int place = light.count;
        while (place > 0 && far[place - 1] > away) place--;
        if (place >= Sunlight::kMost) continue;
        light.count = std::min(light.count + 1, Sunlight::kMost);
        for (int after = light.count - 1; after > place; after--) light.panes[after] = light.panes[after - 1], far[after] = far[after - 1];
        light.panes[place] = pane;
        far[place] = away;
    }
    return light;
}

}  // namespace beyond
