// The place of the title: a clearing in the forest, an old road that leads over a bridge to the gate of the castle, and the moat around
// that. It is no room of the game. This builds it by hand as one (RoomModel), so that the scene lights and draws it like all others.
//
// The flat pictures for it lie on the canvas once and for all (Atlas): the ground, and beside it the walls of the castle.
#pragma once

#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/cover.h"
#include "view/quality.h"
#include "view/room_builder.h"

namespace beyond {

struct Clearing {
    static constexpr double kMiddle = 352;               // the column of the gate
    static constexpr double kBank = 116;                 // the row where the land begins, south of the moat
    static constexpr double kWest = -176, kEast = 880, kSouth = 628;  // where it ends
    static constexpr double kHeroX = 352, kHeroY = 166;  // where the hero stands

    // The middle of the road and half its width.
    static double road(double y, double& half);
    // How high the ground is.
    static double ground(double x, double y);

    // In the lighter qualities there are only nets with pictures of plants (plants.h), seen from here.
    static constexpr PlantSight kSight{0.4848, 0.8746};  // 61 degrees off the vertical
    static std::unique_ptr<RoomModel> build(Graphics& graphics, Quality quality);

    // What this camera shows at a place of its picture, as far as rain can fall on it: nothing for the sky and for all that is upright.
    static Cover seen(const TiltedCamera& camera, double across, double down);
    // Somewhere on the lower rim of one of the crowns near the road, by two numbers from 0 to 1.
    static Cover rim(double which, double around);

private:
    static double crown(int kind, double rise);
};

}  // namespace beyond
