// The light that floors throw back. It lights the feet of walls and whoever stands there in the colour of what is below: red beside a carpet, blue
// beside water. And how much light from all sides gets to a place: less beside a wall, and least in a corner.
//
// Both change slowly, so there is only a point here and there, and a wide blur between them. Each stays in its place in the room while the camera
// moves, and so nothing crawls. Alpha is the second one, and a colour is half of what it means.
#pragma once

#include "draw/graphics.h"
#include "view/lamp_shade.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class ThrownLight {
public:
    ThrownLight(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality, const Size& part);  // that of the flat pictures
    void close();
    // `shadows` is the canvas that has the light from windows in the lighter qualities.
    void draw(const Frame& frame, const WallMaps& maps, const LampShade& lamps, int shadows, const FloorPair::Mapping (&on_shadows)[2]);
    int canvas() const { return canvases_[kPasses]; }
    // A place in the room times the last two plus the first two is its place on the canvas, from 0 to 1.
    FloorPair::Mapping mapping(bool upper) const;
    // Draws what it has of a part of a floor over a rectangle.
    void show(bool upper, const Rectangle& seen, const Rectangle& to) const;

private:
    void draw_room(const Frame& frame, const RoomModel& room, const WallMaps::Map& map, bool upper);
    void spread(const Frame& frame);
    void clip(const Frame& frame, bool upper, int pass);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    static constexpr int kPasses = 4;  // of the blur. Each has a canvas of its own, because a handheld would have to load one again that it goes back to
    int canvases_[kPasses + 1] = {};
    int coarse_ = 4;             // so many pixels of the room are one point
    int width_ = 0, height_ = 0;  // points of each floor
    float left_ = 0, top_ = 0;   // where they begin in the room
};

}  // namespace beyond
