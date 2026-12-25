// The edges of the picture while something special happens: they dissolve in mist that has the colours of this area, and a few things that
// fly there drift past, so close to the camera that they are out of focus. The middle stays as it is. In a room that the game keeps dark
// they are only seen where its own light is. Where black bars follow, in a window of another shape, it runs out into black before them.
#pragma once

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/lighting.h"
#include "view/shader_set.h"
#include "view/stage.h"

namespace beyond {

class Fringe {
public:
    Fringe(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // Over the finished picture, which covers this part of the window. `x` and `y` are where the spotlight is in it, from 0 to 1. The time
    // is in pictures.
    struct Now {
        const Stage::Edges& edges;
        const TiltedCamera& camera;
        const Lighting& lighting;
        float time;
        bool beside, above;  // whether there is black beside the picture, or above and below it
        int passed = 1;      // steps since the last picture
    };
    void draw(const Now& now, float x, float y, const Rectangle& to);

private:
    static constexpr int kNet = 32;  // cells across and down, where the mist is worked out at their corners

    void draw_things(const Now& now, const Rectangle& to);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    float open_ = -1;  // how much light of the area there is for it, or nothing where there is no mist
};

}  // namespace beyond
