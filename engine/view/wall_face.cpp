#include "view/wall_face.h"

#include <cmath>

#include "view/things.h"

namespace beyond {

bool stand_on(const RoomModels& rooms, Particle& place) {
    constexpr double kFlat = 0.5;
    const RoomModel* const room = rooms.room_at(place.x, place.y);
    if (!room || rooms.is_wall(place.x, place.y) || (!rooms.has_floor(place.x, place.y) && !rooms.has_liquid(place.x, place.y))) return false;
    place.depth.low = rooms.is_low(place.x, place.y);
    place.depth.tall = place.depth.low && room->relief.tall;
    place.depth.level = place.depth.low ? kLevelLower : kLevelUpper;
    const double floor = place.depth.low ? kLowerFloor : 0;
    place.z = place.under = static_cast<float>(floor);
    return rooms.height_at(place.x, place.y, place.depth.low) <= floor + kFlat;
}

bool WallFace::find(const RoomModels& rooms, const Particle& from, int across, int down, WallFace& face) {
    constexpr int kFar = 280, kDeepest = 110;
    constexpr float kLowest = 18;
    face = {from, across, down, 0, 0};
    Particle& foot = face.foot;
    if (!stand_on(rooms, foot)) return false;
    const float way_x = static_cast<float>(across), way_y = static_cast<float>(down);
    for (int i = 0;; i++) {
        Particle next = foot;
        next.x += way_x;
        next.y += way_y;
        if (i == kFar || !rooms.room_at(next.x, next.y)) return false;
        if (!stand_on(rooms, next)) break;
        foot = next;
    }
    // The flat picture shows the wall much deeper than it stands here, so its places are asked for one after the other.
    Walls::Place top{foot.x, foot.y, foot.z};
    for (int i = 1; i < kDeepest; i++) {
        Walls::Place next;
        const float x = foot.x + way_x * static_cast<float>(i), y = foot.y + way_y * static_cast<float>(i);
        if (!rooms.find_place(x, y, foot.depth.low, next) || next.z <= top.z) break;
        top = next;
    }
    face.deep = static_cast<float>(std::hypot(top.x - static_cast<double>(foot.x), top.y - static_cast<double>(foot.y)));
    face.high = static_cast<float>(top.z) - foot.z;
    return face.high >= kLowest;
}

Particle WallFace::at(float part) const {
    Particle place = foot;
    place.x += static_cast<float>(across) * deep * part;
    place.y += static_cast<float>(down) * deep * part;
    place.z += high * part;
    return place;
}

}  // namespace beyond
