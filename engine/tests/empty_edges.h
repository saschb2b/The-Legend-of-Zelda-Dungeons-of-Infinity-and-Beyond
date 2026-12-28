// Look for stretches of a solid box where a player may stop without seeing why (test_view_frame, edges).
#pragma once

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "tests/system_checks.h"
#include "view/height_map.h"
#include "view/level.h"
#include "view/read.h"
#include "view/rooms.h"
#include "world/world.h"

namespace beyond::edges {

struct Stop {
    Box box;
    int floor;
    std::string name;
    const char* cause = "fixed";
};

// A crown or lintel with room to walk under it does not explain a stop.
inline bool stands(const HeightMap& map, double x, double y) {
    if (map.at(x, y) < 4) return false;
    if (map.under.empty()) return true;
    const auto at = static_cast<size_t>(y - map.y) * static_cast<size_t>(map.width) + static_cast<size_t>(x - map.x);
    return map.under[at] <= 4 * HeightMap::kSteps;
}

// Strips of bare edge beside floor, with the inward normal and unprojected start.
constexpr int kLeast = 16;
struct Strip {
    double x, y;
    int dx, dy, length, level;
};

struct Gap {
    int any = 0, on_floor = 0;
};

// One sample per pixel, along an exposed side. Look inside this box in a half disc of radius eight.
// Two solid boxes that meet have no path between them.
inline Gap longest(const HeightMap& map, const std::vector<Stop>& stops, const Box& box, int level, int dx, int dy, const RoomModels* rooms = nullptr, std::vector<Strip>* strips = nullptr) {
    const double length = dx ? box.bottom - box.top : box.right - box.left;
    Gap most, run;
    for (double along = 0.5; along < length; along++) {
        const double x = dx ? (dx > 0 ? box.left : box.right) : box.left + along;
        const double y = dy ? (dy > 0 ? box.top : box.bottom) : box.top + along;
        const double outside_x = x - dx * 0.5, outside_y = y - dy * 0.5;
        bool open = outside_x >= map.x && outside_x < static_cast<double>(map.x) + map.width && outside_y >= map.y && outside_y < static_cast<double>(map.y) + map.height;
        for (const Stop& other : stops) {
            if (other.floor != 2 && other.floor != level) continue;
            const Box& b = other.box;
            if (outside_x >= b.left && outside_x < b.right && outside_y >= b.top && outside_y < b.bottom) {
                open = false;
                break;
            }
        }
        for (double depth = 0.5; open && depth < 8; depth++) {
            for (int side = -7; side <= 7; side++) {
                if (depth * depth + side * side > 64) continue;
                const double u = x + dx * depth + dy * side, v = y + dy * depth + dx * side;
                if (u >= box.left && u < box.right && v >= box.top && v < box.bottom && stands(map, u, v)) {
                    open = false;
                    break;
                }
            }
        }
        const bool floor = open && rooms && rooms->has_floor(outside_x, outside_y) && rooms->is_low(outside_x, outside_y) == (level == 0);
        run.any = open ? run.any + 1 : 0;
        run.on_floor = floor ? run.on_floor + 1 : 0;
        if (strips && run.on_floor >= kLeast) {
            if (run.on_floor == kLeast) strips->push_back({x - (kLeast - 1) * std::abs(dy), y - (kLeast - 1) * std::abs(dx), dx, dy, kLeast, level});
            else strips->back().length++;
        }
        most.any = std::max(most.any, run.any);
        most.on_floor = std::max(most.on_floor, run.on_floor);
    }
    return most;
}

inline void examples() {
    HeightMap map;
    map.width = map.height = 32;
    map.rises.resize(32 * 32);
    const Box box{8, 8, 24, 24};
    const auto north = [&]() { return longest(map, {}, box, 1, 0, 1).any; };
    check_same(north(), 16, "bare north edge");
    check_same(longest(map, {{{8, 0, 20, 8}, 1, "wall"}}, box, 1, 0, 1).any, 4, "only the exposed part of a shared edge");
    for (int i = 8; i < 24; i++) map.rises[16 * 32 + i] = 4 * HeightMap::kSteps;
    check_same(north(), 16, "wood eight and a half pixels in is too far");
    for (int i = 8; i < 24; i++) map.rises[15 * 32 + i] = 4 * HeightMap::kSteps - 1;
    check_same(north(), 16, "below four pixels");
    for (int i = 8; i < 24; i++) map.rises[15 * 32 + i]++;
    check_same(north(), 0, "wood four pixels high seven and a half pixels in");
    map.under.assign(map.rises.size(), HeightMap::kOpen);
    check_same(north(), 16, "there is room to walk under a crown");
}

// A generated floor can leave room numbers unused. Never count the room the game returned to in their place.
inline bool unbuilt(World& world, int index) {
    const Level level(world);
    Level::Room room;
    if (!level.find_room(index, room)) return false;
    for (const auto plane : {RoomTiles::kFloorLower, RoomTiles::kFloor}) {
        const auto* tiles = level.find_map(plane);
        if (!tiles) return false;
        for (int row = room.row; row < room.row + room.rows; row++)
            for (int column = room.column; column < room.column + room.columns; column++)
                if (tiles->map.get(column, row) != 0) return false;
    }
    return true;
}

inline void survey(World& world, const RoomModels& rooms, const RoomModel& room, std::vector<Strip>* strips = nullptr) {
    const int wall = find_object(world.game, "oWall");
    std::vector<Stop> stops;
    world.lists.each(kAll, [&](Instance& instance) {
        if (!instance.solid && !world.lists.is_a(instance.object, wall)) return;
        const Box box = world.bodies.box(instance);
        if (box.left >= box.right || box.top >= box.bottom || box.left >= room.right || box.top >= room.bottom || box.right <= room.left || box.bottom <= room.top) return;
        const char* cause = "fixed";
        if (strips) {
            const auto flag = [&](const char* name) { return read_whole(instance.find(name), 0) != 0; };
            if (!read_whole(instance.find("BlockLink"), 1)) cause = "open";
            else if (flag("IsDoorEntrance")) cause = "door";
            else if (flag("IsStairs")) cause = "stairs";
            else if (flag("IsHole")) cause = "hole";
            else if (flag("IsSwitchBlock") || flag("IsHiddenObj")) cause = "switch";
        }
        stops.push_back({box, read_whole(instance.find("FloorLevel"), 1), std::string(world.game.objects[static_cast<size_t>(instance.object)].name), cause});
    });
    std::printf("room %d %d %zu\n", room.floor, room.index, stops.size());
    for (const Stop& stop : stops) {
        const Box& b = stop.box;
        for (int level : {0, 1}) {
            if (stop.floor != 2 && stop.floor != level) continue;
            const auto& map = level ? room.heights.upper : room.heights.lower;
            if (map.rises.empty()) continue;
            const size_t first = strips ? strips->size() : 0;
            const auto edge = [&](int dx, int dy) { return longest(map, stops, b, level, dx, dy, &rooms, strips); };
            const Gap north = edge(0, 1), east = edge(-1, 0), south = edge(0, -1), west = edge(1, 0);
            if (strips && strips->size() != first) {
                std::printf("stop %d %d %d %.1f %.1f %s %zu %zu\n", room.floor, room.index, level, b.left - room.left, b.top - room.top, stop.cause, first, strips->size() - first);
            }
            std::printf("edge %d %d %s %d %.1f %.1f %.1f %.1f %d %d %d %d %d %d %d %d\n", room.floor, room.index, stop.name.c_str(), level,
                        b.left - room.left, b.top - room.top, b.right - b.left, b.bottom - b.top, north.any, east.any, south.any, west.any,
                        north.on_floor, east.on_floor, south.on_floor, west.on_floor);
        }
    }
}

}  // namespace beyond::edges
