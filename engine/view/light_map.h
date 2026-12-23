// The light on every floor, wall and piece of scenery, laid out like the flat pictures of them (atlas.h): what lies at a place in one of
// those has its light at the same place in a picture here. So the costly work is done once for each pixel of the game's drawings, however
// large the screen is, and the scene only multiplies the two.
//
// Half of a colour is light that changes nothing, and what is near 1 is white shine. Alpha says what burns by itself on the floors, and
// where there is any scenery.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/lighting.h"
#include "view/rooms.h"
#include "view/scenery_look.h"
#include "view/shader_set.h"
#include "view/shadows.h"

namespace beyond {

class LightMap {
public:
    LightMap(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality);
    void close();

    struct Sources {
        int flat;  // the canvas with the flat pictures
        const Lighting& lighting;
        const Shadows& shadows;
        const SceneryLook& scenery;
        int64_t time;
    };
    void draw(const Atlas& atlas, const Sources& from);
    int canvas() const { return canvas_; }
    // Where the light for one of the flat pictures lies on the canvas: its corner and its size, from 0 to 1.
    Atlas::Mapping cell(Atlas::Place place) const;

private:
    Area area(Atlas::Place place) const;
    void draw_relief(const Atlas& atlas, const Sources& from);
    void draw_scenery(const Atlas& atlas, const Sources& from);
    void use_lamps(const Lamps& lamps);
    void use_mood(const Mood& mood);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    float density_ = 1, fineness_ = 1;  // pixels in a row for each one of the game, on floors and on scenery
    int canvas_ = 0;
};

}  // namespace beyond
