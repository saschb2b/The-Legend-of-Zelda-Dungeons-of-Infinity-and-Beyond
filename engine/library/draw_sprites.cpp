// Drawing sprites: GameMaker's draw_self and draw_sprite*. docs/PICTURE.md, "Sprites".
#include "library/draw.h"
#include "library/library.h"

namespace beyond {

namespace {

// Argument 1 of all these functions. Below 0 it stands for the picture that the calling instance shows.
double picture(Call& call) {
    const double number = call.real(1);
    if (number >= 0) return number;
    const Instance* instance = call.instance();
    return instance ? static_cast<double>(instance->image_index) : 0;
}

Value draw_self(Call& call) {
    if (const Instance* instance = call.instance()) call.engine().picture.draw_self(*instance);
    return {};
}

Value draw_sprite(Call& call) {
    drawing(call).sprite(call.whole(0), picture(call), call.real(2), call.real(3));
    return {};
}

Value draw_sprite_ext(Call& call) {
    drawing(call).sprite_ext(call.whole(0), picture(call), call.real(2), call.real(3), call.real(4), call.real(5), call.real(6),
                             colour(call, 7), call.real(8));
    return {};
}

Value draw_sprite_part(Call& call) {
    drawing(call).sprite_part(call.whole(0), picture(call), call.real(2), call.real(3), call.real(4), call.real(5), call.real(6), call.real(7));
    return {};
}

Value draw_sprite_part_ext(Call& call) {
    drawing(call).sprite_part_ext(call.whole(0), picture(call), call.real(2), call.real(3), call.real(4), call.real(5), call.real(6),
                                  call.real(7), call.real(8), call.real(9), colour(call, 10), call.real(11));
    return {};
}

Value draw_sprite_stretched(Call& call) {
    drawing(call).sprite_stretched(call.whole(0), picture(call), call.real(2), call.real(3), call.real(4), call.real(5));
    return {};
}

Value draw_sprite_stretched_ext(Call& call) {
    drawing(call).sprite_stretched_ext(call.whole(0), picture(call), call.real(2), call.real(3), call.real(4), call.real(5),
                                       colour(call, 6), call.real(7));
    return {};
}

const Function draw_sprite_functions[] = {
    {"draw_self", 0, 0, draw_self},
    {"draw_sprite", 4, 4, draw_sprite},
    {"draw_sprite_ext", 9, 9, draw_sprite_ext},
    {"draw_sprite_part", 8, 8, draw_sprite_part},
    {"draw_sprite_part_ext", 12, 12, draw_sprite_part_ext},
    {"draw_sprite_stretched", 6, 6, draw_sprite_stretched},
    {"draw_sprite_stretched_ext", 8, 8, draw_sprite_stretched_ext},
};

}  // namespace

void add_draw_sprite_functions(Scripts& scripts) { scripts.add(draw_sprite_functions); }

}  // namespace beyond
