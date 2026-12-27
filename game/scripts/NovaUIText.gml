// Text of our pages and over the HD-2D picture (NovaUI.gml): the game's own letters without their outline, headings in a serif font,
// and the buttons between them.
//
//   NovaUI_Text(x, y, text, size, colour, align, alpha)       one line. align: 0 left of it, 0.5 in its middle, 1 right. Answers where it ends
//   NovaUI_Paragraph(x, y, text, width, size, colour, …)      several lines, answers their height
//   NovaUI_Heading(x, y, text, size, align, alpha)            a title or the name of a place
//   NovaUI_Glyph(binding, x, y, size)                         the picture of a button or a key. What it does: NovaHints.gml
//
// In a text {word} stands in the colour of key words, and {@action} is the button of a verb: "Press {@action} to lift the {pot}".
// y is the top of a line of 16 units: capitals begin 2 units below it and are 11 high, times the size.

#macro NovaSerifCharacters "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 !\"'(),-./:;?&+%"
#macro NovaSerifSize 56

function NovaUI_Characters() {
    var characters = "";
    for (var i = 32; i < 142; i++) characters += chr(i);
    return characters;
}

// Letters of the headings that move together: two letters and by how many pixels of the picture
function NovaUI_Kerning() {
    var pairs = "430247026202630269027403AC02AG02AO02AQ02AT04AU02AV06AW05AY06At03Av05Aw04Ay05DA02DV02DX02DY02Da02FA03FM02Fa04Fb02Fd02Fe02" +
        "Ff02Fh02Fi02Fk02Fl02Fp02Fr02KC02KG02KO02KQ02Kc02Kg02Ko02Kq02LT06LV06LW05LY06Lt05Lv06Lw05Ly06OA02OV02OX02OY02Oa02PA04Pa05" +
        "QA02QV02QX02QY02Qa02RC02RG02RO02RQ02RT03RU03RV04RW04RX02RY04Ra02Rc02Rg02Ro02Rq02Rt02Ru02Rv02Rw02Ry02TA04Ta05Tc03Tg03Tm02" +
        "To03Tq03UA02Ua03Um02VA06VC02VG02VO02VQ02Va09Vc03Vg03Vm03Vo03Vq03WA05Wa06Wc02Wg02Wm02Wo02Wq02XC02XG02XO02XQ02Xc02Xg02Xo02" +
        "Xq02YA06YC02YG02YO02YQ02Ya07Yb02Yc05Yd02Ye02Yf02Yg05Yh02Yi02Yk02Yl02Ym03Yo05Yp02Yq05Yr02Ys02aC02aG02aO02aQ02aT05aU03aV08" +
        "aW06aY07at04au02av05aw05ay05bT03bV03bW02bY03dT03dV03dW02dY05dx02dy02fA03fa04gT02kc02kg02ko02kq02lT08lV07lW07lY08lt06lv05" +
        "lw05ly05mT02mV03mW02mY03oT03oV03oW02oY05ox02oy02pA03pX02pY02pa03qT03qV03qW02qY05qx02qy02rT03rU02rV04rW03rY04rc02rg02ro02" +
        "rq02rv02rw02ry02tA03ta04ua02vA05va05wA04wa05yA04ya05yc02yg02yo02yq02";
    var kerning = {};
    for (var i = 1; i < string_length(pairs); i += 4) variable_struct_set(kerning, string_copy(pairs, i, 2), real(string_copy(pairs, i + 2, 2)));
    return kerning;
}

// ---- The game's letters

function NovaUI_TextWidth(text, size = 1) {
    draw_set_font(global.NovaUI.letters);
    return string_width(text) * size;
}

function NovaUI_Text(x, y, text, size = 1, colour = NovaCream, align = 0, alpha = 1) {
    if (text == "") return x;
    if (string_pos("{", text) > 0) return NovaUI_Runs(x, y, NovaUI_SplitRuns(text), size, colour, align, alpha);
    var width = NovaUI_TextWidth(text, size);
    x -= width * align;
    NovaUI_Letters(x, y, text, size, colour, alpha);
    return x + width;
}

// One line in one colour from a place on. The shade comes first, so that it lies on no letter. What is carved catches light below instead
function NovaUI_Letters(x, y, text, size, colour, alpha) {
    var ui = global.NovaUI;
    var texture = sprite_get_texture(sNovaLetters, 0);
    var texel_x = texture_get_texel_width(texture);
    var texel_y = texture_get_texel_height(texture);
    var left = NovaUI_SnapX(x) - 3 * size;
    var top = NovaUI_SnapY(y) - 2 * size;
    draw_set_font(ui.letters);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    shader_set(shd_NovaLetters);
    shader_set_uniform_f(ui.letters_u.size, 1 / texel_x, 1 / texel_y);
    shader_set_uniform_f(ui.letters_u.pixel, ui.pixels * size, texel_x, texel_y);
    shader_set_uniform_f(ui.letters_u.written, ui.written, 0.06);
    draw_set_alpha(alpha * ui.alpha);
    if (ui.ink == undefined) {
        draw_set_color(NovaShade);
        draw_text_transformed(left, top, text, size, size, 0);
    } else if (ui.ink.edge > 0) {
        var drop = max(1, round(0.5 * size * ui.pixels)) / ui.pixels;
        draw_set_alpha(alpha * ui.alpha * ui.ink.edge);
        draw_set_color(NovaWhite);
        draw_text_transformed(left, top + drop, text, size, size, 0);
        draw_set_alpha(alpha * ui.alpha);
    }
    draw_set_color(colour);
    draw_text_transformed(left, top, text, size, size, 0);
    shader_reset();
    draw_set_color(c_white);
    draw_set_alpha(1);
}

// ---- Key words and buttons in a text

// Cuts a text into runs {text, key} and buttons {binding}
function NovaUI_SplitRuns(text) {
    var runs = [];
    while (text != "") {
        var open = string_pos("{", text);
        var close = string_pos("}", text);
        if (open == 0 || close < open) {
            array_push(runs, {text: text, key: false, binding: undefined});
            break;
        }
        if (open > 1) array_push(runs, {text: string_copy(text, 1, open - 1), key: false, binding: undefined});
        var word = string_copy(text, open + 1, close - open - 1);
        if (string_char_at(word, 1) == "@") array_push(runs, {text: "", key: false, binding: NovaBinding(string_delete(word, 1, 1))});
        else array_push(runs, {text: word, key: true, binding: undefined});
        text = string_delete(text, 1, close);
    }
    return runs;
}

function NovaUI_RunsWidth(runs, size) {
    var width = 0;
    for (var i = 0; i < array_length(runs); i++) width += runs[i].binding == undefined ? NovaUI_TextWidth(runs[i].text, size) : NovaUI_GlyphWidth(runs[i].binding, 16 * size) - 3 * size;
    return width;
}

function NovaUI_Runs(x, y, runs, size = 1, colour = NovaCream, align = 0, alpha = 1) {
    if (align != 0) x -= NovaUI_RunsWidth(runs, size) * align;
    var key = global.NovaUI.ink == undefined ? NovaKeyWord : global.NovaUI.ink.key;
    for (var i = 0; i < array_length(runs); i++) {
        var run = runs[i];
        if (run.binding == undefined) {
            NovaUI_Letters(x, y, run.text, size, run.key ? key : colour, alpha);
            x += NovaUI_TextWidth(run.text, size);
        } else {
            // The spaces beside it are wide enough without its own edge
            NovaUI_Glyph(run.binding, x - 2 * size, y + 7.5 * size, 16 * size, alpha * clamp((global.NovaUI.written - x) * 0.06, 0, 1));
            x += NovaUI_GlyphWidth(run.binding, 16 * size) - 3 * size;
        }
    }
    return x;
}

// ---- Several lines

// Breaks a text into lines of a width. Lines that are broken already stay so
function NovaUI_Lines(text, width, size = 1) {
    var lines = [];
    var parts = string_split(text, "\n");
    for (var i = 0; i < array_length(parts); i++) {
        var words = string_split(parts[i], " ");
        var line = words[0];
        for (var j = 1; j < array_length(words); j++) {
            var longer = line + " " + words[j];
            if (NovaUI_RunsWidth(NovaUI_SplitRuns(NovaUI_WholeMarks(longer)), size) <= width) line = longer;
            else {
                // A mark that is open at the end of a line goes on in the next one
                var open = string_count("{", line) > string_count("}", line);
                array_push(lines, open ? line + "}" : line);
                line = (open ? "{" : "") + words[j];
            }
        }
        array_push(lines, line);
    }
    return lines;
}

function NovaUI_WholeMarks(text) { return string_count("{", text) > string_count("}", text) ? text + "}" : text; }

function NovaUI_Paragraph(x, y, text, width, size = 1, colour = NovaCream, align = 0, alpha = 1, step = 15) {
    var lines = NovaUI_Lines(text, width, size);
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(x + width * align, y + i * step * size, lines[i], size, colour, align, alpha);
    return array_length(lines) * step * size;
}

// ---- Headings

function NovaUI_HeadingWidth(text, size) {
    draw_set_font(global.NovaUI.serif);
    var width = string_width(text);
    for (var i = 1; i < string_length(text); i++) width -= global.NovaUI.kerning[$ string_copy(text, i, 2)] ?? 0;
    return width * size / NovaSerifSize;
}

// `size` is that of the font: capitals are 0.7 times as high and begin at y
function NovaUI_Heading(x, y, text, size = 18, align = 0, alpha = 1, colour = NovaWhite) {
    var ui = global.NovaUI;
    var scale = size / NovaSerifSize;
    x = NovaUI_SnapX(x - (align == 0 ? 0 : NovaUI_HeadingWidth(text, size) * align)) - 10 * scale;
    y = NovaUI_SnapY(y) - 10 * scale;
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    draw_set_font(ui.serif);
    draw_set_alpha(alpha * ui.alpha);
    shader_set(shd_NovaSerif);
    shader_set_uniform_f(ui.serif_edge, 14 * scale * ui.pixels, 0.12);
    shader_set_uniform_f(ui.serif_written, ui.written, 0.02);
    var drop = max(1, size * ui.pixels * 0.03) / ui.pixels;
    for (var pass = ui.ink == undefined ? 0 : 1; pass < 2; pass++) {
        draw_set_color(pass == 0 ? NovaShade : colour);
        // Letters that stay where the font puts them go together
        var pen = x;
        var from = 1;
        for (var i = 1; i <= string_length(text); i++) {
            var closer = i == string_length(text) ? 0 : ui.kerning[$ string_copy(text, i, 2)];
            if (closer == undefined) continue;
            var run = string_copy(text, from, i + 1 - from);
            draw_text_transformed(pen, y + (pass == 0 ? drop : 0), run, scale, scale, 0);
            pen += (string_width(run) - closer) * scale;
            from = i + 1;
        }
    }
    shader_reset();
    draw_set_color(c_white);
    draw_set_alpha(1);
    return pen + 10 * scale;
}

// ---- Buttons

function NovaUI_GlyphWidth(binding, size) {
    if (NovaGlyph(binding) >= 0) return size * min(NovaUI_GlyphScale(NovaGlyph(binding)), 1.1875);
    var letters = NovaUI_KeyPixels(size) / global.NovaUI.pixels;
    return max(size, NovaUI_TextWidth(NovaKeyLabel(binding), letters) + 5 * letters + size / 4);
}

// How much larger than the others a picture of a button is drawn. Wide buttons are low in Kenney's pictures, and nobody could read the small
// letters on them. So these take 120 of the 128 pixels that a picture has, with 16 beside them as the others have
function NovaUI_GlyphScale(frame) {
    switch (frame) {
        case 24: case 25: case 36: case 37: case 70: case 71: return 1.25; // LB, RB, and the arrows in the middle of an older controller
        case 62: case 63: return 1.5; // the two in the middle of a Steam Deck
    }
    return 1;
}

// Whole pixels of the screen for one of a letter on a key
function NovaUI_KeyPixels(size) { return max(1, round(size * global.NovaUI.pixels / 21)); }

// A cap as white as the pictures of the other buttons, with a lower edge that lies in the shade
function NovaUI_DrawKey(binding, x, y, size, width, alpha) {
    var ui = global.NovaUI;
    var letters = NovaUI_KeyPixels(size) / ui.pixels;
    var edge = size / 8;
    var top = y - 7.5 * letters;
    var ink = ui.ink;
    var colour = ink == undefined ? c_white : ink.colour;
    NovaUI_Fill(x + edge, top, width - 2 * edge, 16 * letters, merge_color(colour, c_black, 0.4), alpha, 2 * letters);
    NovaUI_Fill(x + edge, top, width - 2 * edge, 15 * letters, colour, alpha, 2 * letters);
    ui.ink = {colour: colour, edge: 0};
    NovaUI_Text(x + width / 2, top, NovaKeyLabel(binding), letters, ink == undefined ? NovaInk : #E6D2A6, 0.5, alpha);
    ui.ink = ink;
}

// What one sees of a button, for pictures that are painted again only when something on them changes
function NovaUI_GlyphKey(binding) {
    var frame = NovaGlyph(binding), colour = NovaTouch_Colour(binding);
    return frame < 0 ? NovaKeyLabel(binding) : "picture " + string(frame) + (colour == c_white ? "" : " " + string(colour));
}

// The picture of a button, or a key with its name. y is its middle
function NovaUI_Glyph(binding, x, y, size, alpha = 1, pressed = undefined) {
    var ui = global.NovaUI;
    var frame = NovaGlyph(binding);
    var width = NovaUI_GlyphWidth(binding, size);
    if (frame >= 0) {
        var extent = size * NovaUI_GlyphScale(frame);
        NovaUI_ButtonPicture(frame, NovaUI_SnapX(x + (width - extent) / 2) + extent / 2, NovaUI_SnapY(y - extent / 2) + extent / 2, extent,
            ui.ink == undefined ? NovaTouch_Colour(binding) : ui.ink.colour, alpha, pressed);
    } else NovaUI_DrawKey(binding, x, y, size, width, alpha);
    return width;
}

// One of the pictures of buttons around its middle, `pressed` or not (NovaUI_DrawGlyph)
function NovaUI_ButtonPicture(frame, x, y, size, colour, alpha, pressed = undefined) {
    var ui = global.NovaUI;
    var texture = sprite_get_texture(sNovaButtons, frame);
    var step = 128 / (size * ui.pixels) / 4;
    shader_set(shd_NovaGlyph);
    shader_set_uniform_f(ui.glyph_step, step * texture_get_texel_width(texture), step * texture_get_texel_height(texture));
    NovaUI_DrawGlyph(frame, x - size / 2, y - size / 2, size, colour, alpha * ui.alpha, pressed);
    shader_reset();
}

// From (x, y) on. Where a click on a stick has no name, `pressed` says whether the stick is down now. The picture of the click has an arrow above, that
// of the way down has it below, and the stick is the same: half of one and half of the other are a stick that nobody touches
function NovaUI_DrawGlyph(frame, x, y, extent, colour, alpha, pressed = undefined) {
    var way_down = frame == 9 ? 18 : (frame == 10 ? 22 : -1);
    if (pressed == undefined || way_down < 0) {
        draw_sprite_stretched_ext(sNovaButtons, frame, x, y, extent, extent, colour, alpha);
        return;
    }
    var scale = extent / 128;
    if (pressed) {
        // Its foot ends in row 112 and stays there
        draw_sprite_part_ext(sNovaButtons, frame, 0, 0, 128, 104, x, y + 8 * scale, scale, scale, colour, alpha);
        return;
    }
    draw_sprite_part_ext(sNovaButtons, way_down, 0, 0, 128, 52, x, y, scale, scale, colour, alpha);
    draw_sprite_part_ext(sNovaButtons, frame, 0, 52, 128, 76, x, y + 52 * scale, scale, scale, colour, alpha);
}
