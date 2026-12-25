// Colour and alpha, shapes, and clearing the target. docs/PICTURE.md, "Shapes" and "State".
#include <vector>

#include "library/draw.h"
#include "library/library.h"
#include "script/convert.h"

namespace beyond {

namespace {

// --- Colour and alpha ------------------------------------------------------------------------------------------------

Value draw_set_color(Call& call) {
    drawing(call).set_colour(colour(call, 0));
    return {};
}
Value draw_get_color(Call& call) { return drawing(call).colour(); }

Value draw_set_alpha(Call& call) {
    drawing(call).set_alpha(call.real(0));
    return {};
}
Value draw_get_alpha(Call& call) { return static_cast<float>(drawing(call).alpha()); }  // measured: in 32 bits

Value draw_clear(Call& call) {
    drawing(call).clear(colour(call, 0));
    return {};
}
Value draw_clear_alpha(Call& call) {
    drawing(call).clear(colour(call, 0), call.real(1));
    return {};
}

// --- Shapes ----------------------------------------------------------------------------------------------------------

Value draw_rectangle(Call& call) {
    drawing(call).rectangle(call.real(0), call.real(1), call.real(2), call.real(3), call.yes(4));
    return {};
}
Value draw_circle(Call& call) {
    drawing(call).circle(call.real(0), call.real(1), call.real(2), call.yes(3));
    return {};
}
Value draw_ellipse(Call& call) {
    drawing(call).ellipse(call.real(0), call.real(1), call.real(2), call.real(3), call.yes(4));
    return {};
}
Value draw_triangle(Call& call) {
    drawing(call).triangle(call.real(0), call.real(1), call.real(2), call.real(3), call.real(4), call.real(5), call.yes(6));
    return {};
}
Value draw_line(Call& call) {
    drawing(call).line(call.real(0), call.real(1), call.real(2), call.real(3));
    return {};
}

// NovaPen_Draw(POINTS, X, Y, XSCALE, YSCALE, WIDTH), for the game's own scripts: Drawing::pen, with the points as an array of x, y, x, y and so on.
Value pen_draw(Call& call) {
    const Array* const array = call.array(0);
    if (!array) return {};
    std::vector<float> points;
    points.reserve(array->values.size());
    for (const Value& value : array->values) {
        double number = 0;
        if (!to_real(value, number)) return call.fail("the array has something that is no number");
        points.push_back(static_cast<float>(number));
    }
    drawing(call).pen(points, call.real(1), call.real(2), call.real(3), call.real(4), call.real(5));
    return {};
}

const Function draw_shape_functions[] = {
    {"draw_set_color", 1, 1, draw_set_color},
    {"draw_get_color", 0, 0, draw_get_color},
    {"draw_set_alpha", 1, 1, draw_set_alpha},
    {"draw_get_alpha", 0, 0, draw_get_alpha},
    {"draw_clear", 1, 1, draw_clear},
    {"draw_clear_alpha", 2, 2, draw_clear_alpha},
    {"draw_rectangle", 5, 5, draw_rectangle},
    {"draw_circle", 4, 4, draw_circle},
    {"draw_ellipse", 5, 5, draw_ellipse},
    {"draw_triangle", 7, 7, draw_triangle},
    {"draw_line", 4, 4, draw_line},
    {"NovaPen_Draw", 6, 6, pen_draw},
};

}  // namespace

void add_draw_shape_functions(Scripts& scripts) { scripts.add(draw_shape_functions); }

}  // namespace beyond
