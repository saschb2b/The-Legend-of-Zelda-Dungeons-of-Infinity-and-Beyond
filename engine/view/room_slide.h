// Two fixed eyes, one for each end of a walk through a door. The floor pictures are still laid once, around the moving
// corner of the game's view. Only the last drawing needs the two eyes, each on its side of the dividing wall.
#pragma once

#include <algorithm>
#include <cmath>

#include "draw/graphics.h"
#include "view/camera.h"

namespace beyond {

struct RoomSlide {
    double left = 0, top = 0, across = 0, down = 0;  // start and length of the walk in the game's room
    bool fades = false;

    bool moves() const { return across != 0 || down != 0; }
    static double ease(double t) { return t * t * (3 - 2 * t); }

    static RoomSlide through(double x, double y, double end_x, double end_y, bool fades) {
        const double dx = end_x - x, dy = end_y - y;
        if (dx == 0 && dy == 0) return {};
        if (std::fabs(dx) > std::fabs(dy)) {
            const double width = std::copysign(TiltedCamera::kWidth, dx);
            return {end_x - width, y, width, 0, fades};
        }
        // The game walks another tile through the wall. The two pictures have no space between them.
        const double height = std::copysign(240.0, dy);
        return {x, end_y - height, 0, height, fades};
    }

    bool enters(double x, double y) const {
        // Each end of a door is in a wall. Halfway through, what moves there belongs to the other room.
        if (across != 0) return across > 0 ? x >= left + across : x < left;
        return down > 0 ? y >= top + down : y < top;
    }

    double part(double x, double y) const { return std::clamp(across != 0 ? (x - left) / across : (y - top) / down, 0.0, 1.0); }

    // Keep the walk's own clock, even through an open door where he goes twice as fast.
    double darkness(double t, double speed, double early) const {
        const double step = (t - 0.5) * std::fabs(across + down) / speed - early;
        return std::clamp(std::min((step + 10) / 9, (13 - step) / 12), 0.0, 1.0);
    }

    TiltedCamera eye(TiltedCamera camera, bool next, double gone, double rim) const {
        camera.look_at(left + (next ? across : 0), top + (next ? down : 0));
        camera.aim(rim);
        const double by = fades ? 0 : (next ? 1 : 0) - gone;
        camera.slide(across * by, std::copysign(TiltedCamera::kHeight, down) * (down != 0 ? by : 0));
        return camera;
    }

    // The wall crosses the whole window, even where it shows more than the stage.
    Area clip(int width, int height, bool next, double gone) const {
        const bool first = (across + down > 0) != next;
        const double edge = across + down > 0 ? 1 - gone : gone;
        const int length = across != 0 ? width : height, cut = static_cast<int>(std::lround(length * edge));
        const int start = first ? 0 : cut, size = first ? cut : length - cut;
        return across != 0 ? Area{start, 0, size, height} : Area{0, start, width, size};
    }
};

}  // namespace beyond
