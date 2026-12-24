// The shadows of trees that are not in the picture. Under a low sun their boughs lie over the streets of the village, leaf by leaf, and make even
// plain ground rich. Where they lie depends on the place alone, so they are still there when one comes back.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"

namespace beyond {

// The shadow of one crown. `kind` is one of a few that are grown once.
struct Crown {
    float x, y;       // its middle on the ground
    float turn;       // how far it is turned
    float size;
    int kind;
};
// All that may reach into a part of the world.
std::vector<Crown> crowns_in(const Rectangle& part);
// How much of the sun they keep from who stands there, from 0 to 1. He is larger than a leaf, so that is the same all over him.
float shade_of_crowns(float x, float y);

class Boughs {
public:
    static constexpr int kKinds = 3;

    Boughs(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void open();
    void close();
    // Into the canvas of shadows, in the channel of the main light (shadows.h). They sway a little.
    void draw(const Frame& frame) const;

private:
    Graphics& graphics_;
    const ShaderSet& shaders_;
    int mesh_ = 0;
    uint32_t first_[kKinds + 1] = {};  // of the leaves of each kind
};

}  // namespace beyond
