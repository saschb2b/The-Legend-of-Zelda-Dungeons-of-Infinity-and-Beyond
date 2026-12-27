// What moves on the two floors darkens them, as seen from straight above like the flat pictures: red where something touches them or flies over them, and alpha the shadow of the
// main light. In the storm green and blue have those of the four strongest lamps, two in each, which only darken the light of their own lamps. What everything that stands still
// keeps from the main light is known before (shade_maps.h).
// In the lighter qualities the shadows behind lamps lie in red, too (FireShadows::lay). Green is the light that falls in through windows there, and blue its colour (window_shaders.h).
//
// In the best qualities there is more below that: up to which height something keeps the light of each lamp from a place, and between walls what the floors throw back. All of it
// lies on one canvas, and so do the prints of feet, because their shaders have no place for another texture (kBetweenWalls in floor_light_shaders.h, and kReliefFull).
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/fire_shadows.h"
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
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), maps_(graphics, rooms), storm_(graphics, shaders, rooms), moving_(graphics, shaders), lamps_(graphics, shaders, rooms), fires_(graphics, shaders, rooms), thrown_(graphics, shaders, rooms) {}

    void open(Quality quality, const Atlas& atlas);
    void close();
    void draw(const Frame& frame, const Structure& structure, const Prints& prints, double print_size);
    int canvas() const { return canvas_; }
    // Where a floor lies on it, like FloorPair::mapping.
    FloorPair::Mapping mapping(const Atlas& atlas, bool upper) const;
    // Whether what lamps lack at a place is on that canvas as well (kKeptFromBody). In the lighter qualities it never is, and below a tall floor there is no room for it.
    bool has_kept() const { return below_ > kNoPrints; }
    // Gives the shader of bodies, or that of what grows, this canvas, and how much of a lamp's light that does not arrive on a floor is missing on what stands there as well. The
    // rest gets around a body from the walls, and even in a dark corner one sees a pot.
    static constexpr float kFromBodies = 0.65f, kFromPlants = 1;
    void put_kept(float part) const;
    // And all that keeps light from what stands or hangs in a room, on its upper floor or on its lower one. Whoever draws there without this has what the last one had.
    void put_there(const Frame& frame, const RoomModel& room, bool upper, float kept) const;
    // Between walls. In the best qualities both are on that canvas as well.
    bool has_walls() const { return has_walls_; }
    const LampShade& lamp_shade() const { return lamps_; }
    const FireShadows& fire_shadows() const { return fires_; }
    const ThrownLight& thrown() const { return thrown_; }
    void put_prints() const;  // where these are, for the present shader

private:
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
    FireShadows fires_;
    ThrownLight thrown_;
    Quality quality_ = Quality::kSmallest;
    Size size_;       // of all floors,
    int below_ = 0;   // and the rows below them,
    int kept_ = 0, thrown_rows_ = 0, prints_ = 0;  // of which each part has so many, from the top to the bottom
    int canvas_ = 0;
    bool has_walls_ = false;
};

}  // namespace beyond
