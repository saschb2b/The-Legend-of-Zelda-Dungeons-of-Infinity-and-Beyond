// What darkens the two floors, as seen from straight above like the flat pictures: red where something touches them, green and blue the
// shadows of the four strongest lamps, two in each, which only darken the light of their own lamps, and alpha that of the main light.
// The lighter qualities have no shadows of lamps. There green is the light that falls in through windows, and blue its colour (window_shaders.h).
//
// Between walls there is more: what these keep from the lamps, and what the floors throw back. In the best qualities all of it lies on one canvas,
// because their shaders have no place for another texture. There it is below the shadows (kBetweenWalls in floor_light_shaders.h).
#pragma once

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/boughs.h"
#include "view/lamp_shade.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/still_shade.h"
#include "view/things.h"
#include "view/thrown_light.h"

namespace beyond {

class Shadows {
public:
    Shadows(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), maps_(graphics, rooms), boughs_(graphics, shaders), lamps_(graphics, shaders, rooms), thrown_(graphics, shaders, rooms), still_(graphics) {}

    void open(Quality quality, const Size& size);  // that of FloorPair
    void close();
    void draw(const Frame& frame);
    int canvas() const { return canvases_[is_full(quality_) ? kSoft : kHard]; }
    // Where a floor lies on it, like FloorPair::mapping.
    FloorPair::Mapping mapping(const Atlas& atlas, bool upper) const;
    // Between walls. In the best qualities both are on that canvas as well.
    bool has_walls() const { return has_walls_; }
    const LampShade& lamp_shade() const { return lamps_; }
    const ThrownLight& thrown() const { return thrown_; }

private:
    enum Canvas { kHard, kAcross, kSoft, kCanvases };
    // What lies on the last one, from the top to the bottom, in its pixels.
    static constexpr int kKept = Atlas::kHeight / 2, kThrown = Atlas::kHeight / 4, kAll = Atlas::kHeight + kKept + kThrown;

    void draw_sunlight(const Frame& frame, bool upper);
    void draw_walls(const Frame& frame, bool upper);
    enum Scenery { kEverything, kForest, kOthers };  // all that grows there by itself, and everything else
    void draw_scenery(const Frame& frame, bool upper, const float (&from)[4], const float (&shade)[4], double top, double bottom, Scenery which = kEverything);
    void use_shapes();
    void draw_things(const Frame& frame, bool upper);
    void draw_lamp(const Frame& frame, bool upper, int number);
    void draw_shape(const Frame& frame, const Stand& stand, const Matrix& move, uint32_t colour);
    void draw_touches(const Frame& frame, bool upper);
    void soften(const Frame& frame, float much);
    void add_walls(const Frame& frame);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    WallMaps maps_;
    Boughs boughs_;
    LampShade lamps_;
    ThrownLight thrown_;
    StillShade still_;
    Quality quality_ = Quality::kSmallest;
    Size size_;       // of all floors,
    int below_ = 0;  // and the rows for what walls do below them. None where all is under the open sky
    int canvases_[kCanvases] = {};
    bool has_walls_ = false;
};

}  // namespace beyond
