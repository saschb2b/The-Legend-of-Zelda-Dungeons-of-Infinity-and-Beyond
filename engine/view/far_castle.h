// Draws the castle far behind the forest as the water on the ground shows it: upside down, black before the clouds, with a few lit windows.
// It lies on the picture of what is mirrored, under everything that stands near.
//
// Nobody sees it before lightning, or its glow behind the clouds, shows it for the first time. From then on it is there for whoever looks
// for it. What is so far away does not move with the camera, so the puddles pass over it. Whenever light comes into the dark it gets a new
// place, where water shows as much of it as possible. The fireworks at New Year open over it, each where the most water is.
#pragma once

#include <vector>

#include "core/png.h"
#include "draw/graphics.h"
#include "view/fireworks_drawing.h"
#include "view/pools.h"

namespace beyond {

class RoomModels;
struct Frame;

class FarCastle {
public:
    FarCastle(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms), sparks_(graphics, shaders) {}

    // It is as large as the stage says, 0 for none. `noise` is the picture that the shaders have: the puddles are where it says.
    void draw(const Frame& frame, const Pixels& noise);

    // Its middle and the ground that it stands on, in the picture, and on which side of it lightning goes down. What is high lies further
    // down.
    struct Place {
        float middle = 0, foot = 0, side = 1;
    };
    static Place find_place(const Pools& pools, float size);
    // Where one of the fireworks opens, whose number is this one, beside the others.
    struct Opened {
        int number = -1;
        float x = 0, y = 0, radius = 0;
    };
    static Opened find_sky(const Pools& pools, const Place& castle, float size, float radius, float aside, const std::vector<Opened>& others);

private:
    Pools find_pools(const Frame& frame, const Pixels& noise) const;
    void place_fireworks(const Frame& frame, const Pixels& noise);
    void draw_fireworks(const Frame& frame);

    Graphics& graphics_;
    const RoomModels& rooms_;
    FireworksDrawing sparks_;
    Place place_;
    bool is_lit_ = false;
    std::vector<Opened> opened_;
};

}  // namespace beyond
