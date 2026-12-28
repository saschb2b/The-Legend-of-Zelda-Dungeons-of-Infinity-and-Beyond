// The shadows of everything that is no part of its room: who walks there, pots, blocks and signs. They fall away from the main light. Those of lamps are in
// fire_shadows.h. And below what is in the air lies a mark, straight under it, that says where it will come down.
//
// Everything counts as a body with a depth, not as a picture: a figure is as wide in every row as its picture shows it there, and round. A solid
// thing is a box or a round body of its size. For every place on the floor the shader goes back towards the light through that body, once for each of a few
// points of the light. So a shadow begins at the feet, all around them, and gets softer and lighter on its way.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"

namespace beyond {

class MovingShade {
public:
    MovingShade(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // Those on one of the floors, into the canvas of the shadows (shadows.h), whose view is set. In red lies what takes some of all light, in alpha what
    // takes the main light, and in green what takes that of the windows. In the lighter qualities that light itself is there, and goes where they are.
    void draw(const Frame& frame, bool upper);

private:
    static constexpr int kMost = 16;  // that the shader draws at once
    static constexpr int kNumbers = 4;  // of four numbers each for one of them
    // How a light falls on something: so far its shadow lies to the right and down for every pixel of height, how much further to all sides, and how much
    // lighter it is at its end.
    struct Way {
        float across, down, soft, fades;
    };
    struct Body {
        float x = 0, y = 0;              // the middle of its feet on the floor,
        float wide = 0, deep = 0;        // half of its size there
        float tall = 0;                  // and its height
        float picture[4] = {};           // on the page of figures: the middle of its feet, and a pixel to the right and up. 0 for a solid one
        float left = 0, right = 0;       // where that ends, or 1 for what is round
        float feet = 0;                  // half the width of who has one, at his feet
        float turned = 0;                // and half of what that picture is deep once it is turned to the light
        bool lies = false;               // flat in the air: its picture shows it from above
    };
    static bool body_of(const Frame& frame, const Stand& stand, Body& body);
    void draw_in_sunlight(const Frame& frame, bool upper);
    void draw_shadows(const Frame& frame, bool upper);
    void draw_large(const Frame& frame, bool upper);
    void draw_marks(const Frame& frame, bool upper);
    void draw_shapes(const Frame& frame, bool upper);
    void add(const Frame& frame, const Body& body, const Way& way, uint32_t colour);
    void flush(const Frame& frame);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    float numbers_[4 * kNumbers * kMost] = {};
    Vertex corners_[4 * kMost];
    int count_ = 0;
    int room_ = -1;           // in which those stand
    bool is_lower_ = false;
};

}  // namespace beyond
