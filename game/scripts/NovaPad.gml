// A gamepad and a keyboard as pictures, so that one sees where a button lies. The one of the chosen action shines, the other ones in use
// can be seen, the rest is quiet.

// Where the buttons lie on the gamepad: value of the binding, place from the middle of the pad, size
global.NovaPadButtons = [
    {value: gp_shoulderlb, x: -65, y: -44, size: 14}, {value: gp_shoulderl, x: -48, y: -44, size: 14},
    {value: gp_shoulderrb, x: 65, y: -44, size: 14}, {value: gp_shoulderr, x: 48, y: -44, size: 14},
    {value: gp_face4, x: 58, y: -22, size: 13}, {value: gp_face1, x: 58, y: 2, size: 13},
    {value: gp_face3, x: 46, y: -10, size: 13}, {value: gp_face2, x: 70, y: -10, size: 13},
    {value: gp_stickl, x: -54, y: 25, size: 18}, {value: gp_stickr, x: 54, y: 25, size: 18},
    {value: gp_select, x: -24, y: 36, size: 12}, {value: gp_start, x: 24, y: 36, size: 12}
];
// The arms of its cross: value and direction
global.NovaPadArms = [[gp_padu, 0, -1], [gp_padr, 1, 0], [gp_padd, 0, 1], [gp_padl, -1, 0]];

function NovaPad_Body(size) {
    return {glass: [0.20, 0.17, 0.26, 1], line: [0.85, 0.78, 0.90, 0.35], shape: [13 * size, 1.2, 0.4, 5], shade: [0.5, 2, 0, 0], sheen: 0.10};
}

function NovaPad_Draw(state, item, x, y, width, height) {
    var middle_x = x + width / 2;
    var middle_y = y + height / 2;
    var chosen = item.kind == "action" ? NovaRemap_Binding(item.verb, state.device) : undefined;
    if (state.device == Input_Index.Gamepad) {
        NovaPad_DrawGamepad(middle_x, middle_y + 6, 1, chosen);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y - 1, 66, 48);
    } else {
        NovaPad_DrawKeyboard(middle_x, middle_y + 27, 0.96, chosen);
        NovaPad_DrawScreen(state, chosen, middle_x, middle_y - 37, 96, 46);
    }
}

// What is written on the screen in the middle: the action and its button
function NovaPad_DrawScreen(state, chosen, x, y, width, height) {
    NovaUI_Glass(NovaGlass.Track, x - width / 2, y - height / 2, width, height);
    if (chosen == undefined) return;
    var label = NovaRemap_Items(state.device)[state.bind_focus].label;
    NovaUI_Text(x, y - height / 2 + 3, label, min(0.85, (width - 4) / NovaUI_TextWidth(label, 1)), c_white, 0.5);
    if (state.capture) NovaUI_Text(x, y - 2, "?", 1.4, NovaGold, 0.5, 0.6 + 0.4 * sin(current_time / 200));
    else if (chosen.__type != undefined) NovaUI_Glyph(chosen, x - NovaUI_GlyphWidth(chosen, 22) / 2, y + 8, 22);
}

// Does an action use this button?
function NovaPad_Used(value, device) {
    var items = NovaRemap_Items(device);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action" && items[i].kind != "fixed") continue;
        var binding = NovaRemap_Binding(items[i].verb, device);
        if (binding.__type != undefined && binding.__type != "gamepad axis" && binding.__value == value) return true;
    }
    return false;
}

// (x, y) is the middle of its body, which has 160x84 units at a `size` of 1
function NovaPad_DrawGamepad(x, y, size, chosen = undefined) {
    // Shoulders behind the body, then the body
    NovaUI_Glass(NovaGlass.Button, x - 75 * size, y - 54 * size, 37 * size, 22 * size);
    NovaUI_Glass(NovaGlass.Button, x + 38 * size, y - 54 * size, 37 * size, 22 * size);
    NovaUI_DrawGlass(NovaPad_Body(size), x - 80 * size, y - 36 * size, 160 * size, 84 * size, 1);
    NovaPad_DrawCross(x - 57 * size, y - 10 * size, size, chosen);
    for (var i = 0; i < array_length(global.NovaPadButtons); i++) {
        var button = global.NovaPadButtons[i];
        var here = NovaPad_Is(chosen, button.value);
        var extent = button.size * size;
        var left = x + button.x * size - extent / 2;
        var top = y + button.y * size - extent / 2;
        if (here) NovaUI_DrawLight(left - 2, top - 2, extent + 4, extent + 4, extent, 1.2, #FFF4A8, #FFD860, 0.9, 1);
        NovaUI_Glyph({__type: "gamepad button", __value: button.value}, left, y + button.y * size, extent, here || NovaPad_Used(button.value, Input_Index.Gamepad) ? 1 : 0.3);
    }
}

function NovaPad_Is(binding, value) { return binding != undefined && binding.__type == "gamepad button" && binding.__value == value; }

function NovaPad_DrawCross(x, y, size, chosen) {
    var arm = 13.5 * size;
    var half = 4.4 * size;
    NovaUI_Fill(x - arm, y - half + 1 * size, 2 * arm, 2 * half, #1A1424, 0.8, 1.4 * size);
    NovaUI_Fill(x - half, y - arm + 1 * size, 2 * half, 2 * arm, #1A1424, 0.8, 1.4 * size);
    NovaUI_Fill(x - arm, y - half, 2 * arm, 2 * half, c_white, 1, 1.4 * size);
    NovaUI_Fill(x - half, y - arm, 2 * half, 2 * arm, c_white, 1, 1.4 * size);
    for (var i = 0; i < 4; i++) {
        var way = global.NovaPadArms[i];
        var px = x + way[1] * 9 * size;
        var py = y + way[2] * 9 * size;
        if (NovaPad_Is(chosen, way[0])) {
            NovaUI_Fill(px - half, py - half, 2 * half, 2 * half, NovaGold, 1, 1.4 * size);
            NovaUI_DrawLight(px - half - 1.5, py - half - 1.5, 2 * half + 3, 2 * half + 3, 2 * half, 1.2, #FFF4A8, #FFD860, 0.9, 1);
        }
        draw_set_color(#3A3048);
        draw_set_alpha(global.NovaUI.alpha);
        var wide = 2.4 * size;
        draw_triangle(px + way[1] * wide, py + way[2] * wide, px - way[1] * 1.2 * size + way[2] * wide, py - way[2] * 1.2 * size + way[1] * wide,
            px - way[1] * 1.2 * size - way[2] * wide, py - way[2] * 1.2 * size - way[1] * wide, false);
    }
    draw_set_alpha(1);
    draw_set_color(c_white);
}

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
    NovaUI_DrawGlass(NovaPad_Body(0.3), left - 4, top - 4, 18.4 * unit + 7, 6 * unit + 8, 1);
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
