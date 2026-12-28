// The pool in the rooms of the fairies, in place of the tiles that the game draws there: old stones laid by hand around the clearest water of the game, and her
// light in it (fairy_pool_picture.h says what it is built like, and fairy_pool_shaders.h how one looks into it). Whoever wades there still does so as in all other
// water (water.h), and nothing of the game knows of it.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class LightMap;
class Mirror;
class ShadeMaps;
class Shadows;
class Thinning;
class Water;

class FairyPool {
public:
    FairyPool(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    // At the beginning of a picture: the game's own water is not seen there.
    void lay(Water& water) const;
    // Right over a floor. What is known of the light there is for its shader.
    struct Around {
        const Shadows& shadows;
        const ShadeMaps& shades;
        const Mirror& mirror;
        const Water& water;
        LightMap& light;
        Size size;  // of the target
        const Thinning* thinning = nullptr;  // what is gone before an eye that goes around the player
    };
    void draw(const Frame& frame, const Around& around, bool upper) const;

private:
    void begin(const Frame& frame, const Look& look, const Around& around, bool upper) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
};

}  // namespace beyond
