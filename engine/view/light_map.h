// The light on what is level of both floors on a canvas of its own, which the scene only multiplies with the drawings. The best qualities
// have none: they work out the light for each pixel of the screen.
//
// In the light quality it has a point for each pixel of the drawings, with their relief, the shadows and everything that moves through the
// light. In the smallest one there are only some points here and there, for the light on a plain floor.
//
// Half of a colour is light that changes nothing. Alpha says how much of the main light shines white there, and in the smallest quality also how much of
// the flames lies in a polished floor (light_in_floor in polish_shaders.h).
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/quality.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/shadows.h"

namespace beyond {

class Water;

class LightMap {
public:
    LightMap(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality, const Size& size);  // that of FloorPair
    void close();
    void draw(const Frame& frame, const Shadows& shadows, const Water& water);
    int canvas() const { return canvas_; }  // 0 if there is none
    // For a shader that asks what walls keep from the lamps (kBetweenWalls and kKeptAtCorners in floor_light_shaders.h).
    void put_walls(const Shadows& shadows, bool upper);

private:
    void fit(const Size& size);
    void clip(const Frame& frame, bool upper);
    void draw_floor(const Frame& frame, bool upper, const Shadows& shadows, const Water& water);
    void draw_coarse(const Frame& frame, bool upper, const Shadows& shadows, const Water& water);
    void put_water(const Water& water, bool upper);
    void put_covered(const Water& water, const RoomModel& room, bool upper);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int canvas_ = 0;
    Size size_{0, 0};  // of that of the shadows
    int coarse_ = 1;  // so many pixels of the drawings have one point
};

}  // namespace beyond
