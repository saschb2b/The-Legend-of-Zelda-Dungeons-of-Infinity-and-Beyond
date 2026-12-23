#include "view/cover.h"

#include <cmath>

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
    return {made_of(matter), static_cast<float>(x), static_cast<float>(y), static_cast<float>(z + rise * kSolidRise)};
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
    return true;
}

}  // namespace

Cover cover_at(const RoomModels& rooms, double x, double y) {
    const RoomModel* const room = rooms.room_at(x, y);
    Cover cover;
    if (!room || find_over(*room, x, y, cover)) return cover;
    const bool low = rooms.is_low(x, y);
    if (find_standing(*room, x, y, low, cover)) return cover;
    Walls::Place place;
    if (rooms.find_place(x, y, low, place)) return {Cover::kStone, static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.z)};
    cover = {made_of(rooms.matter_at(x, y, low)), static_cast<float>(x), static_cast<float>(y), static_cast<float>(rooms.height_at(x, y, low))};
    if (rooms.has_liquid(x, y)) cover.on = Cover::kWater;
    return cover;
}

}  // namespace beyond
