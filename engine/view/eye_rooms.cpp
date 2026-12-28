#include "view/eye_rooms.h"

#include <algorithm>
#include <cmath>

#include "view/rooms.h"

namespace beyond {

int ModelRooms::room_at(double x, double y) const {
    const RoomModel* const room = rooms_.room_at(x, y);
    return room ? room->index : kNone;
}

bool ModelRooms::is_closed(int room) const {
    bool found = false;
    rooms_.each_model([&](const RoomModel& one) { found = found || (one.index == room && one.relief.closed); });
    return found;
}

double ModelRooms::foot_of(int room) const {
    double foot = 0;
    rooms_.each_model([&](const RoomModel& one) {
        if (one.index == room && one.relief.tall) foot = kLowerFloor;
    });
    return foot;
}

bool ModelRooms::is_free(int room, double x, double y) const {
    double deep = 0;
    return room_at(x, y) == room && !rooms_.is_wall(x, y) && !rooms_.find_way(x, y, deep);
}

// How high what the eye cannot look through stands at a place. Where there is no room the land goes on as high as its edge.
double ModelRooms::top_at(double x, double y) const {
    constexpr double kEndless = 1e6;
    const RoomModel* room = rooms_.room_at(x, y);
    if (!room) {
        double least = 1e9;
        rooms_.each([&](const RoomModel& one) {
            const double far = std::hypot(std::max({one.left - x, x - one.right, 0.0}), std::max({one.top - y, y - one.bottom, 0.0}));
            if (far >= least) return;
            least = far;
            room = &one;
        });
        if (!room || !rooms_.is_open_to_sky(room->place)) return kEndless;
        x = std::clamp(x, room->left + 1.0, room->right - 1.0);
        y = std::clamp(y, room->top + 1.0, room->bottom - 1.0);
    }
    // The flat picture shows the face of a cliff further back than that stands. A house goes when it is in the way (thinning.h).
    const bool low = rooms_.is_low(x, y);
    const double land = std::max(room->relief.height_at(x, y, low), room->relief.rise_at(x, y, low) + (low || room->relief.tall ? kLowerFloor : 0));
    return std::max(land, room->props.wall_over(x, y, rooms_.has_hole()));
}

double ModelRooms::floor_at(double x, double y) const { return is_below_ && rooms_.is_low(x, y) ? rooms_.height_at(x, y, true) : rooms_.floor_at(x, y); }

bool ModelRooms::has_house(double x, double y) const {
    constexpr float kEaves = 5;
    const RoomModel* const room = rooms_.room_at(x, y);
    const float across = static_cast<float>(x), down = static_cast<float>(y);
    return room && std::any_of(room->props.houses.begin(), room->props.houses.end(), [&](const Rectangle& house) {
        return across > house.left - kEaves && across < house.right + kEaves && down > house.top - kEaves && down < house.bottom + kEaves;
    });
}

const std::vector<Door>& ModelRooms::doors() const { return rooms_.doors(); }

EyeRooms::Edges ModelRooms::edges() const {
    const Rectangle seen = rooms_.seen();
    return {static_cast<double>(seen.left), static_cast<double>(seen.top), static_cast<double>(seen.right), static_cast<double>(seen.bottom)};
}

}  // namespace beyond
