// What all menu pages share: the frame, headings, texts, hints and questions.
// Pages are drawn in the main menu's view of 400x300, whose top edge is y = -38. The pause menu draws the same pages into a surface.

#macro NovaGold #F8D060

// Wider screens show landscape at both sides of the 400 units of the pages, this much at each
global.NovaMenuInset = 0;

function NovaMenu_Layout() {
    return {
        x: 24, y: 10, width: 352, height: 216,
        header_y: -20, left: 42, right: 358,
        rule_y: 184, help_x: 44, help_y: 192, help_width: 316,
        footer_y: 242, footer_left: 28 - global.NovaMenuInset, footer_right: 372 + global.NovaMenuInset
    };
}

function NovaMenu_Text(text, px, py, active = false, scale = 1, align = fa_left, color = c_white) {
    draw_set_color(color);
    draw_set_halign(align);
    draw_set_valign(fa_top);
    draw_set_font(active ? global.MenuFont : global.MenuFont_Innactive);
    draw_text_transformed(px, py, text, scale, scale, 0);
    draw_set_color(c_white);
}

// Width of a text of the menu in its own size
function NovaMenu_TextWidth(text) {
    var font = draw_get_font();
    draw_set_font(global.MenuFont_Innactive);
    var width = string_width(text);
    draw_set_font(font);
    return width;
}

function NovaMenu_Arrow(px, py, direction) {
    draw_triangle(px - direction * 5, py - 4, px - direction * 5, py + 4, px, py, false);
}

// The blinking rupee beside the focused row
function NovaMenu_Selector(px, py) {
    draw_sprite(sMenu_Selector_Active, (current_time div 133) mod 2, px, py);
}

// A line across the page
function NovaMenu_Rule(py) {
    draw_set_alpha(0.3);
    draw_rectangle(40, py, 360, py, false);
    draw_set_alpha(1);
}

// A picture of any size in a square of the given size
function NovaMenu_Icon(sprite, frame, px, py, size, alpha = 1) {
    var width = sprite_get_width(sprite);
    var height = sprite_get_height(sprite);
    var scale = min(1, size / max(width, height));
    draw_sprite_ext(sprite, frame, px + (size - width * scale) / 2 + sprite_get_xoffset(sprite) * scale,
        py + (size - height * scale) / 2 + sprite_get_yoffset(sprite) * scale, scale, scale, 0, c_white, alpha);
}

// Pages inside pages name their parents in the heading, so the way back is always known
function NovaMenu_TitleParts(trail) {
    if (!is_array(trail)) trail = [trail];
    var parts = [];
    var cursor = NovaMenu_Layout().left;
    for (var i = 0; i < array_length(trail); i++) {
        var width = NovaMenu_TextWidth(trail[i]) * 1.25;
        array_push(parts, {label: trail[i], x: cursor, width: width, current: i == array_length(trail) - 1});
        cursor += width + 18;
    }
    return parts;
}

function NovaMenu_Title(trail) {
    var py = NovaMenu_Layout().header_y;
    var parts = NovaMenu_TitleParts(trail);
    for (var i = 0; i < array_length(parts); i++) {
        draw_set_alpha(parts[i].current ? 1 : 0.5);
        NovaMenu_Text(parts[i].label, parts[i].x, py, false, 1.25);
        if (!parts[i].current) NovaMenu_Arrow(parts[i].x + parts[i].width + 11, py + 10, 1);
    }
    draw_set_alpha(1);
}

// Window and heading
function NovaMenu_Frame(trail) {
    var layout = NovaMenu_Layout();
    draw_set_alpha(1);
    draw_set_color(c_white);
    draw_sprite_stretched(sMenuWin, 0, layout.x, layout.y, layout.width, layout.height);
    NovaMenu_Title(trail);
}

// What the focused row does, below a line at the foot of the page
function NovaMenu_Help(text) {
    var layout = NovaMenu_Layout();
    NovaMenu_Rule(layout.rule_y);
    draw_set_font(global.MenuFont_Innactive);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    draw_set_alpha(0.85);
    draw_text_ext_transformed(layout.help_x, layout.help_y, text, string_height("A") + 4, layout.help_width / 0.6, 0.6, 0.6, 0);
    draw_set_alpha(1);
}

// Places hints in the lower right corner. The last one is always Back, under the name that fits the page.
function NovaMenu_FooterRow(prompts, close = "Close") {
    var layout = NovaMenu_Layout();
    var font = draw_get_font();
    draw_set_font(global.MenuFont_Innactive);
    array_push(prompts, {binding: NovaBinding(NovaVerb_Back), label: close});
    NovaHintRow(prompts, layout.footer_right, layout.footer_y, 0.75, 0.75, 16, 12, layout.footer_right - layout.footer_left);
    draw_set_font(font);
    return prompts;
}

function NovaMenu_Footer(prompts) {
    draw_set_font(global.MenuFont_Innactive);
    for (var i = 0; i < array_length(prompts); i++) NovaHintDraw(prompts[i]);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
}

// reserve: the longest name this hint has on the page, so the hints beside it stay where they are when it changes
function NovaHint_Select(label = "Select", reserve = undefined) { return {binding: NovaConfirmBinding(), label: label, reserve: reserve == undefined ? label : reserve}; }
function NovaHint_Change() { return {binding: NovaDirectionBinding("left"), binding2: NovaDirectionBinding("right"), label: "Change"}; }

// L and R beside something that has pages
function NovaMenu_Pager(left, right, py) {
    draw_set_font(global.MenuFont_Innactive);
    NovaPromptDraw(NovaBinding("nova_bag_previous"), "", left, py, 0.75, 0.75, 16);
    NovaPromptDraw(NovaBinding("nova_bag_next"), "", right, py, 0.75, 0.75, 16);
}

function NovaMenu_DialogBox() {
    return {x: 60, y: 54, width: 280, height: 118};
}

// A question over the dimmed page it is about. Cancel comes first.
function NovaMenu_Dialog(question, detail, focus, confirm = "Restore defaults") {
    var menu = NovaMenu_Layout();
    var dialog = NovaMenu_DialogBox();
    draw_set_color(c_black);
    draw_set_alpha(0.55);
    draw_rectangle(menu.x, menu.y, menu.x + menu.width, menu.y + menu.height, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
    draw_sprite_stretched(sMenuWin, 0, dialog.x, dialog.y, dialog.width, dialog.height);
    NovaMenu_Text(question, 200, dialog.y + 14, false, 0.9, fa_center);
    NovaMenu_Text(detail, 200, dialog.y + 36, false, 0.7, fa_center);
    var rows = ["Cancel", confirm];
    for (var i = 0; i < 2; i++) {
        var py = dialog.y + 62 + i * 24;
        NovaMenu_Text(rows[i], dialog.x + 60, py, focus == i, 0.9);
        if (focus == i) NovaMenu_Selector(dialog.x + 38, py);
    }
}

// The answer to such a question: "" while it is open, "cancel" or "confirm". `focus` is the row, 0 or 1.
function NovaMenu_DialogStep(focus, close) {
    var answer = {focus: focus, result: ""};
    if (close) {
        answer.result = "cancel";
        audio_play_sound(Sound_Throw, 1, false);
    } else if (input_check_pressed("down") || input_check_pressed("up")) {
        answer.focus = 1 - focus;
        audio_play_sound(Sound_Text, 1, false);
    } else if (NovaConfirmPressed()) {
        answer.result = focus == 1 ? "confirm" : "cancel";
        audio_play_sound(Sound_TextDone, 1, false);
    }
    input_clear_momentary(true);
    return answer;
}
