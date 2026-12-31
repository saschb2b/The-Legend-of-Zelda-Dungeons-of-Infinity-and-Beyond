// Text of our pages and over the HD-2D picture (NovaUI.gml): the game's own letters without their outline, headings in a serif font,
// and the buttons between them. In Clear menus and over the world the same functions use the smooth letters wherever they have all the signs.
//
//   NovaUI_Text(x, y, text, size, colour, align, alpha)       one line. align: 0 left of it, 0.5 in its middle, 1 right. Answers where it ends
//   NovaUI_Paragraph(x, y, text, width, size, colour, …)      several lines, answers their height
//   NovaUI_Heading(x, y, text, size, align, alpha)            a title or the name of a place
//   NovaUI_Glyph(binding, x, y, size)                         the picture of a button or a key. What it does: NovaHints.gml
//
// In a text {word} stands in the colour of key words, and {@action} is the button of a verb: "Press {@action} to lift the {pot}".
// y is the top of a line of 16 units: capitals begin 2 units below it and are 11 high, times the size.

#macro NovaSerifSize 56  // of the letters in the pictures of both smooth fonts
// The denser menu pages use smaller letters than the prompts in the room. Keep their centres on the same line.
#macro NovaSmoothSize (global.NovaUI.lettering == NovaLettering.Clear ? 15 : 17)
#macro NovaButtonWhite #F8F2E4 // as warm as the words beside them

// ---- The game's letters

function NovaUI_TextWidth(text, size = 1) {
    var width = NovaUI_SmoothWidth(text);
    return (width >= 0 ? width : NovaUI_GameWidth(text)) * size;
}

function NovaUI_GameWidth(text) {
    draw_set_font(global.NovaUI.letters);
    return string_width(text);
}

// `size`, or as much smaller as this text needs it to have room: words of another language are longer. How much space each text has stands in
// game/text/en/space.txt
function NovaUI_Fitting(text, width, size = 1) { return min(size, width / max(1, NovaUI_TextWidth(text))); }

function NovaUI_Text(x, y, text, size = 1, colour = NovaCream, align = 0, alpha = 1) {
    if (text == "") return x;
    if (string_pos("{", text) > 0) return NovaUI_Runs(x, y, NovaUI_SplitRuns(text), size, colour, align, alpha);
    text = beyond_visual_line(text);
    var width = NovaUI_TextWidth(text, size);
    x -= width * align;
    NovaUI_Letters(x, y, text, size, colour, alpha);
    return x + width;
}

// One line in one colour from a place on. The shade comes first, so that it lies on no letter. What is carved catches light below instead
function NovaUI_Letters(x, y, text, size, colour, alpha) {
    var ui = global.NovaUI;
    if (NovaUI_SmoothWidth(text) >= 0) {
        var top = ui.lettering == NovaLettering.Clear ? 2.65 : 2;
        NovaUI_DrawDistances(ui.smooth_letters, x, y + top * size, text, NovaSmoothSize * size, colour, alpha);
        return;
    }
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
    shader_set_uniform_f(ui.letters_u.written, ui.written, 0.06 * ui.writing);
    draw_set_alpha(alpha * ui.alpha);
    if (ui.ink == undefined) {
        draw_set_color(NovaShade);
        beyond_draw_letters(left, top, text, size);
    } else if (ui.ink.edge > 0) {
        var drop = max(1, round(0.5 * size * ui.pixels)) / ui.pixels;
        draw_set_alpha(alpha * ui.alpha * ui.ink.edge);
        draw_set_color(NovaWhite);
        beyond_draw_letters(left, top + drop, text, size);
        draw_set_alpha(alpha * ui.alpha);
    }
    draw_set_color(colour);
    beyond_draw_letters(left, top, text, size);
    shader_reset();
    draw_set_color(c_white);
    draw_set_alpha(1);
}

// ---- Key words and buttons in a text

// Cuts a text into runs {text, key} and buttons {binding}
function NovaUI_SplitRuns(text) {
    // The positions of buttons and gold words depend on both sides of each mark.
    text = beyond_visual_line(text);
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
        if (word == "@join") array_push(runs, {text: "", key: false, binding: input_binding_gamepad_button(gp_start)});
        else if (string_pos("@", word) > 0) array_push(runs, {text: "", key: false, binding: NovaBinding(string_delete(word, 1, string_pos("@", word)))});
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
            NovaUI_Glyph(run.binding, x - 2 * size, y + 7.5 * size, 16 * size, alpha * clamp((global.NovaUI.written - x) * 0.06 * global.NovaUI.writing, 0, 1));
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
        var signs = beyond_line_words(parts[i]);
        if (signs != undefined) {
            lines = array_concat(lines, NovaWords_Wrap(signs, width, size, false));
            continue;
        }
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
    if (align == 0 && beyond_right_to_left(text)) align = 1;
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(x + width * align, y + i * step * size, lines[i], size, colour, align, alpha);
    return array_length(lines) * step * size;
}

// ---- Letters whose pictures are distances to their edge, for headings and over the world

// A text in these letters, as large as a font of size 1: how wide it is, whether the letters have all of its signs, and its parts with their places. A new part begins where two
// letters stand closer than the font puts them. All of that is kept, as the words over the world are drawn in every picture
function NovaUI_Distances(look, text) {
    var known = look.known[$ text];
    if (known != undefined) return known;
    draw_set_font(look.letters);
    known = {parts: [], places: [], width: 0, whole: true};
    var plain = beyond_plain(text), from = 1, pen = 0; // É stands as close to its neighbours as E does
    for (var i = 1; i <= string_length(text); i++) {
        if (string_width(string_char_at(text, i)) <= 0) known.whole = false;
        var closer = i == string_length(text) ? 0 : look.kerning[$ string_copy(plain, i, 2)];
        if (closer == undefined) continue;
        var part = string_copy(text, from, i + 1 - from);
        array_push(known.parts, part);
        array_push(known.places, pen / NovaSerifSize);
        pen += string_width(part) - closer;
        from = i + 1;
    }
    known.width = pen / NovaSerifSize;
    if (variable_struct_names_count(look.known) >= 400) look.known = {};
    look.known[$ text] = known;
    return known;
}

// Capitals begin at (x, y). Every stroke is `look.bold` pixels of the screen wider than in the font. The shade comes first, `look.shades` times, and lies so much of the
// size deeper as `look.drop` says. Answers where the text ends
function NovaUI_DrawDistances(look, x, y, text, size, colour, alpha) {
    var ui = global.NovaUI, scale = size / NovaSerifSize, drop = look.drop == 0 ? 0 : max(1, size * ui.pixels * look.drop) / ui.pixels, known = NovaUI_Distances(look, text);
    x = NovaUI_SnapX(x) - 10 * scale;
    y = NovaUI_SnapY(y) - 10 * scale;
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    draw_set_font(look.letters);
    draw_set_alpha(alpha * ui.alpha);
    shader_set(shd_NovaSerif);
    shader_set_uniform_f(ui.serif_edge, 14 * scale * ui.pixels, look.bold);
    shader_set_uniform_f(ui.serif_written, ui.written, 0.02 * ui.writing);
    for (var pass = ui.ink == undefined ? look.shades : 0; pass >= 0; pass--) {
        draw_set_color(pass > 0 ? NovaShade : colour);
        for (var i = 0; i < array_length(known.parts); i++) beyond_draw_letters(x + known.places[i] * size, y + (pass > 0 ? drop : 0), known.parts[i], scale);
    }
    shader_reset();
    draw_set_color(c_white);
    draw_set_alpha(1);
    return x + known.width * size + 10 * scale;
}

function NovaUI_HeadingWidth(text, size) { return NovaUI_Distances(global.NovaUI.heading, text).width * size; }

// `size` is that of the font: capitals are 0.7 times as high and begin at y
function NovaUI_Heading(x, y, text, size = 18, align = 0, alpha = 1, colour = NovaWhite) {
    text = beyond_visual_line(text);
    return NovaUI_DrawDistances(global.NovaUI.heading, x - (align == 0 ? 0 : NovaUI_HeadingWidth(text, size) * align), y, text, size, colour, alpha);
}

// How wide a text is in the smooth letters of the world, or -1 if they lack one of its signs. They have those of Western Europe
function NovaUI_SmoothWidth(text) {
    if (global.NovaUI.lettering == NovaLettering.Classic || text == "") return -1;
    var known = NovaUI_Distances(global.NovaUI.smooth_letters, text);
    return known.whole ? known.width * NovaSmoothSize : -1;
}

// ---- Buttons

function NovaUI_GlyphWidth(binding, size) {
    if (NovaGlyph(binding) >= 0) return size * min(NovaUI_GlyphScale(NovaGlyph(binding)), 1.1875);
    var letters = NovaUI_KeyPixels(size) / global.NovaUI.pixels;
    return max(size, (NovaUI_GameWidth(NovaKeyLabel(binding)) + 5) * letters + size / 4);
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

// A cap as white as the pictures of the other buttons, with a lower edge that lies in the shade. It has the game's letters everywhere, as those have Kenney's
function NovaUI_DrawKey(binding, x, y, size, width, alpha) {
    var ui = global.NovaUI;
    var letters = NovaUI_KeyPixels(size) / ui.pixels;
    var edge = size / 8;
    var top = y - 7.5 * letters;
    var ink = ui.ink, lettering = ui.lettering;
    var colour = ink == undefined ? NovaButtonWhite : ink.colour;
    NovaUI_Fill(x + edge, top, width - 2 * edge, 16 * letters, merge_color(colour, c_black, 0.4), alpha, 2 * letters);
    NovaUI_Fill(x + edge, top, width - 2 * edge, 15 * letters, colour, alpha, 2 * letters);
    ui.ink = {colour: colour, edge: 0};
    ui.lettering = NovaLettering.Classic;
    NovaUI_Text(x + width / 2, top, NovaKeyLabel(binding), letters, ink == undefined ? NovaInk : #E6D2A6, 0.5, alpha);
    ui.ink = ink;
    ui.lettering = lettering;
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
            ui.ink == undefined ? NovaUI_ButtonColour(binding) : ui.ink.colour, alpha, pressed);
    } else NovaUI_DrawKey(binding, x, y, size, width, alpha);
    return width;
}

function NovaUI_ButtonColour(binding) {
    var colour = NovaTouch_Colour(binding);
    return colour == c_white ? NovaButtonWhite : colour;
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
