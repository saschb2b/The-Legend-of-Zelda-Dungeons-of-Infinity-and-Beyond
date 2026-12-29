// The shadows in the forest before the castle, where the moon and lightning throw them. That light jumps to another side with every stroke, so nothing
// can be worked out before (shade_maps.h): in every picture everything lays its shape down on the floor.
#pragma once

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/boughs.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/still_shade.h"

namespace beyond {

class StormShade {
public:
    StormShade(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms), boughs_(graphics, shaders), still_(graphics) {}

    void open(Quality quality, const Size& size);  // that of FloorPair
    void close();
    // Before that canvas is the target: the best qualities have two of their own, on which hard edges get soft.
    void prepare(const Frame& frame);
    void draw(const Frame& frame);  // on the canvas of the shadows (shadows.h)

private:
    enum Canvas { kHard, kAcross, kCanvases };
    void remove_canvases();
    void draw_floors(const Frame& frame);
    void draw_walls(const Frame& frame, bool upper);
    enum Scenery { kEverything, kForest, kOthers };  // all that grows there by itself, and everything else
    void draw_scenery(const Frame& frame, bool upper, const float (&from)[4], const float (&shade)[4], double top, double bottom, Scenery which = kEverything);
    void use_shapes(const Frame& frame);
    void draw_things(const Frame& frame, bool upper);
    void draw_lamp(const Frame& frame, bool upper, int number);
    void draw_shape(const Frame& frame, const Stand& stand, const Matrix& move, uint32_t colour);
    void draw_touches(const Frame& frame, bool upper);
    void soften(const Frame& frame, int from, bool across);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Boughs boughs_;
    StillShade still_;
    Quality quality_ = Quality::kSmallest;
    Size size_;                     // of all floors
    int canvases_[kCanvases] = {};  // while it rains
};

}  // namespace beyond
