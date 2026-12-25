// The game's tiles in the light of its lamps, for less work.
//
// Its own shader asks for every pixel of every layer how far all lamps are away. In a dark room with eight of them that was more work for a weak
// graphics processor than all the rest of the picture. Tiles are so small that only their corners have to ask.
#pragma once

#include <cstdint>

#include "draw/tiles.h"

namespace beyond {

struct TileLight {
    Graphics& graphics;
    int shader;  // made of that one (tile_light_shaders.h). -1: the game's own

    // As the map draws itself.
    void draw(TileMap& tiles, float x, float y, int64_t time, const TileChoice& choice = {}) const;
};

}  // namespace beyond
