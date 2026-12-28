#include "view/cover.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/rooms.h"

namespace beyond {

namespace {

Cover::On made_of(Matter::Kind matter) {
    switch (matter) {
        case Matter::kEarth: case Matter::kSand: return Cover::kEarth;
        case Matter::kGrass: return Cover::kGrass;
        case Matter::kLeaves: return Cover::kLeaves;
        case Matter::kWood: case Matter::kVarnish: case Matter::kCloth: return Cover::kWood;
        default: return Cover::kStone;
    }
}

// The tiles of a crown are empty where it is round. `part` is the way through the tile, and `rise` the height over the foot.
bool is_empty(const Prop& prop, double part, double rise) {
    if (prop.across == 0 || prop.across > 12) return false;
    const bool is_tree = prop.across < 9;
    const double across = is_tree ? (prop.across + part - 5) / 4 : (prop.across + part - 11) / 1.9, down = is_tree ? (47 - rise) / 33 : (20 - rise) / 12.5;
    return across * across + down * down > 0.96;
}

Cover standing(Matter::Kind matter, double x, double y, double z, double rise) {
    Cover cover{made_of(matter), static_cast<float>(x), static_cast<float>(y), static_cast<float>(z + rise * kSolidRise)};
    cover.level = false;
    cover.foot = static_cast<float>(z);
    return cover;
}

// Whether the edges of a top are so far away that a ring can open there.
bool has_room(const Props& props, int plane, double x, double y) {
    constexpr double kFar = 3;
    const auto is_top = [&](double at_x, double at_y) {
        return props.cell(plane, static_cast<int>(std::floor((at_x - props.x) / kTile)), static_cast<int>(std::floor((at_y - props.y) / kTile))).prop.is_top();
    };
    return is_top(x - kFar, y) && is_top(x + kFar, y) && is_top(x, y + kFar);
}

// What lies over the player: crowns and roofs.
bool find_over(const RoomModel& room, double x, double y, Cover& cover) {
    const Props& props = room.props;
    const double across = (x - props.x) / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor((y - props.y) / kTile));
    const PropCell& cell = props.cell(Props::kOver, column, row);
    if (cell.prop.is_top()) {
        Spot spot;
        if (!props.find_roof(x, y, spot)) return false;
        cover = {Cover::kStone, static_cast<float>(x), static_cast<float>(spot.y), static_cast<float>(spot.z)};
        cover.level = has_room(props, Props::kOver, x, y);
        return true;
    }
    if (!cell.prop.stands()) return false;
    const int last = props.foot_of(Props::kOver, column, row);
    const double foot = props.y + last * kTile - cell.prop.gap;
    if (is_empty(cell.prop, across - column, foot - y)) return false;
    cover = standing(cell.matter, x, foot, props.is_on_lower(Props::kOver, column, last) ? kLowerFloor : 0, foot - y);
    return true;
}

// What stands on a floor, like a trunk, a bush or a sign.
bool find_standing(const RoomModel& room, double x, double y, bool low, Cover& cover) {
    Spot spot;
    const Props& props = room.props;
    if (!props.find_spot(x, y, low, spot)) return false;
    const double across = (x - props.x) / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor((y - props.y) / kTile));
    const PropCell &upper = props.cell(Props::kUpper, column, row), &cell = low || upper.prop.shape == Prop::kFlat ? props.cell(Props::kLower, column, row) : upper;
    if (is_empty(cell.prop, across - column, spot.foot - y)) return false;
    cover = standing(cell.matter, x + spot.aside, spot.y, spot.z, spot.foot - y);
    if (cell.prop.is_top()) cover.level = has_room(props, low || upper.prop.shape == Prop::kFlat ? Props::kLower : Props::kUpper, x, y);
    return true;
}

// What the flat picture shows there.
Cover find_cover(const RoomModels& rooms, const RoomModel& room, double x, double y) {
    Cover cover;
    if (find_over(room, x, y, cover)) return cover;
    const bool low = rooms.is_low(x, y);
    if (find_standing(room, x, y, low, cover)) return cover;
    Walls::Place place;
    if (rooms.find_place(x, y, low, place)) {
        constexpr double kEdge = 0.5;
        const Walls& walls = *room.relief.walls_of(low);
        cover = {Cover::kStone, static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.z)};
        cover.level = place.z > walls.base() + walls.height_at(x, y) - kEdge;
        if (cover.level && room.relief.meadow) cover.on = Cover::kGrass;
        cover.foot = static_cast<float>(walls.base());
        return cover;
    }
    cover = {made_of(rooms.matter_at(x, y, low)), static_cast<float>(x), static_cast<float>(y), static_cast<float>(rooms.height_at(x, y, low))};
    if (rooms.has_liquid(x, y)) cover.on = Cover::kWater;
    return cover;
}

// Whether the way from there to the eye stays beside a body until it is as high as that. This is seen without any division.
bool is_beside(const Props::Raised& body, const TiltedCamera::Way& eye, const Cover& cover) {
    const double up = static_cast<double>(eye.z) - cover.z, high = static_cast<double>(body.high) - cover.z;
    const auto passes = [&](double from, double way, double size) {
        return (from > size && (from - size) * up > -way * high) || (from < -size && (-size - from) * up > way * high);
    };
    return up > 0 && high > 0 &&
           (passes(cover.x - body.x, static_cast<double>(eye.x) - cover.x, body.wide) ||
            passes(cover.y - body.y, static_cast<double>(eye.y) - cover.y, body.round ? body.wide : body.deep));
}

}  // namespace

Cover cover_at(const RoomModels& rooms, double x, double y, const TiltedCamera::Way& eye) {
    const RoomModel* const room = rooms.room_at(x, y);
    if (!room) return {};
    Cover cover = find_cover(rooms, *room, x, y);
    if (is_beside(room->props.hull, eye, cover)) return cover;
    for (const Props::Raised& body : room->props.raised) meet(body, eye, cover);
    return cover;
}

// Where the way from there to the eye leaves it, as far as it is inside.
void meet(const Props::Raised& body, const TiltedCamera::Way& eye, Cover& cover) {
    if (cover.on == Cover::kNothing) return;
    const double x = cover.x - body.x, y = cover.y - body.y;
    if (cover.z >= body.high) {
        // Other stones stand on top of a tower.
        cover.level = cover.level && !(body.round && std::hypot(x, y) < body.wide);
        return;
    }
    if (is_beside(body, eye, cover)) return;  // as most of a hundred merlons
    const double across = static_cast<double>(eye.x) - cover.x, down = static_cast<double>(eye.y) - cover.y;
    const double high = static_cast<double>(body.high) - cover.z, up = static_cast<double>(eye.z) - cover.z;
    double enters = 0, leaves = std::numeric_limits<double>::infinity();
    if (body.round) {
        const double far = across * across + down * down, half = (x * across + y * down) / far, rest = half * half - (x * x + y * y - body.wide * body.wide) / far;
        if (rest <= 0) return;
        enters = -half - std::sqrt(rest);
        leaves = -half + std::sqrt(rest);
    } else {
        const double from[2] = {x, y}, way[2] = {across, down}, size[2] = {body.wide, body.deep};
        for (int i = 0; i < 2; i++) {
            if (std::fabs(way[i]) < 1e-6) {
                if (std::fabs(from[i]) >= size[i]) return;
                continue;
            }
            const double one = (-size[i] - from[i]) / way[i], other = (size[i] - from[i]) / way[i];
            enters = std::max(enters, std::min(one, other));
            leaves = std::min(leaves, std::max(one, other));
        }
    }
    const double over = high / up;  // there it is as high as that
    if (leaves <= 0 || enters >= leaves || enters >= over) return;
    const float part = static_cast<float>(std::min(leaves, over)), foot = cover.level ? cover.z : cover.foot;
    cover = {Cover::kStone, cover.x + (eye.x - cover.x) * part, cover.y + (eye.y - cover.y) * part, cover.z + (eye.z - cover.z) * part};
    cover.level = false;
    cover.foot = foot;
}

}  // namespace beyond
