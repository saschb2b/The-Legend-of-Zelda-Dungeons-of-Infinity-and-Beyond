#include "view/water_near.h"

#include <algorithm>
#include <cmath>

#include "view/stage.h"

namespace beyond {

float WaterNear::Map::cell(int column, int row) const {
    return much[static_cast<size_t>(std::clamp(row, 0, rows - 1) * columns + std::clamp(column, 0, columns - 1))];
}

const WaterNear::Map& WaterNear::map_of(const RoomModel& room) {
    constexpr size_t kMost = 8;
    const auto found = std::find_if(maps_.begin(), maps_.end(), [&](const Map& map) { return map.serial == room.serial; });
    if (found != maps_.end()) return *found;
    if (maps_.size() >= kMost) maps_.erase(maps_.begin());
    Map map{room.serial, room.left, room.top, static_cast<int>(std::ceil((room.right - room.left) / kCell)), static_cast<int>(std::ceil((room.bottom - room.top) / kCell)), {}};
    map.columns = std::max(map.columns, 1);
    map.rows = std::max(map.rows, 1);
    for (int at = 0; at < map.columns * map.rows; at++) {
        map.much.push_back(rooms_.has_liquid(map.left + (at % map.columns + 0.5) * kCell, map.top + (at / map.columns + 0.5) * kCell) ? 1.0f : 0.0f);
    }
    // Every time its edge gets softer by one cell.
    constexpr int kTimes = 3;
    for (int time = 0; time < kTimes; time++) {
        for (const bool down : {false, true}) {
            const Map before = map;
            for (int at = 0; at < map.columns * map.rows; at++) {
                const int column = at % map.columns, row = at / map.columns;
                map.much[static_cast<size_t>(at)] = (before.cell(column - !down, row - down) + 2 * before.cell(column, row) + before.cell(column + !down, row + down)) / 4;
            }
        }
    }
    maps_.push_back(std::move(map));
    return maps_.back();
}

float WaterNear::at(double x, double y) {
    const RoomModel* const room = rooms_.room_at(x, y);
    if (!room) return 0;
    const Map& map = map_of(*room);
    const double across = (x - map.left) / kCell - 0.5, down = (y - map.top) / kCell - 0.5;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const float right = static_cast<float>(across - column), low = static_cast<float>(down - row);
    constexpr float kMore = 1.35f;  // a river is narrower than its mist
    return std::min(kMore * mix(mix(map.cell(column, row), map.cell(column + 1, row), right), mix(map.cell(column, row + 1), map.cell(column + 1, row + 1), right), low), 1.0f);
}

}  // namespace beyond
