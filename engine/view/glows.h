// Draws the light that belongs to a staged moment alone (stage.h, Glow): on a floor, in the air, or right over the picture of a thing.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"
#include "view/stage.h"
#include "view/things.h"

namespace beyond {

class Glows {
public:
    Glows(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // `shadows` is the canvas with those of the lamps, or 0 if they have none.
    void begin(int shadows) { shadows_ = shadows; }
    enum Where { kOnLowerFloor, kOnUpperFloor, kInAir };
    void draw(const Frame& frame, Where where);
    // Those that belong to this thing, whose picture has just been drawn. Their places are in the flat picture then.
    void draw_over(const Frame& frame, const Stand& stand);

private:
    void draw(const Frame& frame, const Glow& glow, const Matrix& view);
    void put_shadows(const Frame& frame, const Glow& glow, const Rectangle& around);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int shadows_ = 0;
};

}  // namespace beyond
