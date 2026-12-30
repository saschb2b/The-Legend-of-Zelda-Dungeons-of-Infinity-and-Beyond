#include "view/near_walls.h"

#include <algorithm>
#include <cmath>

#include "view/closed_walls.h"
#include "view/rooms.h"

namespace beyond {

NearWalls::NearWalls(const TiltedCamera& camera, double x, double y) {
    // An eye right behind a wall leans that back (leaning.h), and then its stones lie where one would see what is outside.
    constexpr double kClimbs = 66, kOver = 112, kLeft = 56, kBegins = 10, kLong = 50;
    const TiltedCamera::Way ahead = camera.ahead();
    const double climbed = std::clamp((static_cast<double>(camera.eye().z) - kClimbs) / (kOver - kClimbs), 0.0, 1.0), sinks = climbed * climbed * (3 - 2 * climbed) * (1 - camera.leaning().most_above());
    const double along_x = static_cast<double>(ahead.x) / kLong, along_y = static_cast<double>(ahead.y) / kLong;
    across = static_cast<float>(along_x);
    down = static_cast<float>(along_y);
    off = static_cast<float>(-(x * along_x + y * along_y) - kBegins / kLong);
    low = static_cast<float>(ClosedWalls::kNight + (kLeft - ClosedWalls::kNight) * sinks);
}

double NearWalls::ends_at(double x, double y) const {
    const double further = std::clamp(x * static_cast<double>(across) + y * static_cast<double>(down) + static_cast<double>(off), 0.0, 1.0);
    return static_cast<double>(low) + (ClosedWalls::kNight - static_cast<double>(low)) * further;
}

NearWalls::Stone NearWalls::stone_at(const RoomModels& rooms, double x, double y) {
    const RoomModel* const room = rooms.room_at(x, y);
    if (!room || !room->relief.closed || room->grid.cells.empty()) return kNone;
    const CellGrid& grid = room->grid;
    const int column = static_cast<int>(std::floor((x - grid.x) / kTile)), row = static_cast<int>(std::floor((y - grid.y) / kTile));
    if (!grid.has(column, row)) return kNone;
    const uint16_t cell = grid.cell(column, row);
    if (cell & kCellWay) return kNone;
    return cell & (kCellWall | kCellRoof) || (cell & kCellUnder && room->relief.tall) ? kWall : cell & kCellUnder ? kLedge : kNone;
}

}  // namespace beyond
