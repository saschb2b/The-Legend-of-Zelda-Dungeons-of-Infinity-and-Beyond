// Drawing surfaces.
#include "draw/drawing.h"

namespace beyond {

// A surface is drawn like a sprite's picture without an empty border, only its parts are different.

void Drawing::surface(int surface, double x, double y) { surface_ext(surface, x, y, 1, 1, 0, 0xffffff, alpha()); }

void Drawing::surface_ext(int surface, double x, double y, double xscale, double yscale, double angle, int colour, double alpha) {
    if (!graphics.is_surface(surface)) return;
    const Picture picture = whole_texture(surface);
    put(picture, {0, 0, picture.width, picture.height}, {0, static_cast<float>(xscale)}, {0, static_cast<float>(yscale)},
        place_at(x, y, angle, blend(colour, alpha)));
}

void Drawing::surface_part(int surface, double left, double top, double width, double height, double x, double y) {
    surface_part_ext(surface, left, top, width, height, x, y, 1, 1, 0xffffff, alpha());
}

void Drawing::surface_part_ext(int surface, double left, double top, double width, double height, double x, double y, double xscale,
                               double yscale, int colour, double alpha) {
    if (!graphics.is_surface(surface)) return;
    // It is not cut to the surface: beyond the edge the last pixels go on.
    const float u = 1 / static_cast<float>(graphics.width(surface)), v = 1 / static_cast<float>(graphics.height(surface));
    const float x1 = static_cast<float>(left), y1 = static_cast<float>(top);
    const float wide = static_cast<float>(width), high = static_cast<float>(height);
    quad(surface, {0, 0, wide * static_cast<float>(xscale), high * static_cast<float>(yscale)},
         {x1 * u, y1 * v, (x1 + wide) * u, (y1 + high) * v}, place_at(x, y, 0, blend(colour, alpha)));
}

void Drawing::surface_stretched(int surface, double x, double y, double width, double height) {
    surface_stretched_ext(surface, x, y, width, height, 0xffffff, alpha());
}

void Drawing::surface_stretched_ext(int surface, double x, double y, double width, double height, int colour, double alpha) {
    if (!graphics.is_surface(surface)) return;
    const Picture picture = whole_texture(surface);
    put(picture, {0, 0, picture.width, picture.height}, {0, static_cast<float>(width) / picture.width},
        {0, static_cast<float>(height) / picture.height}, place_at(x, y, 0, blend(colour, alpha)));
}

}  // namespace beyond
