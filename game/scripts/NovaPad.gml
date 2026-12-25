// A controller and a keyboard as pictures, so that one sees where a button lies. The one of the chosen action shines in gold, the others in use can be
// seen, the rest is quiet. The controller is a drawing of the one in the player's hands (NovaPadShapes.gml), its letters are those of the prompts.

#macro NovaPadInk #DED2EC

// ---- The page of the controls

function NovaPad_Draw(state, item, x, y, width, height) {
    var middle_x = x + width / 2;
    var middle_y = y + height / 2;
    var chosen = item.kind == "action" ? NovaRemap_Shown(item.verb, state.device) : undefined;
    var screen = NovaPad_Look().shape.screen;
    if (state.device == Input_Index.Keyboard) {
        NovaPad_DrawKeyboard(middle_x, middle_y + 27, 0.96, chosen);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y - 37, 96, 46);
    } else if (screen != undefined) { // of its own
        NovaPad_DrawGamepad(middle_x, middle_y + 10, 0.98, chosen, true);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y + 10, screen[0] * 0.98 - 5, screen[1] * 0.98 - 5);
    } else {
        NovaPad_DrawGamepad(middle_x, middle_y + 17, 0.93, chosen, true);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y - 62, 130, 20);
    }
}

// What is written on the screen: the action, and its button below it or, if the screen is flat, behind it
function NovaPad_DrawScreen(state, chosen, x, y, width, height) {
    NovaUI_Glass(NovaGlass.Track, x - width / 2, y - height / 2, width, height);
    if (chosen == undefined) return;
    var label = NovaRemap_Items(state.device)[state.bind_focus].label;
    var flat = height < 30;
    var size = flat ? 1 : min(0.85, (width - 4) / NovaUI_TextWidth(label, 1));
    var glyph = chosen.__type == undefined ? 0 : NovaUI_GlyphWidth(chosen, flat ? 18 : 22);
    var button_x = x;
    var button_y = y + 8;
    if (flat) {
        var wide = NovaUI_TextWidth(label, size) + 6 + 18;
        NovaUI_Text(x - wide / 2, y - 7.5, label, size, c_white);
        button_x = x + wide / 2 - 9;
        button_y = y;
    } else NovaUI_Text(x, y - height / 2 + 3, label, size, c_white, 0.5);
    if (state.capture) NovaUI_Text(button_x, button_y - 10, "?", 1.4, NovaGold, 0.5, 0.6 + 0.4 * sin(current_time / 200));
    else if (glyph > 0) NovaUI_Glyph(chosen, button_x - glyph / 2, button_y, flat ? 18 : 22);
}

// Does an action use this button?
function NovaPad_Used(value, device) {
    var items = NovaRemap_Items(device);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action" && items[i].kind != "fixed") continue;
        var binding = NovaRemap_Binding(items[i].verb, device);
        if (binding.__type != undefined && binding.__value == value) return true;
    }
    return false;
}

// ---- The controller

// (x, y) is the middle of its body, which has 150 to 160 units and up to 120 at a `size` of 1. The shoulders stand out over it by 14 more
function NovaPad_DrawGamepad(x, y, size, chosen = undefined, with_signs = false) {
    var look = NovaPad_Look();
    var width = 0.5 + 0.5 * size;
    for (var i = 0; i < array_length(look.lines); i++) NovaPen_Stroke(look.lines[i].path, x, y, size, look.lines[i].side, width, NovaPadInk, look.lines[i].alpha);
    for (var i = 0; i < array_length(look.buttons); i++) {
        var button = look.buttons[i];
        if (!NovaPad_Has(button.value)) continue;
        if (NovaPad_Is(chosen, button.value)) NovaPen_Stroke(button.path, x, y, size, button.side, 1.8 * width, NovaGold, 1);
        else NovaPen_Stroke(button.path, x, y, size, button.side, width, NovaPadInk, button.alpha * NovaPad_Light(button.value));
    }
    if (with_signs) {
        for (var i = 0; i < array_length(look.signs); i++) NovaPad_DrawSign(look.signs[i], x, y, size, chosen);
    }
    NovaPad_DrawStick(look.shape.stick_l, gp_stickl, gp_axislh, x, y, size, chosen);
    NovaPad_DrawStick(look.shape.stick_r, gp_stickr, gp_axisrh, x, y, size, chosen);
    NovaPad_DrawWay(look.cross, x, y, size, chosen);
    for (var value = gp_face1; value <= gp_face4; value++) NovaPad_DrawLetter(look.shape.faces, value, x, y, size, chosen);
}

// The two lower shoulders are an axis for the game's input library
function NovaPad_Is(binding, value) { return binding != undefined && binding.__type != undefined && binding.__value == value; }

// Whether somebody presses this button now, on any of them
function NovaPad_Pressed(value) {
    for (var pad = 0; pad < gamepad_get_device_count(); pad++) if (gamepad_is_connected(pad) && gamepad_button_check_pressed(pad, value)) return true;
    return false;
}

// Buttons that do nothing are faint
function NovaPad_Light(value) { return NovaPad_Used(value, Input_Index.Gamepad) ? 1 : 0.4; }

// The sign of a shoulder with its line
function NovaPad_DrawSign(sign, x, y, size, chosen) {
    if (!NovaPad_Has(sign.value)) return;
    var here = NovaPad_Is(chosen, sign.value);
    var light = here ? 1 : NovaPad_Light(sign.value);
    NovaPen_Stroke(sign.lead, x, y, size, sign.side, 0.7, here ? NovaGold : NovaPadInk, here ? 1 : 0.45 * light);
    var frame = NovaGlyph({__type: "gamepad button", __value: sign.value});
    NovaUI_ButtonPicture(frame, x + sign.x * size, y + sign.y * size, 15 * NovaUI_GlyphScale(frame), here ? NovaGold : c_white, light);
}

// It shines when it is pressed for the chosen action, or pushed to a side. Some can only be pushed
function NovaPad_DrawStick(stick, value, axis, x, y, size, chosen) {
    if (!NovaPad_Has(value) && !NovaPad_Has(axis)) return;
    var px = x + stick[0] * size, py = y + stick[1] * size;
    var width = 0.5 + 0.5 * size;
    var pressed = NovaPad_Is(chosen, value), pushed = NovaPad_Is(chosen, axis) || NovaPad_Is(chosen, axis + 1);
    NovaPen_Stroke(NovaPen_Circle(0, 0, stick[2]), px, py, size, 1, pushed ? 1.8 * width : width, pushed ? NovaGold : NovaPadInk, pushed ? 1 : 0.6);
    if (pressed) NovaPen_Dot(px, py, (stick[3] > 0 ? stick[3] : stick[2] - 3) * size, NovaGold);
    else if (stick[3] > 0) NovaPen_Stroke(NovaPen_Circle(0, 0, stick[3]), px, py, size, 1, width, NovaPadInk, 0.85);
}

// The chosen way of the cross
function NovaPad_DrawWay(cross, x, y, size, chosen) {
    static ways = [[0, -1], [0, 1], [-1, 0], [1, 0]]; // as gp_padu to gp_padr
    for (var i = 0; i < 4; i++) {
        if (!NovaPad_Is(chosen, gp_padu + i)) continue;
        var out = cross[3] * (cross[0] == NovaPadCross.Buttons ? 1 : 0.7);
        NovaPen_Dot(x + (cross[1] + ways[i][0] * out) * size, y + (cross[2] + ways[i][1] * out) * size, (cross[0] == NovaPadCross.Buttons ? 0.45 : 0.24) * cross[3] * size, NovaGold);
    }
}

// The four places of the buttons at the right: below, right, left, above (NovaPad_Place)
function NovaPad_PlaceX(place) { return place == 1 ? 1 : (place == 2 ? -1 : 0); }
function NovaPad_PlaceY(place) { return place == 0 ? 1 : (place == 3 ? -1 : 0); }

// One of the four buttons with what stands on it, as a line or in full gold
function NovaPad_DrawLetter(faces, value, x, y, size, chosen) {
    var place = NovaPad_Place(value);
    var px = x + (faces[0] + NovaPad_PlaceX(place) * faces[2]) * size, py = y + (faces[1] + NovaPad_PlaceY(place) * faces[2]) * size;
    if (NovaPad_Is(chosen, value)) NovaUI_ButtonPicture(NovaGlyph(chosen), px, py, 1.52 * faces[2] * size, NovaGold, 1);
    else NovaUI_ButtonPicture(NovaGlyph_Line(place), px, py, 1.36 * faces[2] * size, c_white, 0.9 * NovaPad_Light(value));
}

// ---- The keyboard

// Rows of a keyboard: name of the key, its code and its width, 1 for a letter
global.NovaKeyRows = [
    [["ESC", vk_escape, 1], ["", -1, 0.5], ["F1", vk_f1, 1], ["F2", vk_f2, 1], ["F3", vk_f3, 1], ["F4", vk_f4, 1], ["", -1, 0.25], ["F5", vk_f5, 1], ["F6", vk_f6, 1], ["F7", vk_f7, 1], ["F8", vk_f8, 1],
        ["", -1, 0.25], ["F9", vk_f9, 1], ["F10", vk_f10, 1], ["F11", vk_f11, 1], ["F12", vk_f12, 1]],
    [["", 0, 1], ["1", ord("1"), 1], ["2", ord("2"), 1], ["3", ord("3"), 1], ["4", ord("4"), 1], ["5", ord("5"), 1], ["6", ord("6"), 1], ["7", ord("7"), 1], ["8", ord("8"), 1], ["9", ord("9"), 1],
        ["0", ord("0"), 1], ["-", 189, 1], ["=", 187, 1], ["", vk_backspace, 2], ["", -1, 0.4], ["", vk_insert, 1], ["", vk_home, 1], ["", vk_pageup, 1]],
    [["", vk_tab, 1.5], ["Q", ord("Q"), 1], ["W", ord("W"), 1], ["E", ord("E"), 1], ["R", ord("R"), 1], ["T", ord("T"), 1], ["Y", ord("Y"), 1], ["U", ord("U"), 1], ["I", ord("I"), 1], ["O", ord("O"), 1],
        ["P", ord("P"), 1], ["", 219, 1], ["", 221, 1], ["", 220, 1.5], ["", -1, 0.4], ["", vk_delete, 1], ["", vk_end, 1], ["", vk_pagedown, 1]],
    [["", 0, 1.8], ["A", ord("A"), 1], ["S", ord("S"), 1], ["D", ord("D"), 1], ["F", ord("F"), 1], ["G", ord("G"), 1], ["H", ord("H"), 1], ["J", ord("J"), 1], ["K", ord("K"), 1], ["L", ord("L"), 1],
        ["", 186, 1], ["", 222, 1], ["", vk_enter, 2.2]],
    [["", vk_shift, 2.3], ["Z", ord("Z"), 1], ["X", ord("X"), 1], ["C", ord("C"), 1], ["V", ord("V"), 1], ["B", ord("B"), 1], ["N", ord("N"), 1], ["M", ord("M"), 1], ["", 188, 1], ["", 190, 1], ["", 191, 1],
        ["", vk_shift, 2.7], ["", -1, 1.4], ["", vk_up, 1]],
    [["", vk_control, 1.6], ["", 0, 1.2], ["", vk_alt, 1.4], ["", vk_space, 6.4], ["", vk_alt, 1.4], ["", 0, 1.4], ["", vk_control, 1.6], ["", -1, 0.4], ["", vk_left, 1], ["", vk_down, 1], ["", vk_right, 1]]
];

// The left and the right one of these keys count as one
function NovaPad_KeyCode(value) {
    if (value == 160 || value == 161) return vk_shift;
    if (value == 162 || value == 163) return vk_control;
    if (value == 164 || value == 165) return vk_alt;
    return is_string(value) ? ord(value) : value;
}

// (x, y) is its middle, it has 166x60 units at a `size` of 1
function NovaPad_DrawKeyboard(x, y, size, chosen = undefined) {
    var used = {};
    var items = NovaRemap_Items(Input_Index.Keyboard);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action" && items[i].kind != "fixed") continue;
        var binding = NovaRemap_Binding(items[i].verb, Input_Index.Keyboard);
        if (binding.__type == "key") variable_struct_set(used, string(NovaPad_KeyCode(binding.__value)), true);
    }
    var here = chosen != undefined && chosen.__type == "key" ? NovaPad_KeyCode(chosen.__value) : -2;
    var unit = 8.6 * size;
    var left = x - 9.2 * unit;
    var top = y - 3 * unit;
    var body = {glass: [0.20, 0.17, 0.26, 1], line: [0.85, 0.78, 0.90, 0.35], shape: [4, 1.2, 0.4, 5], shade: [0.5, 2, 0, 0], sheen: 0.10};
    NovaUI_DrawGlass(body, left - 4, top - 4, 18.4 * unit + 7, 6 * unit + 8, 1);
    for (var r = 0; r < array_length(global.NovaKeyRows); r++) {
        var keys = global.NovaKeyRows[r];
        var px = left;
        for (var k = 0; k < array_length(keys); k++) {
            var width = keys[k][2] * unit;
            var code = keys[k][1];
            if (code != -1) {
                var lit = code == here;
                var known = variable_struct_exists(used, string(code));
                NovaUI_Fill(px + 0.5, top + r * unit + 0.5, width - 1, unit - 1, lit ? NovaGold : (known ? #8C7CA8 : #3A3250), 1, 0.8, 0.12);
            }
            px += width;
        }
    }
}
