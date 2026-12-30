// A controller and a keyboard as pictures, so that one sees where a button lies. The one of the chosen action shines in gold, the others in use can be
// seen, the rest is quiet. The controller is a drawing of the one in the player's hands (NovaPadShapes.gml), its letters are those of the prompts.

#macro NovaPadInk #DED2EC

// ---- The page of the controls

function NovaPad_Draw(state, item, x, y, width, height) {
    var middle_x = x + width / 2;
    var middle_y = y + height / 2;
    var chosen = NovaRemap_HasKeys(item) ? NovaRemap_Shown(item.verb, state.device, NovaRemap_Index(state)) : undefined;
    var stick_sword = item.kind == "action" && item.verb == "sword" && NovaHands_RightOn();
    var screen = NovaPad_Look().shape.screen;
    if (state.device == Input_Index.Keyboard) {
        NovaPad_DrawKeyboard(middle_x, middle_y + 27, 0.96, item, state.bind_key);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y - 37, 96, 46);
    } else if (NovaTouch_There()) NovaPadGlass_Draw(state, chosen, middle_x, middle_y, width - 16, height - 16);
    else if (screen != undefined) { // of its own
        NovaPad_DrawGamepad(middle_x, middle_y + 10, 0.98, chosen, true, stick_sword);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y + 10, screen[0] * 0.98 - 5, screen[1] * 0.98 - 5);
    } else {
        NovaPad_DrawGamepad(middle_x, middle_y + 17, 0.93, chosen, true, stick_sword);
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
        if (!NovaRemap_HasKeys(items[i]) && items[i].kind != "fixed") continue;
        var binding = NovaRemap_Binding(items[i].verb, device);
        if (binding.__type != undefined && binding.__value == value) return true;
    }
    return false;
}

// ---- The controller

// (x, y) is the middle of its body, which has 150 to 160 units and up to 120 at a `size` of 1. The shoulders stand out over it by 14 more
function NovaPad_DrawGamepad(x, y, size, chosen = undefined, with_signs = false, with_stick = false) {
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
    NovaPad_DrawStick(look.shape.stick_r, gp_stickr, gp_axisrh, x, y, size, chosen, with_stick);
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
function NovaPad_DrawStick(stick, value, axis, x, y, size, chosen, also = false) {
    if (!NovaPad_Has(value) && !NovaPad_Has(axis)) return;
    var px = x + stick[0] * size, py = y + stick[1] * size;
    var width = 0.5 + 0.5 * size;
    var pressed = NovaPad_Is(chosen, value), pushed = NovaPad_Is(chosen, axis) || NovaPad_Is(chosen, axis + 1) || also;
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

// Its rows: the number of each key and its width, 1 for a letter. -1 is a gap, 0 a key that the game doesn't know. Letters and signs lie where Americans
// have them, and what is written there may be another one
global.NovaKeyRows = [
    [[vk_escape, 1], [-1, 0.5], [vk_f1, 1], [vk_f2, 1], [vk_f3, 1], [vk_f4, 1], [-1, 0.25], [vk_f5, 1], [vk_f6, 1], [vk_f7, 1], [vk_f8, 1],
        [-1, 0.25], [vk_f9, 1], [vk_f10, 1], [vk_f11, 1], [vk_f12, 1]],
    [[0, 1], [ord("1"), 1], [ord("2"), 1], [ord("3"), 1], [ord("4"), 1], [ord("5"), 1], [ord("6"), 1], [ord("7"), 1], [ord("8"), 1], [ord("9"), 1],
        [ord("0"), 1], [189, 1], [187, 1], [vk_backspace, 2], [-1, 0.4], [vk_insert, 1], [vk_home, 1], [vk_pageup, 1]],
    [[vk_tab, 1.5], [ord("Q"), 1], [ord("W"), 1], [ord("E"), 1], [ord("R"), 1], [ord("T"), 1], [ord("Y"), 1], [ord("U"), 1], [ord("I"), 1], [ord("O"), 1],
        [ord("P"), 1], [219, 1], [221, 1], [220, 1.5], [-1, 0.4], [vk_delete, 1], [vk_end, 1], [vk_pagedown, 1]],
    [[0, 1.8], [ord("A"), 1], [ord("S"), 1], [ord("D"), 1], [ord("F"), 1], [ord("G"), 1], [ord("H"), 1], [ord("J"), 1], [ord("K"), 1], [ord("L"), 1],
        [186, 1], [222, 1], [vk_enter, 2.2]],
    [[vk_shift, 2.3], [ord("Z"), 1], [ord("X"), 1], [ord("C"), 1], [ord("V"), 1], [ord("B"), 1], [ord("N"), 1], [ord("M"), 1], [188, 1], [190, 1], [191, 1],
        [vk_shift, 2.7], [-1, 1.4], [vk_up, 1]],
    [[vk_control, 1.6], [0, 1.2], [vk_alt, 1.4], [vk_space, 6.4], [vk_alt, 1.4], [0, 1.4], [vk_control, 1.6], [-1, 0.4], [vk_left, 1], [vk_down, 1], [vk_right, 1]]
];

function NovaPad_KeyPlace(code) { return (code >= ord("0") && code <= ord("Z")) || code >= 186 ? NovaKeyPlaces + code : code; }

// (x, y) is its middle, it has 166x60 units at a `size` of 1. The first key of each action has more colour than the second, and says its letter where one could
// read it. Both of the chosen action shine, most of all the one that is chosen (`index`)
function NovaPad_DrawKeyboard(x, y, size, item = undefined, index = 0) {
    static colours = [#3A3250, #5C4F7A, #9484B4, #8E7434, NovaGold];
    var ranks = {}, items = NovaRemap_Items(Input_Index.Keyboard);
    for (var i = 0; i < 2 * array_length(items); i++) {
        var one = items[i div 2];
        var key = NovaRemap_HasKeys(one) || one.kind == "fixed" ? NovaRemap_Key(NovaRemap_Binding(one.verb, Input_Index.Keyboard, i mod 2)) : "none";
        ranks[$ key] = max(ranks[$ key] ?? 0, one == item ? (i mod 2 == index ? 4 : 3) : 2 - i mod 2);
    }
    var unit = 8.6 * size;
    var left = x - 9.2 * unit;
    var top = y - 3 * unit;
    var letters = floor((unit - 1.5) * global.NovaUI.pixels / 10) / global.NovaUI.pixels; // whole pixels of the screen, 0 if there is no room
    var body = {glass: [0.20, 0.17, 0.26, 1], line: [0.85, 0.78, 0.90, 0.35], shape: [4, 1.2, 0.4, 5], shade: [0.5, 2, 0, 0], sheen: 0.10};
    NovaUI_DrawGlass(body, left - 4, top - 4, 18.4 * unit + 7, 6 * unit + 8, 1);
    var ink = global.NovaUI.ink;
    global.NovaUI.ink = {colour: NovaInk, edge: 0};
    for (var r = 0; r < array_length(global.NovaKeyRows); r++) {
        var keys = global.NovaKeyRows[r];
        var px = left;
        for (var k = 0; k < array_length(keys); k++) {
            var width = keys[k][1] * unit, code = keys[k][0];
            if (code != -1) {
                var place = NovaPad_KeyPlace(code), rank = ranks[$ "key:" + string(NovaKey_One(place)) + ":"] ?? 0;
                NovaUI_Fill(px + 0.5, top + r * unit + 0.5, width - 1, unit - 1, colours[rank], 1, 0.8, 0.12);
                if (rank > 1 && letters > 0 && place >= NovaKeyPlaces) NovaUI_Text(px + width / 2, top + (r + 0.5) * unit - 7.5 * letters, NovaKey_Written(place), letters, NovaInk, 0.5);
            }
            px += width;
        }
    }
    global.NovaUI.ink = ink;
}
