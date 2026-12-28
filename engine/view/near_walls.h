// How high the walls of a closed room are for the eye behind the player. They go up until the dark swallows them (closed_walls.h). But those beside an eye that
// has climbed high over him would hide the room, so they end lower then. What is further on than he is stays as it is.
#pragma once

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/leaning.h"

namespace beyond {

class RoomModels;

struct NearWalls {
    enum Stone { kNone, kLedge, kWall };  // what stands at a place: nothing, the edge of the upper floor, or a wall that goes on up

    float across = 0, down = 0, off = 0;  // together with a place: whether that is near (0) or further away than he is (1)
    float low = 0;                        // where the near ones end

    NearWalls(const TiltedCamera& camera, double x, double y);  // for an eye that goes around this place
    double ends_at(double x, double y) const;

    // Whether stone is between that eye and what is so high at a place. A wall hides only what is behind its face: one that the eye stands behind, or over, is
    // not there for it (Scene::is_before).
    template <typename StoneAt>
    bool hide(const TiltedCamera::Way& eye, const Leaning& leaning, double x, double y, double z, StoneAt&& stone_at) const;
    static Stone stone_at(const RoomModels& rooms, double x, double y);
};

template <typename StoneAt>
bool NearWalls::hide(const TiltedCamera::Way& eye, const Leaning& leaning, double x, double y, double z, StoneAt&& stone_at) const {
    constexpr double kBegins = 6, kStep = 4;
    const double to_x = static_cast<double>(eye.x) - x, to_y = static_cast<double>(eye.y) - y, rises = static_cast<double>(eye.z) - z, far = std::hypot(to_x, to_y);
    bool is_inside = false;
    for (double way = kBegins; way < far + kStep; way += kStep) {
        const double part = std::min(way / far, 1.0), at_x = x + to_x * part, at_y = y + to_y * part, high = z + rises * part;
        const Stone stone = stone_at(at_x, at_y);
        // One that leans back for the eye is behind that.
        const double past = leaning.much > 0 ? leaning.beyond(at_x, at_y) : 0;
        const bool is_open = stone == kNone || (past > 0 && past <= leaning.back(high));
        if (is_open ? is_inside : stone == kLedge && high < 0) return true;
        is_inside = !is_open && stone == kWall && high < ends_at(at_x, at_y);
    }
    return false;
}

}  // namespace beyond
