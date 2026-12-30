// Which button does what in menus, and how hints show buttons and keys.
// Confirm and Back are verbs of their own. On a controller they cannot be changed, and on a keyboard NovaMenuKeys.gml looks after them, so nobody can lock
// themselves out of a menu by remapping.
#macro NovaVerb_Confirm "nova_confirm"
#macro NovaVerb_Back "nova_back"

// Whose buttons the hints show: those of the device in use. The input library begins with the keyboard, also on a phone, whose buttons
// are a gamepad for it, on handhelds and consoles, which have none, and for somebody who starts the game with a controller in the hand. So the
// program says whether it is a gamepad's turn (NovaPad_Expected, library/controllers.cpp)
function NovaProfile() { return NovaTouch_There() || NovaPad_Expected() ? "gamepad" : undefined; }

function NovaBinding(verb, profile = NovaProfile()) {
    var binding = input_binding_get(verb, 0, 0, profile), other = input_binding_get(verb, 0, 1, profile);
    if (binding.__type == undefined || (other.__type == "key" && !(NovaMenuKeys_Is(verb) && NovaMenuKeys_Own(verb)) && NovaKeys_Named(verb))) binding = other;
    // Three keys go back, and all signs name ESC, unless the player has chosen one
    if (verb == NovaVerb_Back && binding.__type == "key" && !NovaMenuKeys_Own(verb)) return input_binding_key(vk_escape);
    return NovaBinding_Here(verb, binding);
}

// Status is a click on the right stick. Small controllers have none, and neither have many handhelds: there ZL opens it, unless the player has chosen
// another button for it or has put something else on that one
function NovaBinding_Here(verb, binding) {
    if (verb != "hud" || !NovaPad_Is(binding, gp_stickr) || NovaPad_Has(gp_stickr) || !NovaPad_Has(gp_shoulderlb) || NovaRemap_Takes(gp_shoulderlb)) return binding;
    return input_binding_gamepad_button(gp_shoulderlb);
}

// The input library only knows the button that the player has chosen, not the one that stands in for it
function NovaStatusPressed() {
    if (input_check_pressed("hud")) return !(keyboard_check(vk_alt) && keyboard_check(vk_tab)); // the way to another window
    var chosen = input_binding_get("hud", 0, 0, "gamepad");
    return NovaPad_Is(chosen, gp_stickr) && NovaPad_Is(NovaBinding_Here("hud", chosen), gp_shoulderlb) && NovaPad_Pressed(gp_shoulderlb);
}

function NovaKeyLabel(binding) {
    if (binding.__type == undefined) return Say("options.keys.unbound");
    if (binding.__type == "key") {
        if (binding.__value >= NovaKeyPlaces) return NovaKey_Written(binding.__value);
        switch (binding.__value) {
            case vk_control: case 162: case 163: return Say("options.keys.ctrl");
            case vk_alt: case 164: case 165: return Say("options.keys.alt");
            case vk_shift: case 160: case 161: return Say("options.keys.shift");
            case vk_enter: return Say("options.keys.enter");
            case vk_escape: return Say("options.keys.esc");
            case vk_pageup: return Say("options.keys.page_up");
            case vk_pagedown: return Say("options.keys.page_down");
            case vk_space: return Say("options.keys.space");
            case vk_tab: return Say("options.keys.tab");
            case 20: return "CAPS";
            case 93: return "MENU";
            case 230: return "SYM";
            case 231: return "FN";
            case 232: case 233: case 234: return "KEY " + string(binding.__value - 231);
            case 226: return "< >";
            case vk_backspace: return Say("options.keys.backspace");
            case vk_delete: return Say("options.keys.delete");
            case vk_insert: return Say("options.keys.insert");
            case vk_up: return Say("options.keys.up");
            case vk_down: return Say("options.keys.down");
            case vk_left: return Say("options.keys.left");
            case vk_right: return Say("options.keys.right");
        }
    }
    if (NovaPad_Is(binding, gp_stickr) && NovaTouch_There()) return Say("options.keys.status");
    return beyond_capitals(input_binding_get_name(binding));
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
    var icon_width = NovaGlyph(binding) >= 0 ? NovaUI_GlyphWidth(binding, size) : NovaKeyWidth(binding) * scale_x;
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

function NovaPromptDraw(binding, label, px, py, scale_x, scale_y, size, gap = undefined, pressed = undefined) {
    var parts = NovaPromptParts(binding, label, px, scale_x, size, gap);
    NovaPromptLabelDraw(label, parts.text_x, py, scale_x, scale_y);
    var frame = NovaGlyph(binding);
    var icon_x = parts.icon_x;
    draw_set_color(c_white);
    if (frame >= 0) {
        var extent = size * NovaUI_GlyphScale(frame);
        NovaUI_DrawGlyph(frame, icon_x + (parts.icon_width - extent) / 2, py - extent / 2, extent, NovaTouch_Colour(binding), draw_get_alpha(), pressed);
    } else {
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

function NovaHintRow(prompts, right, py, sx, sy, size, gap, available) {
    var total = max(0, array_length(prompts) - 1) * gap;
    for (var i = 0; i < array_length(prompts); i++) {
        var prompt = prompts[i];
        var reserve = variable_struct_exists(prompt, "reserve") ? prompt.reserve : prompt.label;
        total += NovaPromptWidth(prompt.binding, reserve, sx, size);
    }
    var fit = min(1, available / max(1, total));
    var cursor = right;
    for (var i = array_length(prompts) - 1; i >= 0; i--) {
        var prompt = prompts[i];
        var reserve = variable_struct_exists(prompt, "reserve") ? prompt.reserve : prompt.label;
        var width = NovaPromptWidth(prompt.binding, prompt.label, sx * fit, size * fit);
        var reserved_width = NovaPromptWidth(prompt.binding, reserve, sx * fit, size * fit);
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
}

// Where they end in the lower right corner of the flat view: never under the round buttons of a phone, however large those are
function NovaHint_FlatRight(layout) { return min(layout.right, NovaTouch_RightEnd(layout) - 4 * layout.scale); }

function NovaHint_FlatRow(prompts, layout) {
    var right = NovaHint_FlatRight(layout);
    return NovaHintRow(prompts, right, layout.footer_y, layout.scale, layout.scale, 12 * layout.scale, 8 * layout.scale, right - layout.footer_left);
}

// All of them there. With `on_page` a tap on one of them does the same as its button
function NovaHint_DrawFlat(prompts, layout, on_page = false) {
    draw_set_font(global.Font_Small);
    draw_set_alpha(1);
    for (var i = 0; i < array_length(prompts); i++) prompts[i].label = beyond_capitals(prompts[i].label);
    prompts = NovaHint_FlatRow(prompts, layout);
    if (on_page) NovaTap_FlatHints(prompts);
    for (var i = 0; i < array_length(prompts); i++) NovaHintDraw(prompts[i]);
}

// Machines show the D-pad, because the pictures of stick directions are hard to tell apart
function NovaDirectionBinding(verb) {
    var alternate = input_binding_get(verb, 0, 1, NovaProfile());
    if (alternate.__type == "gamepad button" && alternate.__value >= gp_padu && alternate.__value <= gp_padr) return alternate;
    return NovaBinding(verb);
}

// START and A both confirm, hints show A. And of the four keys ENTER, but not in the bag: that is the key that closes it
function NovaConfirmBinding() {
    if (instance_exists(oInventory)) return NovaBinding(NovaVerb_Confirm);
    if (NovaMenuKeys_Own(NovaVerb_Confirm) && NovaBinding(NovaVerb_Confirm).__type == "key") return NovaBinding(NovaVerb_Confirm);
    var first = input_binding_get("menu_input", 0, 0, NovaProfile()), second = input_binding_get("menu_input", 0, 1, NovaProfile());
    return first.__type == "key" || second.__type == undefined ? first : second;
}

// ALT is Back, and ALT+ENTER changes to a window. The player may also confirm with ALT
function NovaConfirmPressed() {
    if (NovaMenuKeys_Own(NovaVerb_Confirm) && NovaMenuKeys_Has(NovaVerb_Confirm, vk_alt) && NovaAltTapped()) return true;
    return !keyboard_check(vk_alt) && (input_check_pressed("menu_input") || input_check_pressed(NovaVerb_Confirm));
}
function NovaBackPressed() {
    if (keyboard_check_pressed(vk_escape)) return true;
    if (!keyboard_check(vk_alt) && !keyboard_check_released(vk_alt)) return input_check_pressed(NovaVerb_Back);
    if (NovaMenuKeys_Own(NovaVerb_Back) && !NovaMenuKeys_Has(NovaVerb_Back, vk_alt)) return false;
    return NovaAltTapped();
}

// ALT also begins ALT+ENTER and ALT+TAB. So it only counts when it is let go soon and nothing else has happened
global.NovaAltTime = -10000;
function NovaAltTapped() {
    if (keyboard_check_pressed(vk_alt)) global.NovaAltTime = current_time;
    if (!keyboard_check_released(vk_alt) || keyboard_check(vk_alt)) return false;
    return window_has_focus() && current_time - global.NovaAltTime < 700 && global.NovaFullScreenTime < global.NovaAltTime;
}
