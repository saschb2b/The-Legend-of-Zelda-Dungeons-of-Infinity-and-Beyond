#include "view/sunlight.h"

#include <algorithm>
#include <cmath>

#include "view/leaf_shade.h"
#include "view/openings.h"
#include "view/lake_life.h"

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

// All that is in the way of it, or the nearest ones to a place
void find_walls(Sunlight& light, const RoomWindows& windows, float x, float y) {
    std::vector<LightWall> walls = windows.walls;
    if (walls.size() > static_cast<size_t>(Sunlight::kWalls)) {
        const auto away = [&](const LightWall& wall) { return std::hypot(x - std::clamp(x, wall.left, wall.right), y - std::clamp(y, wall.top, wall.bottom)); };
        std::stable_sort(walls.begin(), walls.end(), [&](const LightWall& one, const LightWall& other) { return away(one) < away(other); });
        walls.resize(static_cast<size_t>(Sunlight::kWalls));
    }
    std::copy(walls.begin(), walls.end(), light.walls);
    light.standing = static_cast<int>(walls.size());
}

// Those that share the way of this light, the nearest ones to a place first
void find_panes(Sunlight& light, const RoomWindows& windows, bool below, float x, float y) {
    float far[Sunlight::kMost] = {};
    for (const RoomWindow& window : windows.all) {
        if (!window.sunny || windows.is_below(window) != below) continue;
        light.style = window.style;
        const bool north = window.side == WallFrame::kNorth;
        const float across = window.style == RoomWindow::kStained && window.side == WallFrame::kEast ? -light.across : light.across;
        if (window.pitch > 0) {
            const float at = static_cast<float>(north ? window.middle.x : window.middle.y), wall = static_cast<float>(north ? window.middle.y : window.middle.x);
            if (!light.rows.empty()) {
                Sunlight::Row& last = light.rows.back();
                if (window.side == last.side && wall == last.wall && std::fabs(last.pitch - window.pitch) < 0.01f &&
                    std::fabs(last.first + last.pitch * static_cast<float>(last.count) - at) < 0.01f) last.count++;
                else light.rows.push_back({window.side, wall, at, window.pitch, 1});
            } else light.rows.push_back({window.side, wall, at, window.pitch, 1});
        }
        const Sunlight::Pane pane = window.pitch > 0 && !north ? pane_of(window, window.side == WallFrame::kWest ? light.down : -light.down, light.across)
                                                              : pane_of(window, across, light.down);
        const float away = std::hypot(pane.x - x, pane.y - y);
        int place = light.count;
        while (place > 0 && far[place - 1] > away) place--;
        if (place >= Sunlight::kMost) continue;
        light.count = std::min(light.count + 1, Sunlight::kMost);
        for (int after = light.count - 1; after > place; after--) light.panes[after] = light.panes[after - 1], far[after] = far[after - 1];
        light.panes[place] = pane;
        far[place] = away;
    }
    if (light.has_sun()) find_walls(light, windows, x, y);
}

}  // namespace

float Sunlight::through(float at_x, float at_y, float at_z) const {
    constexpr float kSoft = 2.5f, kBars = 0.85f;
    if (count && !rows.empty()) {
        const Opening& opening = *opening_of(style);
        const float span = 2 * opening.shape.half + 2;
        float lit = 0;
        for (const Row& row : rows) {
            const bool north = row.side == WallFrame::kNorth;
            const float fallen = ((north ? at_y : at_x) - row.wall) * (row.side == WallFrame::kEast ? -1 : 1) / down;
            if (fallen < 0) continue;
            const float along = (north ? at_x : at_y) - across * fallen;
            const float axis = row.first + row.pitch * std::clamp(std::round((along - row.first) / row.pitch), 0.0f, static_cast<float>(row.count - 1));
            const float away = std::fabs(along - axis) * span / row.pitch, below = panes[0].z - at_z - fallen;
            const float inside = smooth(0.5f - opening.outside_of(away, below) / (2 * kSoft));
            const float day = side == row.side ? 1 - shadow * (1 - smooth((std::fabs(axis - fish) - 61) / 24)) : 1;
            float past = 1;
            const float dx = north ? across : row.side == WallFrame::kEast ? -down : down;
            for (int wall = 0; wall < standing; wall++) past *= walls[wall].past(at_x, at_y, at_z, dx, north ? down : across);
            lit += kBars * inside * day * past * LakeLife::clear(axis);
        }
        return std::min(lit, 1.0f);
    }
    const RoomWindow::Shape& shape = shape_of(style);
    const Opening* const opening = opening_of(style);
    float most = 0;
    for (int i = 0; i < count; i++) {
        const Pane& pane = panes[i];
        const float way_x = at_x + (style == RoomWindow::kStained && pane.window.side == WallFrame::kEast ? -across : across) * at_z - pane.x, way_y = at_y + down * at_z - pane.y;
        const float aside = way_x * pane.turn[0] + way_y * pane.turn[1], below = way_x * pane.turn[2] + way_y * pane.turn[3], fallen = pane.z + below * pane.rise - at_z;
        if (fallen < 0) continue;
        float past = 1;
        for (int wall = 0; wall < standing; wall++) {
            const RoomWindow::Way& middle = pane.window.middle;
            const float grown = 1 + near * (pane.z - at_z), falls_x = (across + near * (at_x - static_cast<float>(middle.x))) / grown, falls_y = (down + near * (at_y - static_cast<float>(middle.y))) / grown;
            past *= walls[wall].past(at_x, at_y, at_z, falls_x, falls_y);
        }
        if (opening) {
            const float grown = 1 + near * fallen, inside = std::clamp(0.5f - opening->outside_of(aside / grown, below / grown) * grown / (2 * kSoft), 0.0f, 1.0f);
            const float kept = 1 - shade_of_crown(leaf_field_of(*this, pane.window, 0), at_x + across * at_z, at_y + down * at_z);
            most = std::max(most, pane.daylight * kBars * past * inside * kept * std::max(1 - opening->light.fades * fallen / 100, 0.0f));
            continue;
        }
        if (RoomWindow::has_leaves(style)) {
            // Between the leaves
            most = std::max(most, 0.6f * past * smooth(1.2f - std::hypot(aside / shape.half, below / shape.tall)));
            continue;
        }
        const float inside = std::min(shape.half - std::fabs(aside), shape.tall - std::fabs(below));
        most = std::max(most, pane.daylight * kBars * past * smooth(0.5f + inside / (2 * kSoft)));
    }
    return most;
}

// What comes from close behind an opening spreads, so whoever stands beside its middle throws a shadow further to that side.
Sunlight::Way Sunlight::way_to(float at_x, float at_y, float at_z, float half, float high) const {
    const RoomWindow::Shape& shape = shape_of(style);
    float least = 1;  // so far outside of its picture, in pixels of the window
    Way way;
    for (int i = 0; i < count; i++) {
        const Pane& pane = panes[i];
        for (const float part : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
            const float up = at_z + high * part, way_x = at_x + across * up - pane.x, way_y = at_y + down * up - pane.y;
            const float aside = way_x * pane.turn[0] + way_y * pane.turn[1], below = way_x * pane.turn[2] + way_y * pane.turn[3], fallen = pane.z + below * pane.rise - up;
            if (fallen < 0) continue;
            const float grown = 1 + near * fallen, outside = std::max((std::fabs(aside) - half) / grown - shape.half, (std::fabs(below) - high / 8) / grown - shape.tall);
            if (outside >= least) continue;
            least = outside;
            way = {across, down, true};
            if (near <= 0) return way;
            const float lamp_x = static_cast<float>(pane.window.middle.x) - across / near, lamp_y = static_cast<float>(pane.window.middle.y) - down / near, over = pane.z + 1 / near - at_z - 0.7f * high;
            if (over > 1) way.across = (at_x - lamp_x) / over, way.down = (at_y - lamp_y) / over;
        }
    }
    return way;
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
    light.near = windows.near;
    light.wide = (room.right - room.left) * kBeyond;
    light.tall = (room.bottom - room.top) * kBeyond;
    light.x = (room.left + room.right) / 2;
    light.y = (room.top + room.bottom) / 2 + kBelow;
    light.pool = pool;
    find_panes(light, windows, false, x, y);
    return light;
}

Sunlight sunlight_below(const RoomWindows& windows, float x, float y) {
    Sunlight light;
    if (!windows.below.is_there()) return light;
    light.across = windows.below.across;
    light.down = windows.below.down;
    find_panes(light, windows, true, x, y);
    return light;
}

}  // namespace beyond
