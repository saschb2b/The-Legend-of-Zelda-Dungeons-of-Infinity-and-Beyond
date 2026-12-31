// What all menu pages share: where things are on a page, headings, help, hints, questions, and the blurred place behind them.
// NovaUI.gml has the glass, light and letters. A page has 400x300 units and its upper edge at y = -38: the heading stands at the top,
// panels of glass lie between y 12 and 218, the hints at the lower right. The same pages lie over the first menu and over the game.
//
//   NovaMenu_Appear(name)      begins a page. A new one comes softly, but it takes buttons from its first step on
//   NovaMenu_KeepLast(…)       the page as it was, which fades over the next one. _DrawLast comes at the end
//   NovaMenu_Heading(trail)    its name, after those of the pages it lies in
//   NovaMenu_Cursor(…)         the light around what is chosen, it glides from row to row
//   NovaMenu_HelpPanel(…)      what the chosen row does: its name in gold and up to two lines
//   NovaMenu_Hints(…)          what the buttons do, the last one always leads back

#macro NovaGold #F8D060

// Wider screens show the place behind the page at both sides of its 400 units, this much at each
global.NovaMenuInset = 0;

global.NovaMenuPage = "";
global.NovaMenuMotion = undefined;
global.NovaMenuLight = undefined;

function NovaMenu_Layout() {
    var more = global.NovaUI.more;
    var layout = {left: 25, right: 375, width: 350, top: 12, bottom: 218 + more, height: 206 + more, heading_x: 30, heading_y: -21, heading_w: 340, hints_right: NovaHintRight, hints_y: NovaHintMiddle + more, hints_w: 350, centred: true, crowded: false};
    if (NovaTouch_There()) NovaMenu_MakeRoom(layout);
    return layout;
}

function NovaMenu_Appear(name, alpha = 1) {
    if (global.NovaMenuPage != name || global.NovaMenuMotion == undefined) {
        global.NovaMenuPage = name;
        global.NovaMenuMotion = NovaUI_NewMotion();
        global.NovaMenuLight = NovaUI_NewCursor();
        NovaTap_Rest();
        if (NovaMenu_Fades()) global.NovaMenuMotion.part = 1;
    }
    global.NovaUI.alpha = alpha * NovaUI_Move(global.NovaMenuMotion, true, 7);
}

function NovaMenu_Cursor(px, py, width, height, alpha = 1) { NovaUI_Cursor(global.NovaMenuLight, px, py, width, height, alpha); }

// ---- From one page to the next

// The window shows the picture of the menu over black (oNovaScreen), so it is darker wherever something half transparent has taken some of its alpha. This
// puts that into the colours and makes the picture opaque, and nobody sees a difference. Without it the light would jump when another one fades over it
function NovaMenu_Settle(x, y, width, height) {
    draw_set_alpha(1);
    gpu_set_blendmode_ext_sepalpha(bm_zero, bm_dest_alpha, bm_one, bm_zero);
    draw_rectangle(x, y, x + width, y + height, false);
    gpu_set_blendmode(bm_normal);
}

// A copy of the menu's picture as the window shows it
function NovaMenu_Picture(source) {
    var width = surface_get_width(source), height = surface_get_height(source), picture = surface_create(width, height);
    if (!surface_exists(picture)) return picture;
    surface_copy(picture, 0, 0, source);
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build_identity());
    surface_set_target(picture);
    NovaMenu_Settle(0, 0, width, height);
    surface_reset_target();
    matrix_set(matrix_world, world);
    return picture;
}

// The picture of the page before. The next one is there at once below it, so the light never drops between them. `leaves` keeps the
// picture when the menu itself goes, so that it fades over the beginning of the game
global.NovaMenuLast = {picture: -1, motion: undefined, leaves: false};

function NovaMenu_KeepLast(source, leaves = false) {
    NovaMenu_FreeLast();
    if (!surface_exists(source)) return;
    global.NovaMenuLast = {picture: NovaMenu_Picture(source), motion: undefined, leaves: leaves};
}

function NovaMenu_FreeLast() {
    if (surface_exists(global.NovaMenuLast.picture)) surface_free(global.NovaMenuLast.picture);
    global.NovaMenuLast = {picture: -1, motion: undefined, leaves: false};
}

function NovaMenu_Fades() { return surface_exists(global.NovaMenuLast.picture); }

function NovaMenu_DrawLast(x, y, width, height) {
    if (!NovaMenu_Fades()) return;
    var last = global.NovaMenuLast;
    if (last.motion == undefined) last.motion = NovaUI_NewMotion();
    var part = NovaUI_Move(last.motion, true, last.leaves ? 16 : 7);
    if (part >= 1) {
        NovaMenu_FreeLast();
        return;
    }
    if (surface_get_target() != -1) NovaMenu_Settle(x, y, width, height); // in the game it lies on the window itself
    gpu_set_colorwriteenable(true, true, true, false);
    draw_surface_stretched_ext(last.picture, x, y, width, height, c_white, 1 - part);
    gpu_set_colorwriteenable(true, true, true, true);
}

// ---- The place behind a page

// Over the whole window, in pixels. The picture is made once, by the first page that asks, and lasts until NovaUI_FreeBackdrop
function NovaMenu_Backdrop(source, alpha, dark = 0.55) {
    NovaUI_Init();
    var ends = NovaTouch_PageCorner()[0] < 0;
    if (!surface_exists(global.NovaUI.backdrop) || (ends && !global.NovaUI.backdrop_ends)) {
        var world = matrix_get(matrix_world);
        matrix_set(matrix_world, matrix_build_identity());
        if (!surface_exists(global.NovaUI.backdrop)) NovaUI_MakeBackdrop(source, dark);
        if (ends) NovaMenu_FadeSides();
        matrix_set(matrix_world, world);
    }
    if (!surface_exists(global.NovaUI.backdrop)) return;
    var width = display_get_gui_width();
    var height = display_get_gui_height();
    // As much of the 160x120 pixels as the shape of the window shows, so that nothing gets wide
    var scale = max(width / 160, height / 120);
    var part_w = width / scale;
    var part_h = height / scale;
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    draw_surface_part_ext(global.NovaUI.backdrop, (160 - part_w) / 2, (120 - part_h) / 2, part_w, part_h, 0, 0, scale, scale, c_white, alpha);
    gpu_set_texfilter(filter);
    if (alpha >= 1) NovaHD_Rest();
}

// On a long phone there is black beside the picture, with buttons on it. The place behind a page goes over into that softly, once, also
// when the phone is turned while the page is open
function NovaMenu_FadeSides() {
    if (!surface_exists(global.NovaUI.backdrop)) return;
    global.NovaUI.backdrop_ends = true;
    var alpha = global.NovaUI.alpha;
    global.NovaUI.alpha = 1;
    surface_set_target(global.NovaUI.backdrop);
    gpu_set_colorwriteenable(true, true, true, false); // it stays opaque
    NovaSoft_Draw(NovaSoft.Ramp, 0, 0, 16, 120, c_black, 1);
    NovaSoft_Draw(NovaSoft.Ramp, 160, 0, -16, 120, c_black, 1);
    gpu_set_colorwriteenable(true, true, true, true);
    surface_reset_target();
    global.NovaUI.alpha = alpha;
}

// The way out of the game or back to the title: everything goes dark until the next room begins, in the pixels of the window
function NovaMenu_DrawLeaving(part) {
    draw_set_color(c_black);
    draw_set_alpha(NovaUI_Ease(part));
    draw_rectangle(0, 0, display_get_gui_width(), display_get_gui_height(), false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// Darkens everything so far, for a question over a page. Where the place behind goes over into black at both sides, this does, too
function NovaMenu_Dim(alpha) {
    var ui = global.NovaUI, left = -ui.x / ui.pixels, top = -ui.y / ui.pixels, wide = display_get_gui_width() / ui.pixels, high = display_get_gui_height() / ui.pixels;
    draw_set_color(NovaInk);
    draw_set_alpha(alpha * ui.alpha);
    draw_rectangle(left, top, left + wide, top + high, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
    if (!ui.backdrop_ends) return;
    NovaSoft_Draw(NovaSoft.Ramp, left, top, wide / 10, high, c_black, 1);
    NovaSoft_Draw(NovaSoft.Ramp, left + wide, top, -wide / 10, high, c_black, 1);
}

// ---- Headings and help

// Pages inside pages name their parents, so the way back is always known
function NovaMenu_Heading(trail) {
    var layout = NovaMenu_Layout();
    if (!is_array(trail)) trail = [trail];
    var wide = (array_length(trail) - 1) * 15;
    for (var i = 0; i < array_length(trail); i++) wide += NovaUI_HeadingWidth(trail[i], 18);
    var rtl = beyond_right_to_left(trail[0]);
    if (wide > layout.heading_w) {
        trail = [trail[array_length(trail) - 1]];
        wide = NovaUI_HeadingWidth(trail[0], 18);
    }
    var px = layout.heading_x + (rtl ? layout.heading_w - wide : 0);
    for (var i = 0; i < array_length(trail); i++) {
        var page = rtl ? array_length(trail) - 1 - i : i;
        px = NovaUI_Heading(px, layout.heading_y, trail[page], 18, 0, page == array_length(trail) - 1 ? 1 : 0.55);
        if (i < array_length(trail) - 1) {
            NovaUI_Fill(px + 5, layout.heading_y + 4, 5, 5, NovaGold, 0.9, 2.5);
            px += 15;
        }
    }
}

// Names of pages between L and R: a page with parts. `names` in a row, the open one stands in gold
function NovaMenu_Tabs(names, open, py, active = true, size = 0.95) {
    var layout = NovaMenu_Layout();
    var previous = NovaPage_Binding("nova_bag_previous"), next = NovaPage_Binding("nova_bag_next");
    var wide = max(NovaUI_GlyphWidth(previous, NovaHint_Size()), NovaUI_GlyphWidth(next, NovaHint_Size())); // that of a key can be
    if (active) {
        NovaUI_Glyph(previous, layout.left, py + 7.5, NovaHint_Size());
        NovaUI_Glyph(next, layout.right - NovaUI_GlyphWidth(next, NovaHint_Size()), py + 7.5, NovaHint_Size());
        NovaTap_Turn(layout.left, layout.right - wide, py + 7.5, wide);
    }
    var tall = clamp(NovaMenu_Finger(), 29, 37); // for a finger
    var room = layout.right - layout.left - 2 * max(22, wide + 5), gaps = max(1, array_length(names) - 1);
    // A tab with missing letters uses the game font alone. Measure the same separate labels that we draw.
    var total = 0;
    for (var i = 0; i < array_length(names); i++) total += NovaUI_TextWidth(names[i]);
    size = min(size, (room - 9 * gaps) / max(1, total));
    total *= size;
    var gap = min(26, (room - total) / gaps);
    var px = 200 - (total + gap * (array_length(names) - 1)) / 2;
    for (var i = 0; i < array_length(names); i++) {
        var step = NovaUI_Tab(px, py, names[i], i == open, size, active || i == open ? 1 : 0.5) + gap;
        if (active) NovaTap_Tab(i - open, px - gap / 2, py + 22 - tall, step, tall);
        px += step;
    }
}

// The lower panel of a page: a name and what it does, in up to two lines
function NovaMenu_HelpPanel(name, text, py = 170, height = 48, size = 0.88, foot = 0) {
    var layout = NovaMenu_Layout();
    NovaUI_Panel(layout.left, py, layout.width, height);
    NovaMenu_Help(name, text, layout.left + 14, py + 4, layout.width - 28, height - 8 - foot, size);
}

// The same beside a list that needs all of the height
function NovaMenu_HelpBeside(name, text, x, y, width, height) {
    NovaUI_Panel(x, y, width, height);
    NovaMenu_Help(name, text, x + 10, y + 4, width - 20, height - 8, 0.85);
}

// A paragraph that leaves the next control free. Break the lines again whenever their size changes.
function NovaMenu_Block(text, width, height, size, step = 14) {
    var lines = NovaUI_Lines(text, width, size);
    while (array_length(lines) * step * size > height && size > 0.65) {
        size = max(0.65, size - 0.04);
        lines = NovaUI_Lines(text, width, size);
    }
    return {lines: lines, width: width, rtl: beyond_right_to_left(text), size: size, step: step * size, height: array_length(lines) * step * size};
}

function NovaMenu_DrawBlock(block, x, y, colour = NovaCream, align = 0) {
    if (align == 0 && block.rtl) {
        x += block.width;
        align = 1;
    }
    for (var i = 0; i < array_length(block.lines); i++) NovaUI_Text(x, y + i * block.step, block.lines[i], block.size, colour, align);
}

// Let a long explanation use the space of the repeated name before making any letters smaller.
function NovaMenu_Help(name, text, px, py, width, height, size) {
    var clear = global.NovaUI.lettering == NovaLettering.Clear;
    var heading = clear ? 15 : 14.5;
    var block = NovaMenu_Block(text, width, height, size, clear ? 14 : 13);
    if (name != "" && heading + block.height <= height) {
        var rtl = beyond_right_to_left(name);
        NovaUI_Text(rtl ? px + width : px, py, name, NovaUI_Fitting(name, width), NovaGold, rtl ? 1 : 0);
        py += heading;
    }
    NovaMenu_DrawBlock(block, px, py);
}

// Small arrows beside a value that left and right change
function NovaMenu_Arrows(left, right, middle, alpha = 1) {
    NovaMenu_Arrow(left, middle, -1, alpha);
    NovaMenu_Arrow(right, middle, 1, alpha);
}

function NovaMenu_Arrow(px, py, direction, alpha = 1, colour = NovaGold) {
    draw_set_color(colour);
    draw_set_alpha(alpha * global.NovaUI.alpha);
    draw_triangle(px - direction * 2.2, py - 3.6, px - direction * 2.2, py + 3.6, px + direction * 2.2, py, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// ---- Hints

// reserve: the longest name this hint has on the page, so the hints beside it stay where they are when it changes
function NovaHint_Select(label = Say("menus.hint.select"), reserve = undefined) { return {binding: NovaConfirmBinding(), label: label, reserve: reserve == undefined ? label : reserve}; }
function NovaHint_Item(label) { return {binding: NovaPage_Binding("item"), label: label}; }

// So much `lower` than on other pages
function NovaMenu_Hints(prompts, close = Say("menus.hint.back"), lower = 0) {
    var layout = NovaMenu_Layout();
    if (close != "") array_push(prompts, {binding: NovaBinding(NovaVerb_Back), label: close});
    NovaHint_DrawStrip(prompts, layout.hints_right, layout.hints_y + lower, layout.hints_w, 1, true);
}

// ---- Questions

// Two lines break where a sentence or a thought ends, if both parts fit
function NovaMenu_DialogLines(detail, width) {
    var lines = NovaUI_Lines(detail, width, 0.9);
    if (array_length(lines) == 1) return lines;
    var middle = string_length(detail) / 2;
    var best = 0;
    for (var i = 1; i < string_length(detail); i++) {
        var sign = string_char_at(detail, i);
        if ((sign == "." || sign == ",") && abs(i - middle) < abs(best - middle)) best = i;
    }
    var parts = [string_copy(detail, 1, best), string_delete(detail, 1, best + 1)];
    return best > 0 && max(NovaUI_TextWidth(parts[0], 0.9), NovaUI_TextWidth(parts[1], 0.9)) <= width ? parts : lines;
}

// The window of a question, with room for these lines and two answers. On the glass of a phone each answer is as high as a finger
function NovaMenu_DialogBox(lines) {
    var more = array_length(lines) > 1 ? 14 * array_length(lines) - 18 : 0, step = max(28, NovaMenu_Finger());
    return {x: 70, y: 68 + (global.NovaUI.more - more) / 2 - step, width: 260, height: 76 + more + 2 * step, more: more, step: step};
}
function NovaMenu_DialogWindow(box, title) {
    NovaMenu_Dim(0.62);
    NovaUI_Panel(box.x, box.y, box.width, box.height);
    NovaUI_Text(200, box.y + 10, title, NovaUI_Fitting(title, box.width - 16, 1.25), NovaWhite, 0.5);
}
function NovaMenu_DialogNow() {
    if (global.NovaMenuDialog == undefined) global.NovaMenuDialog = {motion: NovaUI_NewMotion(), light: NovaUI_NewCursor(), time: -3000, picture: 0};
    return global.NovaMenuDialog;
}

// The same window before its question can be asked, because something has to get ready first. The line below the title grows with that (NovaLoading.gml), and when the
// question comes it is whole. All of it is there at once: often this is the last picture for a moment. Without a question it is only as high as its title and the line
function NovaMenu_DialogWaits(title, detail) {
    if (NovaClose_Covers()) return;
    var box = NovaMenu_DialogBox(NovaMenu_DialogLines(detail, 228)), dialog = NovaMenu_DialogNow();
    if (detail == "") {
        box.y += (box.height - 50) / 2;
        box.height = 50;
    }
    dialog.motion.part = 1;
    dialog.motion.time = current_time;
    NovaTap_Mark(dialog);
    NovaMenu_DialogWindow(box, title);
    global.NovaLoading_Line.there = 1;
    NovaLoading_DrawLight(200, box.y + 34, 1, 1, box.width / 2 - 30);
}

// A question over the page it is about. The safe answer comes first
function NovaMenu_Dialog(question, detail, focus, confirm = Say("options.restore.yes"), cancel = Say("menus.hint.cancel")) {
    if (NovaClose_Covers()) return;
    var lines = NovaMenu_DialogLines(detail, 228);
    var box = NovaMenu_DialogBox(lines), more = box.more, step = box.step, dialog = NovaMenu_DialogNow();
    // One that was not drawn for a moment is another one
    if (NovaTap_WasAway(dialog, 100)) {
        dialog.motion = NovaUI_NewMotion();
        dialog.light = NovaUI_NewCursor();
        NovaTap_Rest();
        if (NovaMenu_Fades()) dialog.motion.part = 1;
    }
    NovaTap_Mark(dialog);
    var ui = global.NovaUI;
    var before = ui.alpha;
    ui.alpha *= NovaUI_Move(dialog.motion, true, 6);
    NovaMenu_DialogWindow(box, question);
    NovaUI_Line(box.x + 30, box.y + 34, box.width - 60, 0.8, NovaGold);
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(200, box.y + (more == 0 ? 46 : 43) + i * 14, lines[i], 0.9, NovaCream, 0.5);
    var answers = [cancel, confirm];
    var top = box.y + 70 + more;
    for (var i = 0; i < 2; i++) {
        var press = NovaTap_Answer(i, focus, box.x + 40, top + i * step - 3, box.width - 80, step);
        NovaUI_Button(box.x + 40, top + i * step, box.width - 80, step - 6, answers[i], i == focus, 1.05, 1, press);
    }
    NovaUI_Cursor(dialog.light, box.x + 40, top + focus * step, box.width - 80, step - 6);
    ui.alpha = before;
}
global.NovaMenuDialog = undefined;

// The answer to such a question: "" while it is open, "cancel" or "confirm". `focus` is the row, 0 or 1.
function NovaMenu_DialogStep(focus, close) {
    focus = NovaTap_AnswerOr(focus);
    var answer = {focus: focus, result: ""};
    if (close) {
        answer.result = "cancel";
        audio_play_sound(Sound_Throw, 1, false);
    } else if (NovaWay().y != 0) {
        answer.focus = 1 - focus;
        audio_play_sound(Sound_Text, 1, false);
    } else if (NovaConfirmPressed()) {
        answer.result = focus == 1 ? "confirm" : "cancel";
        audio_play_sound(Sound_TextDone, 1, false);
    }
    input_clear_momentary(true);
    return answer;
}
