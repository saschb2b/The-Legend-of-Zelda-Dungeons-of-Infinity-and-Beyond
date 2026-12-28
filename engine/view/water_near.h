// How close water is to a place of the village: mist lies there first (fog.h). It is worked out once for every room.
#pragma once

#include <vector>

#include "view/rooms.h"

namespace beyond {

class WaterNear {
public:
    explicit WaterNear(const RoomModels& rooms) : rooms_(rooms) {}

    float at(double x, double y);  // from 0, far away from any, to 1 in its middle

private:
    static constexpr double kCell = 16;
    struct Map {
        int serial = 0;  // of the model of its room
        double left = 0, top = 0;
        int columns = 0, rows = 0;
        std::vector<float> much;  // in the middle of every cell
        float cell(int column, int row) const;
    };
    const Map& map_of(const RoomModel& room);

    const RoomModels& rooms_;
    std::vector<Map> maps_;
};

}  // namespace beyond
