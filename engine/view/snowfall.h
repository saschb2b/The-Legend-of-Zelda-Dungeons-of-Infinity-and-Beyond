// Snow that falls over the village (snow.h): few flakes, and slowly. Small ones between the houses, larger ones above them, and now and then a soft one close to
// the lens. Each goes its own way again and again, so nobody has to remember anything of them. They are drawn over everything that stands there, with the shader
// of rain and one call.
#pragma once

#include "draw/graphics.h"
#include "view/afloat.h"
#include "view/look.h"
#include "view/quality.h"
#include "view/shader_set.h"

namespace beyond {

class Snowfall {
public:
    Snowfall(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}
    void open(Quality quality) { quality_ = quality; }
    void draw(const Frame& frame);

private:
    void add(const Frame& frame, float x, float y, float half, float strength);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    Quality quality_ = Quality::kFull;
    Graphics::Plain plain_{};
    Colour light_;  // on every one of them
    double far_ = 0;    // how far away the next one is from an eye that goes around the player. 0: it lies over everything
    Afloat afloat_;
};

}  // namespace beyond
