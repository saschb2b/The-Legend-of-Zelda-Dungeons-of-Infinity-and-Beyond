// Lays the game's tile maps into the flat pictures of the floors (atlas.h), of which the scene makes its raised rooms.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "draw/tiles.h"
#include "view/rooms.h"
#include "view/scene.h"

namespace beyond {

struct Laying {
    Graphics& graphics;
    Scene& scene;
    const RoomModels& rooms;
    int64_t time;  // in microseconds, for tiles that move

    // One of the maps (RoomTiles::Map) with its corner at this place, while the scene is ready for the picture of the floor that it belongs to.
    // Scenery is missing there and gets two pictures of its own. Of water only the shape is taken. False if it is to be drawn as it is.
    bool lay(int map, TileMap& tiles, float x, float y, Atlas::Place floor) const;
};

}  // namespace beyond
