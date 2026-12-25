#include "view/tile_light.h"

namespace beyond {

void TileLight::draw(TileMap& tiles, float x, float y, int64_t time, const TileChoice& choice) const {
    if (shader < 0) return tiles.draw(x, y, time, choice);
    graphics.begin_recording();
    tiles.draw(x, y, time, choice);
    Graphics::Retouch light;
    light.variant = shader;
    graphics.draw_recording(graphics.end_recording(), light);
}

}  // namespace beyond
