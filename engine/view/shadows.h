// The shadows on both floors, as seen from straight above like the flat pictures. Red, green and blue are those of the three strongest
// lamps, each of which only darkens the light of its own lamp. Alpha is that of the main light.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/lighting.h"
#include "view/rooms.h"
#include "view/scenery_look.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

class Shadows {
public:
    Shadows(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality);
    void close();

    // `flat` is the canvas with the flat pictures.
    void draw(const Atlas& atlas, int flat, const std::vector<Stand>& stands, const Lighting& lighting, const SceneryLook& look);
    int canvas() const { return canvas_; }
    Atlas::Mapping mapping(const Atlas& atlas, bool upper) const;

private:
    void draw_main(const std::vector<Stand>& stands, bool upper);
    void draw_lamp(const std::vector<Stand>& stands, bool upper, const Lamp& lamp, int channel, float strength);
    void draw_scenery(const Atlas& atlas, int flat, bool upper, const float (&from)[4], const float (&strength)[4], const SceneryLook& look);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Quality quality_ = Quality::kSmallest;
    int canvas_ = 0;
};

}  // namespace beyond
