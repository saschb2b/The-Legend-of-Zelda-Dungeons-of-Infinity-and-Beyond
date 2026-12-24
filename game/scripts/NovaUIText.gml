// Text of our pages and over the HD-2D picture (NovaUI.gml): the game's own letters without their outline, headings in a serif font,
// and the buttons between them.
//
//   NovaUI_Text(x, y, text, size, colour, align, alpha)       one line. align: 0 left of it, 0.5 in its middle, 1 right. Answers where it ends
//   NovaUI_Paragraph(x, y, text, width, size, colour, …)      several lines, answers their height
//   NovaUI_Heading(x, y, text, size, align, alpha)            a title or the name of a place
//   NovaUI_Hint(x, y, binding, label), NovaUI_Hints(…)        what a button does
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

// ---- Buttons and what they do

function NovaUI_GlyphWidth(binding, size) {
    return NovaGlyph(binding) >= 0 ? size : max(size, NovaUI_TextWidth(NovaKeyLabel(binding), size / 20) + size * 0.5);
}

// The picture of a button, or a key with its name. y is its middle
function NovaUI_Glyph(binding, x, y, size, alpha = 1) {
    var ui = global.NovaUI;
    var frame = NovaGlyph(binding);
    var width = NovaUI_GlyphWidth(binding, size);
    if (frame >= 0) {
        x = NovaUI_SnapX(x);
        var top = NovaUI_SnapY(y - size / 2);
        var texture = sprite_get_texture(sNovaButtons, frame);
        var step = 128 / (size * ui.pixels) / 4;
        shader_set(shd_NovaGlyph);
        shader_set_uniform_f(ui.glyph_step, step * texture_get_texel_width(texture), step * texture_get_texel_height(texture));
        draw_sprite_stretched_ext(sNovaButtons, frame, x, top, size, size, ui.ink == undefined ? c_white : ui.ink.colour, alpha * ui.alpha);
        shader_reset();
    } else {
        NovaUI_Glass(NovaGlass.Button, x, y - size * 0.4, width, size * 0.8, alpha);
        NovaUI_Text(x + width / 2 + 0.5, y - size * 0.375, NovaKeyLabel(binding), size / 20, NovaCream, 0.5, alpha);
    }
    return width;
}

// The label comes first, then its buttons, as everywhere in our pages. y is the middle of the row. Answers the width
function NovaUI_HintWidth(prompt, label, size) {
    var width = NovaUI_GlyphWidth(prompt.binding, 16 * size);
    if (variable_struct_exists(prompt, "binding2")) width += 2 * size + NovaUI_GlyphWidth(prompt.binding2, 16 * size);
    return width + (label == "" ? 0 : NovaUI_TextWidth(label, size) + 3 * size);
}

function NovaUI_Hint(x, y, prompt, size = 0.95, alpha = 1) {
    if (prompt.label != "") x = NovaUI_Text(x, y - 7.5 * size, prompt.label, size, NovaCream, 0, alpha) + 3 * size;
    x += NovaUI_Glyph(prompt.binding, x, y, 16 * size, alpha);
    if (variable_struct_exists(prompt, "binding2")) NovaUI_Glyph(prompt.binding2, x + 2 * size, y, 16 * size, alpha);
}

// Several of them, {binding, label} with an optional binding2 and reserve (the longest label it can have), ending at `right`
function NovaUI_Hints(prompts, right, y, size = 0.95, available = 10000, gap = 9, alpha = 1) {
    var total = max(0, array_length(prompts) - 1) * gap;
    for (var i = 0; i < array_length(prompts); i++) total += NovaUI_HintWidth(prompts[i], prompts[i][$ "reserve"] ?? prompts[i].label, size);
    var fit = min(1, available / max(1, total));
    var x = right;
    for (var i = array_length(prompts) - 1; i >= 0; i--) {
        var prompt = prompts[i];
        NovaUI_Hint(x - NovaUI_HintWidth(prompt, prompt.label, size * fit), y, prompt, size * fit, alpha);
        x -= NovaUI_HintWidth(prompt, prompt[$ "reserve"] ?? prompt.label, size * fit) + gap * fit;
    }
    return x;
}
