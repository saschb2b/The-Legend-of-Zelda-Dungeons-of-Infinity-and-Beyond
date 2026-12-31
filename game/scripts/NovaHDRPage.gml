// Options > Display > HDR brightness: how bright white is, and how bright the brightest light may be, on a display with HDR.
//
// A dark wall shows both at once: a page to read, which is as white as anything that is no light, a flame, and a window full of light with a small sun in
// it. That light is the brightest that the game ever has, and the sun is as bright as the player's number says. A display that cannot do more than the number
// shows both as the same, so the sun disappears just where the number is right. The guidelines for games of the HDR Gaming Interest Group do it like that.
//
// Automatic is what the system says of white and what the display says of itself. X goes back to that for both.

#macro NovaHDRPageRows 2
#macro NovaHDRMost 4.926    // so many times white is the brightest light of the game (HdrPicture::kBrightest)
#macro NovaHDRStraight 0.7  // up to this part of it light is as bright as it is drawn, and from there on softly less (HdrPicture::draw_light)

// The brightest light, in candelas for a square metre. 0 for what the display says
function NovaHDR_Lights() {
    static lights = [0, 200, 250, 300, 350, 400, 450, 500, 600, 700, 800, 900, 1000, 1200, 1400, 1600, 1800, 2000, 2500];
    return lights;
}

// lit: how far the window full of light is there. gone: steps since the picture is no longer made for such a display
function NovaHDRPage_New() { return {focus: 0, cursor: NovaUI_NewCursor(), lit: NovaUI_NewMotion(), gone: 0}; }

function NovaHDRPage_Names() {
    static names = [Say("options.hdr_page.white"), Say("options.hdr_page.light")];
    return names;
}

function NovaHDRPage_Numbers(row) { return row == 0 ? NovaHDR_Whites() : NovaHDR_Lights(); }
function NovaHDRPage_Get(row) { return row == 0 ? global.NovaHDR.white : global.NovaHDR.light; }

// What Automatic stands for. 0 if nobody knows
function NovaHDRPage_System(row) { return row == 0 ? NovaWindow_HdrWhite() : NovaWindow_HdrLight(); }

function NovaHDRPage_White() {
    if (global.NovaHDR.white > 0) return global.NovaHDR.white;
    return NovaWindow_HdrWhite() > 0 ? NovaWindow_HdrWhite() : 203;
}

// Light that is hardly brighter than white is none, and more than the brightest of the game changes nothing: the sun is gone there on every display
function NovaHDRPage_MayBe(row, number) {
    if (row == 0 || number == 0) return true;
    var part = number / NovaHDRPage_White();
    return part >= 1.2 && part < 1.2 * NovaHDRMost;
}

function NovaHDRPage_Set(row, number) {
    if (row == 0) NovaHDR_Choose(global.NovaHDR.wanted, number, global.NovaHDR.light);
    else NovaHDR_Choose(global.NovaHDR.wanted, global.NovaHDR.white, number);
    // White has gone past the other number, or far below it
    if (row == 0 && !NovaHDRPage_MayBe(1, global.NovaHDR.light)) NovaHDRPage_Set(1, NovaHDRPage_Nearest(global.NovaHDR.light));
}

function NovaHDRPage_Nearest(number) {
    var lights = NovaHDR_Lights(), best = 0;
    for (var i = 1; i < array_length(lights); i++) {
        if (NovaHDRPage_MayBe(1, lights[i]) && (best == 0 || abs(lights[i] - number) < abs(best - number))) best = lights[i];
    }
    return best;
}

// The next number that way, or the same at the end
function NovaHDRPage_Next(row, way) {
    var numbers = NovaHDRPage_Numbers(row), number = NovaHDRPage_Get(row);
    for (var i = array_get_index(numbers, number) + way; i >= 0 && i < array_length(numbers); i += way) {
        if (NovaHDRPage_MayBe(row, numbers[i])) return numbers[i];
    }
    return number;
}

function NovaHDRPage_Defaults() { NovaHDR_Choose(global.NovaHDR.wanted, 0, 0); }

// Whether the player leaves it, or the display with HDR is gone for good. It goes for a moment while the window moves
function NovaHDRPage_Step(page, close, way, defaults) {
    NovaHDR_Look();
    page.gone = global.NovaHDR.there == 2 ? 0 : page.gone + 1;
    if (close || page.gone > 180) {
        audio_play_sound(Sound_Throw, 1, false);
        input_clear_momentary(true);
        return true;
    }
    if (way.y != 0) page.focus = (page.focus + way.y + NovaHDRPageRows) mod NovaHDRPageRows;
    if (way.x != 0) NovaHDRPage_Set(page.focus, NovaHDRPage_Next(page.focus, way.x));
    if (defaults) NovaHDRPage_Defaults();
    if (way.x != 0 || way.y != 0 || defaults) audio_play_sound(Sound_Text, 1, false);
    return false;
}

function NovaHDRPage_Says(row) {
    var number = NovaHDRPage_Get(row), known = round(NovaHDRPage_System(row));
    if (number > 0) return Say("options.hdr_white.nits", {number: number});
    return known > 0 ? Say("options.hdr_page.automatic", {number: known}) : Say("options.hdr_white.automatic");
}

// ---- The picture

// On the glass of a phone a row is as high as a finger, and the wall gets what is left
function NovaHDRPage_Layout() {
    var layout = NovaMenu_Layout(), row = max(19.5, NovaMenu_Finger()), rows = NovaHDRPageRows * row + 8, height = NovaMenu_Bottom() - layout.top;
    return {x: layout.left, y: layout.top, width: layout.width, wall: height - rows - 5, rows_y: layout.top + height - rows, rows: rows, row: row,
        value: layout.right - 78, far: 66};
}

function NovaHDRPage_Draw(page) {
    var layout = NovaHDRPage_Layout();
    NovaUI_Panel(layout.x, layout.y, layout.width, layout.wall);
    NovaHDRPage_DrawWall(page, layout.x + 4, layout.y + 4, layout.width - 8, layout.wall - 8);
    NovaUI_Panel(layout.x, layout.rows_y, layout.width, layout.rows);
    for (var row = 0; row < NovaHDRPageRows; row++) {
        var y = layout.rows_y + 4 + row * layout.row, chosen = page.focus == row, said = NovaHDRPage_Says(row), name = NovaHDRPage_Names()[row];
        var size = NovaUI_Fitting(said, 2 * layout.far - 14);
        NovaUI_Row(layout.x + 15, y, layout.width - 170, layout.row, name, chosen, "", NovaUI_Fitting(name, layout.width - 170, 1.05));
        NovaUI_Text(layout.value, y + layout.row / 2 - 7.5 * size, said, size, chosen ? NovaGold : NovaQuiet, 0.5);
        if (chosen) NovaMenu_Arrows(layout.value - layout.far, layout.value + layout.far, y + layout.row / 2);
        NovaHDRPage_Tap(page, row, layout, y);
    }
    NovaUI_Cursor(page.cursor, layout.x + 8, layout.rows_y + 5 + page.focus * layout.row, layout.width - 16, layout.row - 2);
}

// The first tap chooses a row, and from then on its arrows are there
function NovaHDRPage_Tap(page, row, layout, y) {
    var at = NovaTap_At(layout.x, y, layout.width, layout.row);
    if (at < 0) return;
    if (page.focus == row) NovaTap_Value(layout.x + at * layout.width, layout.value, layout.far);
    else NovaHDRPage_Look(page, row);
}

function NovaHDRPage_Look(page, row) {
    if (page.focus != row) audio_play_sound(Sound_Text, 1, false);
    page.focus = row;
}

// Stone in the dark, and what hangs on it. What is written there says what to look for
function NovaHDRPage_DrawWall(page, x, y, width, height) {
    NovaUI_Fill(x, y, width, height, #0B0910, 1, 2);
    NovaHDRPage_DrawStones(x, y, width, height);
    NovaHDRPage_DrawFlame(x + 52, y + height - 12);
    NovaHDRPage_DrawPaper(page, x + 100, y + 6, 148, height - 12);
    // It is only lit while its number is chosen, so that nobody has to read beside it
    var size = 66, light_x = x + width - 84, light_y = y + (height - size) / 2, lit = NovaUI_Ease(NovaUI_Move(page.lit, page.focus == 1, 12));
    gpu_set_blendmode(bm_add);
    NovaSoft_Draw(NovaSoft.Pool, light_x - 52, light_y - 52, size + 104, size + 104, #8A8A96, 0.42 * lit);
    gpu_set_blendmode(bm_normal);
    NovaUI_Fill(light_x - 3, light_y - 3, size + 6, size + 6, #1A1620, 1, 2);
    NovaUI_Fill(light_x, light_y, size, size, #0E0C14, 1, 0, 0.12);
    draw_set_alpha(global.NovaUI.alpha);
    draw_set_color(#2E2A3A);
    NovaHDRPage_DrawSun(light_x, light_y, size);
    draw_set_alpha(1);
    draw_set_color(c_white);
    if (lit > 0) NovaHDRPage_DrawLight(light_x, light_y, size, lit);
    if (NovaTap_On(light_x - 3, light_y - 3, size + 6, size + 6)) NovaHDRPage_Look(page, 1);
}

function NovaHDRPage_DrawStones(x, y, width, height) {
    var high = 19, wide = 38;
    for (var row = 0; row * high < height; row++) {
        for (var i = -1; i * wide < width; i++) {
            var from = x + i * wide + (row mod 2) * wide / 2, left = max(x, from), right = min(x + width, from + wide);
            var top = y + row * high, bottom = min(y + height, top + high);
            if (right - left < 3 || bottom - top < 3) continue;
            var tone = 20 + (row * 7 + i * 13) mod 6;
            NovaUI_Fill(left + 0.5, top + 0.5, right - left - 1, bottom - top - 1, make_color_rgb(tone, tone - 2, tone + 5), 1, 1.2, 0.05);
        }
    }
}

// With its light on the stones. x is its middle, y where it stands
function NovaHDRPage_DrawFlame(x, y) {
    var flicker = 0.92 + 0.05 * sin(current_time / 170) + 0.03 * sin(current_time / 61), scale = 4, flame = y - 8.4 * scale;
    gpu_set_blendmode(bm_add);
    NovaSoft_Draw(NovaSoft.Pool, x - 82, flame - 74, 164, 150, #7A3812, 0.55 * flicker);
    gpu_set_blendmode(bm_normal);
    NovaStage_Shade(x, y + 1, 70, 0.8);
    NovaUI_Sprite(sTorch_Lit, (current_time div 130) mod 4, x - 8 * scale, y - 16 * scale, scale, 1, c_white, 0.3);
    gpu_set_blendmode(bm_add);
    NovaSoft_Draw(NovaSoft.Pool, x - 50, flame - 44, 100, 92, #C86828, 0.26 * flicker);
    NovaSoft_Draw(NovaSoft.Pool, x - 21, flame - 20, 42, 38, #FFB860, 0.30 * flicker);
    NovaSoft_Draw(NovaSoft.Pool, x - 12, flame - 11, 24, 24, #FFF0D0, 0.30 * flicker);
    gpu_set_blendmode(bm_normal);
}

// As high as the longer one of its two texts needs it, so that it stays as it is when the other row is chosen. Where a language needs more than there is
// room for, its letters are smaller
function NovaHDRPage_DrawPaper(page, x, y, width, room) {
    var texts = [Say("options.hdr_page.white.help"), Say("options.hdr_page.light.help")], size = 0.9, inside = width - 26, lines = 0;
    while (true) {
        lines = max(array_length(NovaUI_Lines(texts[0], inside, size)), array_length(NovaUI_Lines(texts[1], inside, size)));
        if (size < 0.7 || 40 + lines * 14 * size <= room) break;
        size -= 0.04;
    }
    var height = min(room, 40 + lines * 14 * size), top = y + (room - height) / 2;
    NovaParchment_DrawKept(x, top, width, height, 7, {worn: 0.8, folds_x: 1, folds_y: 1, shade: 5});
    NovaParchment_BeginInk();
    var name = NovaHDRPage_Names()[page.focus];
    NovaUI_Text(x + 13, top + 9, name, NovaUI_Fitting(name, inside, 1.05), NovaSepiaRed);
    NovaUI_Paragraph(x + 13, top + 27, texts[page.focus], inside, size, NovaSepia, 0, 1, 14);
    NovaParchment_EndInk();
    if (NovaTap_On(x, top, width, height)) NovaHDRPage_Look(page, 0);
}

// Light that is laid on itself goes above white on a display with HDR, and is white on any other
function NovaHDRPage_DrawLight(x, y, size, lit) {
    var number = NovaHDRPage_Get(1);
    if (number == 0) number = NovaWindow_HdrLight() > 0 ? NovaWindow_HdrLight() : 800;
    NovaWindow_HdrWhole(); // what the display says it can do does not matter here: its own limit is what the player looks for
    draw_set_alpha(lit * global.NovaUI.alpha);
    draw_set_color(c_black);
    draw_rectangle(x, y, x + size, y + size, false); // or the light would come on top of what was there before
    draw_set_color(c_white);
    gpu_set_blendmode(bm_add);
    repeat (4) draw_rectangle(x, y, x + size, y + size, false);
    // The sun is darker than that by as much as its number is less. What the picture covers stays as it is
    var take = round(255 * (1 - NovaHDRPage_SunPart(number / NovaHDRPage_White())) * lit * global.NovaUI.alpha);
    gpu_set_blendmode_ext_sepalpha(bm_zero, bm_inv_src_color, bm_zero, bm_one);
    draw_set_color(make_color_rgb(take, take, take));
    draw_set_alpha(1);
    if (take > 0) NovaHDRPage_DrawSun(x, y, size);
    gpu_set_blendmode(bm_normal);
    draw_set_color(c_white);
}

// Which part of light that is drawn with four times white the sun needs, so that it comes to the display with so many times white
function NovaHDRPage_SunPart(wanted) {
    var from = NovaHDRMost * NovaHDRStraight, left = NovaHDRMost - from;
    if (wanted >= NovaHDRMost * 0.995) return 1;
    var light = wanted <= from ? wanted : from - left * ln(1 - (wanted - from) / left);
    return min(1, power(light, 1 / 2.2) / 4);
}

// A small sun with short rays, in the same pixels as the flame. Its pieces do not cover each other: each one takes light away
function NovaHDRPage_DrawSun(x, y, size) {
    static pieces = [[4, 3, 3, 1], [3, 4, 5, 3], [4, 7, 3, 1], [5, 0, 1, 2], [5, 9, 1, 2], [0, 5, 2, 1], [9, 5, 2, 1],
        [1, 1, 1, 1], [2, 2, 1, 1], [9, 1, 1, 1], [8, 2, 1, 1], [1, 9, 1, 1], [2, 8, 1, 1], [9, 9, 1, 1], [8, 8, 1, 1]];
    var pixel = 4, left = x + (size - 11 * pixel) / 2, top = y + (size - 11 * pixel) / 2;
    for (var i = 0; i < array_length(pieces); i++) {
        var piece = pieces[i], x1 = left + piece[0] * pixel, y1 = top + piece[1] * pixel;
        var x2 = left + (piece[0] + piece[2]) * pixel, y2 = top + (piece[1] + piece[3]) * pixel;
        draw_triangle(x1, y1, x2, y1, x1, y2, false);
        draw_triangle(x2, y1, x2, y2, x1, y2, false);
    }
}
