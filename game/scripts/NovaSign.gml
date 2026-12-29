// Two words that players need stand in pictures of the original: "SOLD OUT" in an empty shop and "LIFE" over the hearts of the flat view. A language with
// the same word has these pictures. For the others the word comes from game/text and stands on the same board, in letters that are five pixels high.

// The board of an empty shop, as a sprite like sSoldOut: 34 pixels wide, or as wide as its word needs. Not while something is drawn
function NovaSign_SoldOut() {
    static made = {};  // one for each word
    var text = Say("play.shop.sold_out");
    if (text == "SOLD OUT") return sSoldOut;
    if (variable_struct_exists(made, text)) return made[$ text];

    draw_set_font(global.Font_Small);
    var word = string_width(text), wide = 34 + max(0, ceil((word - 26) / 2) * 2), middle = wide / 2;
    var board = surface_create(wide, 17);
    surface_set_target(board);
    draw_clear_alpha(c_black, 0);
    // The original has 16 rows. Its letters are lower, so the eighth of them is there twice
    var rows = [[0, 8, 0], [7, 9, 8]];
    for (var i = 0; i < 2; i++) {
        var from = rows[i][0], high = rows[i][1], y = rows[i][2];
        draw_sprite_part_ext(sSoldOut, 0, 9, from, 1, high, 8, y, wide - 16, 1, c_white, 1);
        draw_sprite_part(sSoldOut, 0, 0, from, 8, high, 0, y);
        draw_sprite_part(sSoldOut, 0, 26, from, 8, high, wide - 8, y);
        draw_sprite_part(sSoldOut, 0, 14, from, 6, high, middle - 3, y);
    }
    draw_set_color(make_color_rgb(40, 40, 40));
    draw_rectangle(3, 6, wide - 4, 11, false);
    draw_set_color(c_white);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    draw_text(middle - word div 2, beyond_line_words(text) == undefined ? 6 : 3, text);
    surface_reset_target();
    made[$ text] = sprite_create_from_surface(board, 0, 0, wide, 17, false, false, middle, 17);
    surface_free(board);
    return made[$ text];
}

// The word between two dashes, 42 pixels wide
function NovaSign_Life(x, y, color, alpha) {
    var text = Say("play.hearts.life");
    if (text == "LIFE") {
        draw_sprite_ext(sHUD_Life, 0, x, y, 1, 1, 0, color, alpha);
        return;
    }
    draw_set_font(global.Font_Small);
    draw_set_color(color);
    var word = string_width(text), dash = clamp((42 - word) div 2 - 2, 0, 10);
    if (dash > 0) {
        draw_sprite_part_ext(sHUD_Life, 0, 0, 0, dash, 6, x, y, 1, 1, color, alpha);
        draw_sprite_part_ext(sHUD_Life, 0, 42 - dash, 0, dash, 6, x + 42 - dash, y, 1, 1, color, alpha);
    }
    draw_text(x + (42 - word) div 2, y - (beyond_line_words(text) == undefined ? 0 : 3), text);
    draw_set_color(c_white);
}
