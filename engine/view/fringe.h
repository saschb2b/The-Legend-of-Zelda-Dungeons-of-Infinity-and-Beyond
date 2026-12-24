// The edges of the picture while something special happens: they dissolve in mist that has the colours of this area, and a few things that
// fly there drift past, so close to the camera that they are out of focus. The middle stays as it is.
#pragma once

#include "draw/graphics.h"
#include "view/shader_set.h"
#include "view/stage.h"

namespace beyond {

class Fringe {
public:
    Fringe(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // Over the finished picture, which covers this part of the room. `x` and `y` are where the spotlight is in it, from 0 to 1. The time
    // is in pictures.
    void draw(const Stage::Edges& edges, float x, float y, const Rectangle& to, float time);

private:
    void draw_things(const Stage::Edges& edges, const Rectangle& to, float time);

    Graphics& graphics_;
    const ShaderSet& shaders_;
};

}  // namespace beyond
