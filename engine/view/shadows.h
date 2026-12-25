// What moves on the two floors darkens them, as seen from straight above like the flat pictures: red where something touches them or flies over them, green and blue the
// shadows of the four strongest lamps, two in each, which only darken the light of their own lamps, and alpha that of the main light. What everything
// that stands still keeps from them is known before (shade_maps.h).
// The lighter qualities have no shadows of lamps. There green is the light that falls in through windows, and blue its colour (window_shaders.h).
//
// Between walls there is more: what these keep from the lamps, and what the floors throw back. In the best qualities all of it lies on one canvas, and so do the
// prints of feet, because their shaders have no place for another texture (kBetweenWalls in floor_light_shaders.h, and kReliefFull).
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/lamp_shade.h"
#include "view/look.h"
#include "view/moving_shade.h"
#include "view/prints.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/storm_shade.h"
#include "view/structure.h"
#include "view/thrown_light.h"

namespace beyond {

class Shadows {
public:
    Shadows(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), maps_(graphics, rooms), storm_(graphics, shaders, rooms), moving_(graphics, shaders), lamps_(graphics, rooms), thrown_(graphics, shaders, rooms) {}

    void open(Quality quality, const Size& size);  // that of FloorPair
    void close();
    void draw(const Frame& frame, const Structure& structure, const Prints& prints, double print_size);
    int canvas() const { return canvas_; }
    // Where a floor lies on it, like FloorPair::mapping.
    FloorPair::Mapping mapping(const Atlas& atlas, bool upper) const;
    // Between walls. In the best qualities both are on that canvas as well.
    bool has_walls() const { return has_walls_; }
    const LampShade& lamp_shade() const { return lamps_; }
    const ThrownLight& thrown() const { return thrown_; }
    void put_prints() const;  // where these are, for the present shader

private:
    // What lies on it, from the top to the bottom, in its pixels.
    static constexpr int kKept = Atlas::kHeight / 2, kThrown = Atlas::kHeight / 4, kPrints = 2 * Atlas::kHeight;
    static constexpr int kNoPrints = 4;  // Below a tall floor (Atlas::high) there is only a strip without any: nobody walks there, and no wall stands on it.

    void draw_between_walls(const Frame& frame);
    void draw_still(const Frame& frame, const Structure& structure, bool upper);
    void draw_sunlight(const Frame& frame, bool upper);
    void add_walls(const Frame& frame);
    void press(const Frame& frame, const Prints& prints, double size);
    void mark(const Prints& prints, double size);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    WallMaps maps_;
    StormShade storm_;
    MovingShade moving_;
    LampShade lamps_;
    ThrownLight thrown_;
    Quality quality_ = Quality::kSmallest;
    Size size_;       // of all floors,
    int below_ = 0;   // and the rows below them
    int canvas_ = 0;
    bool has_walls_ = false;
};

}  // namespace beyond
