// What darkens the two floors, as seen from straight above like the flat pictures: red where something touches them, green and blue the
// shadows of the four strongest lamps, two in each, which only darken the light of their own lamps, and alpha that of the main light.
#pragma once

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

class Shadows {
public:
    Shadows(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality);
    void close();
    void draw(const Frame& frame);
    int canvas() const { return canvases_[is_full(quality_) ? kSoft : kHard]; }

private:
    enum Canvas { kHard, kAcross, kSoft, kCanvases };

    void draw_walls(const Frame& frame, bool upper);
    void draw_scenery(const Frame& frame, bool upper, const float (&from)[4], const float (&shade)[4]);
    void use_shapes();
    void draw_things(const Frame& frame, bool upper);
    void draw_lamp(const Frame& frame, bool upper, int number);
    void draw_shape(const Frame& frame, const Stand& stand, const Matrix& move, uint32_t colour);
    void draw_touches(const Frame& frame, bool upper);
    void soften(float much);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Quality quality_ = Quality::kSmallest;
    int canvases_[kCanvases] = {};
};

}  // namespace beyond
