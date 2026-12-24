// Draws the light that belongs to a staged moment alone (stage.h, Glow): on a floor, in the air, or right over the picture of a thing.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/things.h"

namespace beyond {

class Glows {
public:
    Glows(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // nullptr if lamps throw no shadows.
    void begin(const Shadows* shadows) { shadows_ = shadows; }
    enum Where { kOnLowerFloor, kOnUpperFloor, kInAir };
    void draw(const Frame& frame, Where where);
    // Those that belong to this thing, which has just been drawn. Over a picture their places are in the flat one.
    void draw_over(const Frame& frame, const Stand& stand);
    static bool has(const Frame& frame, const Stand& stand);

private:
    void draw(const Frame& frame, const Glow& glow, const Matrix& view);
    void lay_carpet(const Glow& glow);
    void put_shadows(const Frame& frame, const Glow& glow);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const Shadows* shadows_ = nullptr;
};

}  // namespace beyond
