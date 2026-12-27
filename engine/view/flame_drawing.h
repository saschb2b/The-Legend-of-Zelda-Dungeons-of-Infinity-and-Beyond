// Draws upright flames with the coals or the oil that they stand on (fire_shaders.h, flames.h): on bowls, lamps, a camp fire.
#pragma once

#include "view/burning.h"
#include "view/look.h"
#include "view/shader_set.h"

namespace beyond {

class FlameDrawing {
public:
    // What it stands on, level in the room: half its size, how square it is, from a circle at 0, and how far over the foot of the flame it lies.
    struct Bed {
        float wide = 0, deep = 0, square = 0, over = 0;
    };
    struct One {
        Burning::Kind kind = Burning::kBowl;
        int own = 0;
        Burning::Moment now;
        double x = 0, y = 0, z = 0;  // its foot
        float tall = 17;             // in calm air
        float strong = 1;            // from 0, where it is out
        float there = 1;             // of what it belongs to
        float leans = 0;             // in the wind, in parts of its height, to the right
        Bed bed;
    };

    FlameDrawing(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void begin(const Frame& frame);
    void draw(const Frame& frame, const One& one);
    void end();

private:
    Graphics& graphics_;
    const ShaderSet& shaders_;
};

}  // namespace beyond
