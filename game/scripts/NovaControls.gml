// Which button does what in menus, and how hints show buttons and keys.
// Confirm and Back are verbs of their own that cannot be changed, so nobody can lock themselves out of a menu by remapping.
#macro NovaVerb_Confirm "nova_confirm"
#macro NovaVerb_Back "nova_back"

// Whose buttons the hints show: those of the device in use. The input library begins with the keyboard, also on a phone, whose buttons
// are a gamepad for it
function NovaProfile() { return NovaTouch_There() ? "gamepad" : undefined; }

function NovaBinding(verb, profile = NovaProfile()) {
    var binding = input_binding_get(verb, 0, 0, profile);
    if (binding.__type == undefined) binding = input_binding_get(verb, 0, 1, profile);
    return binding;
}

function NovaGlyph(binding) {
    if (binding.__type != "gamepad button" && binding.__type != "gamepad axis") return -1;
    var value = binding.__value;
    if (value == gp_face1) return 1;
    if (value == gp_face2) return 0;
    if (value >= gp_face3 && value <= gp_shoulderrb) return value - gp_face1;
    if (value == gp_select) return 8;
    if (value == gp_start) return 23;
    if (value == gp_stickl) return 9;
    if (value == gp_stickr) return 10;
    if (value >= gp_padu && value <= gp_padr) return 11 + value - gp_padu;
    if (value >= gp_axislh && value <= gp_axisrv) return 15 + (value - gp_axislh) * 2 + (binding.__axis_negative ? 0 : 1);
    return -1;
}

function NovaKeyLabel(binding) {
    if (binding.__type == undefined) return "UNBOUND";
    if (binding.__type == "gamepad button" && binding.__value == gp_face1) return "B";
    if (binding.__type == "gamepad button" && binding.__value == gp_face2) return "A";
    if (binding.__type == "gamepad button" && binding.__value == gp_start) return "START";
    if (binding.__type == "key") {
        switch (binding.__value) {
            case vk_control: case 162: case 163: return "CTRL";
            case vk_alt: case 164: case 165: return "ALT";
            case vk_shift: case 160: case 161: return "SHIFT";
            case vk_enter: return "ENTER";
            case vk_escape: return "ESC";
            case vk_pageup: return "PGUP";
            case vk_pagedown: return "PGDN";
            case vk_space: return "SPACE";
            case vk_tab: return "TAB";
            case vk_backspace: return "BSPC";
            case vk_delete: return "DEL";
            case vk_insert: return "INS";
            case vk_up: return "UP";
            case vk_down: return "DOWN";
            case vk_left: return "LEFT";
            case vk_right: return "RIGHT";
        }
    }
    return string_upper(input_binding_get_name(binding));
}

function NovaKeyWidth(binding) {
    var font = draw_get_font();
    draw_set_font(global.Font_Blue);
    var width = ceil(string_width(NovaKeyLabel(binding)) / 2) + 6;
    draw_set_font(font);
    return width;
}

function NovaPromptParts(binding, label, px, scale_x, size, gap = undefined) {
    var spacing = gap == undefined ? size / 4 : gap * scale_x;
    var text_width = string_width(label) * scale_x;
    var icon_width = NovaGlyph(binding) >= 0 ? size : NovaKeyWidth(binding) * scale_x;
    return {text_x: px, icon_x: px + (label == "" ? 0 : text_width + spacing), icon_width: icon_width,
        width: icon_width + (label == "" ? 0 : text_width + spacing)};
}

function NovaPromptWidth(binding, label, scale_x, size, gap = undefined) {
    return NovaPromptParts(binding, label, 0, scale_x, size, gap).width;
}

function NovaPromptLabelDraw(label, px, py, scale_x, scale_y) {
    draw_set_halign(fa_left);
    draw_set_valign(fa_middle);
    if (label != "") {
        draw_set_color(c_black);
        draw_text_transformed(px + scale_x, py + scale_y, label, scale_x, scale_y, 0);
        draw_set_color(c_white);
        draw_text_transformed(px, py, label, scale_x, scale_y, 0);
    }
}

function NovaPromptDraw(binding, label, px, py, scale_x, scale_y, size, gap = undefined) {
    var parts = NovaPromptParts(binding, label, px, scale_x, size, gap);
    NovaPromptLabelDraw(label, parts.text_x, py, scale_x, scale_y);
    var frame = NovaGlyph(binding);
    var icon_x = parts.icon_x;
    draw_set_color(c_white);
    if (frame >= 0) draw_sprite_stretched(sNovaButtons, frame, icon_x, py - size / 2, size, size);
    else {
        var key_label = NovaKeyLabel(binding);
        draw_set_color(c_black);
        draw_rectangle(icon_x, py - 6 * scale_y, icon_x + parts.icon_width, py + 6 * scale_y, false);
        draw_set_color(c_white);
        draw_rectangle(icon_x, py - 6 * scale_y, icon_x + parts.icon_width, py + 6 * scale_y, true);
        var font = draw_get_font();
        draw_set_font(global.Font_Blue);
        draw_text_transformed(icon_x + 3 * scale_x, py, key_label, scale_x / 2, scale_y / 2, 0);
        draw_set_font(font);
    }
    draw_set_valign(fa_top);
}

function NovaHintWidth(prompt, label, sx, size) {
    var width = NovaPromptWidth(prompt.binding, label, sx, size);
    if (variable_struct_exists(prompt, "binding2")) width += size / 6 + NovaPromptWidth(prompt.binding2, "", sx, size);
    return width;
}

function NovaHintRow(prompts, right, py, sx, sy, size, gap, available) {
    var total = max(0, array_length(prompts) - 1) * gap;
    for (var i = 0; i < array_length(prompts); i++) {
        var prompt = prompts[i];
        var reserve = variable_struct_exists(prompt, "reserve") ? prompt.reserve : prompt.label;
        total += NovaHintWidth(prompt, reserve, sx, size);
    }
    var fit = min(1, available / max(1, total));
    var cursor = right;
    for (var i = array_length(prompts) - 1; i >= 0; i--) {
        var prompt = prompts[i];
        var reserve = variable_struct_exists(prompt, "reserve") ? prompt.reserve : prompt.label;
        var width = NovaHintWidth(prompt, prompt.label, sx * fit, size * fit);
        var reserved_width = NovaHintWidth(prompt, reserve, sx * fit, size * fit);
        prompt.x = cursor - width;
        prompt.y = py;
        prompt.width = width;
        prompt.right = cursor;
        prompt.scale_x = sx * fit;
        prompt.scale_y = sy * fit;
        prompt.size = size * fit;
        prompt.icon_x = NovaPromptParts(prompt.binding, prompt.label, prompt.x, prompt.scale_x, prompt.size).icon_x;
        cursor -= reserved_width + gap * fit;
    }
    return prompts;
}

function NovaHintDraw(prompt) {
    if (variable_struct_exists(prompt, "visible") && !prompt.visible) return;
    NovaPromptDraw(prompt.binding, prompt.label, prompt.x, prompt.y, prompt.scale_x, prompt.scale_y, prompt.size);
    if (variable_struct_exists(prompt, "binding2")) {
        var width = NovaPromptWidth(prompt.binding, prompt.label, prompt.scale_x, prompt.size);
        NovaPromptDraw(prompt.binding2, "", prompt.x + width + prompt.size / 6, prompt.y, prompt.scale_x, prompt.scale_y, prompt.size);
    }
}

// Menus show the D-pad for left and right, because the pictures of stick directions are hard to tell apart
function NovaDirectionBinding(verb) {
    var alternate = input_binding_get(verb, 0, 1, NovaProfile());
    if (alternate.__type == "gamepad button" && alternate.__value >= gp_padu && alternate.__value <= gp_padr) return alternate;
    return NovaBinding(verb);
}

// START and A both confirm, hints show A
function NovaConfirmBinding() {
    var binding = input_binding_get("menu_input", 0, 1, NovaProfile());
    return binding.__type == undefined ? NovaBinding("menu_input") : binding;
}

// ALT is Back, and ALT+ENTER changes to a window
function NovaConfirmPressed() { return !keyboard_check(vk_alt) && input_check_pressed("menu_input"); }
function NovaBackPressed() {
    if (keyboard_check_pressed(vk_escape)) return true;
    if (!keyboard_check(vk_alt) && !keyboard_check_released(vk_alt)) return input_check_pressed(NovaVerb_Back);
    return NovaAltTapped();
}

// ALT also begins ALT+ENTER and ALT+TAB. So it only counts when it is let go soon and nothing else has happened
global.NovaAltTime = -10000;
function NovaAltTapped() {
    if (keyboard_check_pressed(vk_alt)) global.NovaAltTime = current_time;
    if (!keyboard_check_released(vk_alt) || keyboard_check(vk_alt)) return false;
    return window_has_focus() && current_time - global.NovaAltTime < 700 && global.NovaFullScreenTime < global.NovaAltTime;
}
