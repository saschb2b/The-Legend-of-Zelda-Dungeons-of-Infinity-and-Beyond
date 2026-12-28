#include "view/laying.h"

namespace beyond {

bool Laying::lay(int map, TileMap& tiles, float x, float y, Atlas::Place floor) const {
    const auto draw = [&](Atlas::Place place, RoomModels::Share share) {
        scene.atlas.use(graphics, place);
        scene.tile_light().draw(tiles, x, y, time, rooms.share(map, share));
        scene.take_lines(place, map);
    };
    if (map == RoomTiles::kCeiling) {
        scene.roofs.take(tiles, x, y, time);
        return false;
    }
    if (map == RoomTiles::kLava) {
        // The lower floor stays open where it is. The pits of the rooms beside that one keep their black.
        if (!rooms.has_lava()) return false;
        rooms.each([&](const RoomModel& room) {
            const Rectangle part = {static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)};
            if (room.lava.right > room.lava.left) scene.clear_flat(Atlas::kLower, part);
        });
    }
    if (map != RoomTiles::kLava) draw(Atlas::kScenery, RoomModels::kFirst);
    if (map < RoomTiles::kCeiling) {
        draw(Atlas::kOverhead, RoomModels::kSecond);
        if (map == RoomTiles::kDecor || map == RoomTiles::kDecorLower) scene.lay_doors(map == RoomTiles::kDecor);
        // The frame over a door belongs to the picture of the wall too, or the stones that it hides would shine through along its edge.
        if (map == RoomTiles::kHighest) draw(Atlas::kUpper, RoomModels::kRest);
    }
    const bool has_liquid = map > RoomTiles::kCeiling || map == RoomTiles::kWalls || (map == RoomTiles::kFloorLower && rooms.has_lava());
    if (has_liquid && scene.water.wants_shapes()) {
        graphics.begin_recording();
        scene.water.see_shapes();
        tiles.draw(x, y, time, rooms.share(map, RoomModels::kLiquid));
        scene.water.add(map, graphics.end_recording());
    }
    draw(floor, RoomModels::kRest);
    // Paths lie on a map of their own, right over that of the floor.
    const bool is_floor = map == RoomTiles::kFloor || map == RoomTiles::kFloorLower, is_over = map == RoomTiles::kWater || map == RoomTiles::kWaterLower;
    const bool upper = map == RoomTiles::kFloor || map == RoomTiles::kWater;
    if (is_over || (is_floor && !rooms.tile_map(upper ? RoomTiles::kWater : RoomTiles::kWaterLower))) scene.lay_ground(upper);
    return true;
}

}  // namespace beyond
