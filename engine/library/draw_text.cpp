// Text, its size, and fonts. docs/PICTURE.md, "Text".
#include "library/draw.h"
#include "library/library.h"

namespace beyond {

namespace {

// --- State -----------------------------------------------------------------------------------------------------------

Value draw_set_font(Call& call) {
    drawing(call).set_font(call.whole(0));
    return {};
}
Value draw_get_font(Call& call) {
    const int font = drawing(call).font();
    return font < 0 ? Value(-1) : Value::reference(Thing::kFont, font);
}

Value draw_set_halign(Call& call) {
    drawing(call).set_horizontal_alignment(call.whole(0));
    return {};
}
Value draw_get_halign(Call& call) { return drawing(call).horizontal_alignment(); }
Value draw_set_valign(Call& call) {
    drawing(call).set_vertical_alignment(call.whole(0));
    return {};
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

Value draw_text(Call& call) {
    drawing(call).text(call.real(0), call.real(1), call.text(2));
    return {};
}
// A run of letters in screen order, from beyond_visual_line. Never turn its Hebrew a second time.
Value beyond_draw_letters(Call& call) {
    const double scale = call.real(3);
    drawing(call).text_ext_transformed(call.real(0), call.real(1), call.text(2), -1, -1, scale, scale, 0, true);
    return {};
}
Value draw_text_ext(Call& call) {
    drawing(call).text_ext(call.real(0), call.real(1), call.text(2), call.real(3), call.real(4));
    return {};
}
Value draw_text_transformed(Call& call) {
    drawing(call).text_transformed(call.real(0), call.real(1), call.text(2), call.real(3), call.real(4), call.real(5));
    return {};
}
Value draw_text_ext_transformed(Call& call) {
    drawing(call).text_ext_transformed(call.real(0), call.real(1), call.text(2), call.real(3), call.real(4), call.real(5), call.real(6),
                                       call.real(7));
    return {};
}

// --- Size ------------------------------------------------------------------------------------------------------------

Value string_width(Call& call) { return drawing(call).text_width(call.text(0)); }
Value string_height(Call& call) { return drawing(call).text_height(call.text(0)); }
Value string_width_ext(Call& call) { return drawing(call).text_width_ext(call.text(0), call.real(1), call.real(2)); }
Value string_height_ext(Call& call) { return drawing(call).text_height_ext(call.text(0), call.real(1), call.real(2)); }

// --- Fonts -----------------------------------------------------------------------------------------------------------

Value new_font(int font) { return font < 0 ? Value(-1) : Value::reference(Thing::kFont, font); }

Value font_add_sprite(Call& call) { return new_font(drawing(call).add_sprite_font(call.whole(0), call.whole(1), call.yes(2), call.whole(3))); }
Value font_add_sprite_ext(Call& call) {
    return new_font(drawing(call).add_sprite_font(call.whole(0), call.text(1).view(), call.yes(2), call.whole(3)));
}

// font_add_letters(sprite, separation): a proportional font of one of our sheets of letters. pictures/letters.txt says which letters it has, with
// all their marks.
Value font_add_letters(Call& call) {
    std::vector<uint8_t> file;
    const Drawing::Sprite* const sprite = drawing(call).find_sprite(call.whole(0));
    const Game& game = call.engine().game;
    const size_t number = static_cast<size_t>(call.whole(0));
    if (!sprite || number >= game.sprites.size() || !call.engine().files.read(LetterSheet::kFile, file)) return -1;
    const LetterSheet sheet = LetterSheet::read({reinterpret_cast<const char*>(file.data()), file.size()}, game.sprites[number].name);
    drawing(call).use_letters(call.engine().files.pack(), call.engine().texts.language());
    return new_font(drawing(call).add_letters(call.whole(0), sheet, call.whole(1), game.sprites[number].name));
}

const Drawing::Font* font(Call& call) { return drawing(call).find_font(call.whole(0)); }

Value font_exists(Call& call) { return font(call) ? 1 : 0; }
Value font_get_name(Call& call) { return font(call) ? font(call)->name : std::string_view(); }
Value font_get_size(Call& call) { return font(call) ? font(call)->size : 0; }
Value font_get_first(Call& call) { return font(call) ? font(call)->first : 0; }
Value font_get_last(Call& call) { return font(call) ? font(call)->last : 0; }

const Function draw_text_functions[] = {
    {"draw_set_font", 1, 1, draw_set_font},
    {"draw_get_font", 0, 0, draw_get_font},
    {"draw_set_halign", 1, 1, draw_set_halign},
    {"draw_get_halign", 0, 0, draw_get_halign},
    {"draw_set_valign", 1, 1, draw_set_valign},
    {"beyond_draw_letters", 4, 4, beyond_draw_letters},
    {"draw_text", 3, 3, draw_text},
    {"draw_text_ext", 5, 5, draw_text_ext},
    {"draw_text_transformed", 6, 6, draw_text_transformed},
    {"draw_text_ext_transformed", 8, 8, draw_text_ext_transformed},
    {"string_width", 1, 1, string_width},
    {"string_height", 1, 1, string_height},
    {"string_width_ext", 3, 3, string_width_ext},
    {"string_height_ext", 3, 3, string_height_ext},
    {"font_add_sprite", 4, 4, font_add_sprite},
    {"font_add_sprite_ext", 4, 4, font_add_sprite_ext},
    {"font_add_letters", 2, 2, font_add_letters},
    {"font_exists", 1, 1, font_exists},
    {"font_get_name", 1, 1, font_get_name},
    {"font_get_size", 1, 1, font_get_size},
    {"font_get_first", 1, 1, font_get_first},
    {"font_get_last", 1, 1, font_get_last},
};

}  // namespace

void add_draw_text_functions(Scripts& scripts) { scripts.add(draw_text_functions); }

}  // namespace beyond
