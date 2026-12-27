// Small helpers for drawing with the shaders of the view.
#pragma once

#include <cstddef>

#include "draw/graphics.h"
#include "view/mood.h"

namespace beyond {

// Sets a value of the present shader by its name. One that the shader does not have is ignored.
template <size_t kCount>
void put(Graphics& graphics, const char* name, const float (&values)[kCount]) {
    graphics.set_uniform(graphics.find_uniform(graphics.shader(), name), values, kCount);
}
inline void put(Graphics& graphics, const char* name, float value) {
    const float values[1] = {value};
    put(graphics, name, values);
}
inline void put(Graphics& graphics, const char* name, const Colour& colour) { put(graphics, name, {colour.red, colour.green, colour.blue}); }

// The same for a texture beside the one that is drawn with.
inline void put_texture(Graphics& graphics, const char* name, int texture, uint32_t sampling) {
    const int stage = graphics.find_sampler(graphics.shader(), name);
    if (stage >= 0) graphics.set_stage(stage, texture, sampling);
}

// A part of a picture over a rectangle. That is measured from 0 to 1.
inline void put_part(Graphics& graphics, int texture, const Rectangle& to, const Rectangle& from, uint32_t colour = 0xffffffff) {
    Vertex* const corner = graphics.quads(1, texture);
    corner[0] = {to.left, to.top, colour, from.left, from.top};
    corner[1] = {to.right, to.top, colour, from.right, from.top};
    corner[2] = {to.right, to.bottom, colour, from.right, from.bottom};
    corner[3] = {to.left, to.bottom, colour, from.left, from.bottom};
}

// A picture over a rectangle, all of it or a part. In many cells its shader can work out for every corner what changes only slowly.
inline void put_picture(Graphics& graphics, int texture, const Rectangle& to, int cells = 1, const Rectangle& from = {0, 0, 1, 1}) {
    Vertex* corner = graphics.quads(cells * cells, texture);
    const float width = to.right - to.left, height = to.bottom - to.top, part = 1 / static_cast<float>(cells), wide = from.right - from.left, high = from.bottom - from.top;
    const auto put = [&](int column, int row) {
        const float across = static_cast<float>(column) * part, down = static_cast<float>(row) * part;
        *corner++ = {to.left + width * across, to.top + height * down, 0xffffffff, from.left + wide * across, from.top + high * down};
    };
    for (int row = 0; row < cells; row++) {
        for (int column = 0; column < cells; column++) {
            put(column, row);
            put(column + 1, row);
            put(column + 1, row + 1);
            put(column, row + 1);
        }
    }
}

}  // namespace beyond
