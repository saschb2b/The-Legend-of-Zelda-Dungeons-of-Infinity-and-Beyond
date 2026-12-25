// Changing buttons and keys, one action at a time. Confirm, Back and Pause cannot be changed, so nobody can lock themselves out.

// Why the Input library stopped waiting for a button
enum NovaScanEnd {
    LostFocus = -21,
    TimedOut = -20,
    SourceChanged = -11,
    SourceInvalid = -10
}

global.NovaRemapping = false;
global.NovaRemapState = undefined; // the state of the options page that waits for a button
global.NovaRemapDefaults = undefined;
global.NovaRemapLists = [NovaRemap_List(Input_Index.Gamepad), NovaRemap_List(Input_Index.Keyboard)];

function NovaRemap_List(device) {
    var groups = device == Input_Index.Keyboard ? [["Movement", [["up", "Up"], ["down", "Down"], ["left", "Left"], ["right", "Right"]]]] : [];
    array_push(groups,
        ["Combat", [["sword", "Sword"], ["item", "Item"], ["strafe", "Strafe"]]],
        ["World", [["action", "Interact"], ["map", "Map"], ["hud", "Status"]]],
        ["Menus", [["inventory", "Inventory"], ["nova_bag_previous", "Previous bag"], ["nova_bag_next", "Next bag"]]]);
    var items = [];
    for (var g = 0; g < array_length(groups); g++) {
        array_push(items, {kind: "header", label: groups[g][0]});
        var actions = groups[g][1];
        for (var a = 0; a < array_length(actions); a++) array_push(items, {kind: "action", verb: actions[a][0], label: actions[a][1]});
    }
    array_push(items, {kind: "reset", label: "Restore all defaults"});
    array_push(items, {kind: "header", label: "Fixed"});
    array_push(items, {kind: "fixed", verb: NovaVerb_Confirm, label: "Confirm"}, {kind: "fixed", verb: NovaVerb_Back, label: "Back"}, {kind: "fixed", verb: "menu_access", label: "Pause"});
    return items;
}

function NovaRemap_Items(device) { return global.NovaRemapLists[device]; }
function NovaRemap_Focusable(item) { return item.kind == "action" || item.kind == "reset"; }
function NovaRemap_Profile(device) { return device == Input_Index.Gamepad ? "gamepad" : "keyboard"; }
function NovaRemap_Noun(device) { return device == Input_Index.Gamepad ? "button" : "key"; }

function NovaRemap_Default(verb, device) {
    if (global.NovaRemapDefaults == undefined) global.NovaRemapDefaults = __input_config_verbs();
    var value = variable_struct_get(device == Input_Index.Gamepad ? global.NovaRemapDefaults.gamepad : global.NovaRemapDefaults.keyboard, verb);
    return is_array(value) ? value[0] : value;
}

function NovaRemap_Binding(verb, device) {
    return NovaBinding_Here(verb, input_binding_get(verb, 0, 0, NovaRemap_Profile(device)));
}

// Nothing where the controller doesn't have that button
function NovaRemap_Shown(verb, device) {
    var binding = NovaRemap_Binding(verb, device);
    return NovaHint_CanPress(binding) ? binding : input_binding_empty();
}

// Whether an action other than Status lies on this button of the controller
function NovaRemap_Takes(value) {
    var items = NovaRemap_Items(Input_Index.Gamepad);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind == "action" && items[i].verb != "hud" && NovaPad_Is(input_binding_get(items[i].verb, 0, 0, "gamepad"), value)) return true;
    }
    return false;
}

// A text that is the same for bindings that are the same
function NovaRemap_Key(binding) {
    if (!is_struct(binding) || binding.__type == undefined) return "none";
    var value = binding.__value;
    // The left and the right one of these keys count as one
    if (binding.__type == "key") {
        if (value == 160 || value == 161) value = vk_shift;
        if (value == 162 || value == 163) value = vk_control;
        if (value == 164 || value == 165) value = vk_alt;
    }
    var axis = variable_struct_exists(binding, "__axis_negative") && binding.__type == "gamepad axis" ? string(binding.__axis_negative) : "";
    return string(binding.__type) + ":" + string(value) + ":" + axis;
}

function NovaRemap_Changed(verb, device) {
    return NovaRemap_Key(input_binding_get(verb, 0, 0, NovaRemap_Profile(device))) != NovaRemap_Key(NovaRemap_Default(verb, device));
}

// Does the player use buttons of their own on this device?
function NovaRemap_Custom(device) {
    var items = NovaRemap_Items(device);
    for (var i = 0; i < array_length(items); i++) if (items[i].kind == "action" && NovaRemap_Changed(items[i].verb, device)) return true;
    return false;
}

function NovaRemap_Assign(verb, binding, device) {
    var moved = NovaRemap_Swap(verb, binding, device);
    User_SaveControls();
    return moved;
}

// A button that another action already uses swaps the two, so no action is left without one. Answers what is said about it.
function NovaRemap_Swap(verb, binding, device) {
    var profile = NovaRemap_Profile(device);
    var previous = NovaRemap_Binding(verb, device);
    if (NovaRemap_Key(previous) == NovaRemap_Key(binding)) return "";
    var moved = "";
    var items = NovaRemap_Items(device);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action" || items[i].verb == verb || NovaRemap_Key(NovaRemap_Binding(items[i].verb, device)) != NovaRemap_Key(binding)) continue;
        input_binding_set(items[i].verb, previous.__type == undefined ? input_binding_empty() : previous, 0, 0, profile);
        moved = " " + items[i].label + " took its old " + NovaRemap_Noun(device) + ".";
    }
    input_binding_set(verb, binding, 0, 0, profile);
    // A button that only stands in for the first one of Status counts as that one, so it lies there again on a controller that has it
    var first = NovaRemap_Default("hud", device);
    if (NovaRemap_Key(NovaRemap_Binding("hud", device)) == NovaRemap_Key(NovaBinding_Here("hud", first))) input_binding_set("hud", first, 0, 0, profile);
    NovaPage_Forget();
    return moved;
}

function NovaRemap_Reset(device) {
    input_profile_reset_bindings(NovaRemap_Profile(device));
    NovaPage_Forget();
    User_SaveControls();
}

function NovaRemap_Notice(state, text) {
    state.notice = text;
    state.notice_time = current_time;
}

// For a moment it stands in place of the help
function NovaRemap_HasNotice(state) { return state.notice != "" && current_time - state.notice_time < 4000; }

// The buttons, or the keys, that an action can be put on
function NovaRemap_Choices(device) {
    if (device == Input_Index.Gamepad) return [gp_face1, gp_face2, gp_face3, gp_face4, gp_start, gp_shoulderl, gp_shoulderr, gp_shoulderlb, gp_shoulderrb, gp_stickl, gp_stickr];
    return [vk_left, vk_right, vk_up, vk_down, vk_control, vk_alt, vk_shift, vk_space, vk_enter, vk_home, vk_end, vk_pageup, vk_pagedown, vk_insert, vk_delete,
        188, 190, 220, 222, 189, 187, 186, // , . \ ' - = ;
        vk_f1, vk_f2, vk_f3, vk_f4, vk_f5, vk_f6, vk_f7, vk_f8, vk_f9, vk_f10, vk_f12, // F11 is for the full screen
        vk_numpad0, vk_numpad1, vk_numpad2, vk_numpad3, vk_numpad4, vk_numpad5, vk_numpad6, vk_numpad7, vk_numpad8, vk_numpad9, vk_decimal, vk_divide, vk_multiply, vk_subtract, vk_add,
        "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0"];
}

// Waits for a button
function NovaRemap_Begin(state) {
    var ignored = state.device == Input_Index.Gamepad ? [gp_axislh, gp_axislv, gp_axisrh, gp_axisrv, gp_padl, gp_padr, gp_padu, gp_padd] : [];
    input_binding_scan_params_set(ignored, NovaRemap_Choices(state.device));
    state.capture = true;
    state.notice = "";
    global.NovaRemapState = state;
    global.NovaRemapping = true;
    input_binding_scan_start(NovaRemap_Success, NovaRemap_Failure);
}

function NovaRemap_End(state) {
    state.capture = false;
    global.NovaRemapping = false;
    input_binding_scan_abort();
    input_binding_scan_params_clear();
    input_clear_momentary(true);
}

function NovaRemap_Success(binding) {
    var state = global.NovaRemapState;
    if (!is_struct(state) || !state.capture) return;
    var item = NovaRemap_Items(state.device)[state.bind_focus];
    var moved = NovaRemap_Assign(item.verb, binding, state.device);
    NovaRemap_End(state);
    state.chosen = true;
    NovaRemap_Notice(state, item.label + " changed." + moved);
    audio_play_sound(Sound_TextDone, 1, false);
}

function NovaRemap_Failure(code) {
    var state = global.NovaRemapState;
    if (!is_struct(state) || !state.capture) return;
    // A controller that was plugged in or a window that lost the focus for a moment is no reason to stop
    if (code == NovaScanEnd.SourceInvalid || code == NovaScanEnd.SourceChanged || code == NovaScanEnd.LostFocus) {
        input_binding_scan_start(NovaRemap_Success, NovaRemap_Failure);
        return;
    }
    var item = NovaRemap_Items(state.device)[state.bind_focus];
    NovaRemap_End(state);
    NovaRemap_Notice(state, (code == NovaScanEnd.TimedOut ? "Nothing pressed. " : "Stopped. ") + item.label + " is unchanged.");
}

function NovaRemap_Cancel(state) {
    NovaRemap_End(state);
    NovaRemap_Notice(state, "Cancelled.");
    audio_play_sound(Sound_Throw, 1, false);
}

// The library hears nothing but the buttons it scans for, so this asks the devices themselves
function NovaRemap_CancelPressed() {
    return keyboard_check_pressed(vk_escape) || input_check_pressed("menu_access") || NovaPad_Pressed(gp_select);
}

function NovaRemap_Move(state, delta) {
    var items = NovaRemap_Items(state.device);
    var count = array_length(items);
    do {
        state.bind_focus = (state.bind_focus + delta + count) mod count;
    } until (NovaRemap_Focusable(items[state.bind_focus]));
    NovaRemap_Scroll(state);
}

// Answers true when the player leaves the page
function NovaRemap_Step(state, close, confirm, vertical, reset) {
    if (state.capture) {
        if (NovaRemap_CancelPressed()) NovaRemap_Cancel(state);
        return false;
    }
    if (state.chosen) { // by a button that means nothing else in this step, and an ALT nothing when it is let go
        state.chosen = false;
        global.NovaAltTime = -10000;
        return false;
    }
    var item = NovaRemap_Items(state.device)[state.bind_focus];
    if (close) {
        audio_play_sound(Sound_Throw, 1, false);
        input_clear_momentary(true);
        return true;
    }
    if (vertical != 0) {
        NovaRemap_Move(state, vertical);
        state.notice = "";
        audio_play_sound(Sound_Text, 1, false);
    } else if (reset && item.kind == "action" && NovaRemap_Changed(item.verb, state.device)) {
        NovaRemap_Notice(state, item.label + " restored." + NovaRemap_Assign(item.verb, NovaRemap_Default(item.verb, state.device), state.device));
        audio_play_sound(Sound_TextDone, 1, false);
        input_clear_momentary(true);
    } else if (confirm) {
        input_clear_momentary(true);
        if (item.kind == "reset") {
            if (NovaRemap_Custom(state.device)) NovaOptions_Ask(state, "device");
        } else {
            audio_play_sound(Sound_TextDone, 1, false);
            NovaRemap_Begin(state);
        }
    }
    return false;
}

function NovaRemap_Layout(device) {
    var row_height = 18;
    if (device == Input_Index.Keyboard) {
        // A key is 16 pixels of its letters high (NovaUI_DrawKey). At 640 x 480 that is more than a row, and one key would lie on the next
        var letters = max(1, round(16 * NovaHint_Pixels() / 21));
        row_height = max(row_height, 16 * letters / min(display_get_gui_width() / 400, display_get_gui_height() / 300) + 1);
    }
    return {x: 25, width: 166, top: 18, bottom: 158, header_height: 15, row_height: row_height, right: 181};
}

function NovaRemap_Rows(state) {
    var layout = NovaRemap_Layout(state.device);
    var items = NovaRemap_Items(state.device);
    var rows = [];
    var cursor = 0;
    for (var i = 0; i < array_length(items); i++) {
        var height = items[i].kind == "header" ? layout.header_height : layout.row_height;
        array_push(rows, {item: items[i], y: cursor, height: height});
        cursor += height;
    }
    return {rows: rows, total: cursor, visible: layout.bottom - layout.top};
}

// Keeps the focused action inside the list, with the heading above it and what follows and cannot be chosen
function NovaRemap_Scroll(state) {
    var list = NovaRemap_Rows(state), last = state.bind_focus;
    while (last + 1 < array_length(list.rows) && !NovaRemap_Focusable(list.rows[last + 1].item)) last++;
    var row = list.rows[state.bind_focus], below = list.rows[last];
    var above = list.rows[max(0, state.bind_focus - 1)];
    var top = above.item.kind == "header" ? above.y : row.y;
    if (top < state.bind_scroll) state.bind_scroll = top;
    if (below.y + below.height > state.bind_scroll + list.visible) state.bind_scroll = below.y + below.height - list.visible;
    state.bind_scroll = clamp(state.bind_scroll, 0, max(0, list.total - list.visible));
}

function NovaRemap_DrawBinding(binding, right, middle, alpha = 1) {
    if (binding.__type == undefined) NovaUI_Text(right, middle - 7.5, "-", 0.9, NovaQuiet, 1, alpha);
    else NovaUI_Glyph(binding, right - NovaUI_GlyphWidth(binding, NovaHint_Size()), middle, NovaHint_Size(), alpha);
}

function NovaRemap_DrawRow(item, py, focused, state, alpha) {
    var layout = NovaRemap_Layout(state.device);
    var left = layout.x + 12;
    var middle = py + layout.row_height / 2;
    var text_y = middle - 7.5 * 0.95;
    if (item.kind == "reset") {
        NovaUI_Text(left, text_y, item.label, 0.95, focused ? c_white : NovaQuiet, 0, alpha * (NovaRemap_Custom(state.device) ? 1 : 0.5));
        return;
    }
    if (item.kind == "fixed") {
        NovaUI_Text(left, text_y, item.label, 0.95, NovaQuiet, 0, alpha * 0.55);
        NovaRemap_DrawBinding(NovaRemap_Binding(item.verb, state.device), layout.right, middle, alpha * 0.55);
        return;
    }
    // Changed actions have a colour and a diamond, so nobody has to tell colours apart
    var changed = NovaRemap_Changed(item.verb, state.device);
    var end_x = NovaUI_Text(left, text_y, item.label, 0.95, changed ? NovaGold : (focused ? c_white : NovaQuiet), 0, alpha);
    if (changed) NovaUI_Fill(end_x + 5, middle - 2, 4, 4, NovaGold, alpha, 2);
    if (focused && state.capture) NovaUI_Text(layout.right, text_y, "Press...", 0.95, NovaGold, 1, alpha);
    else NovaRemap_DrawBinding(NovaRemap_Shown(item.verb, state.device), layout.right, middle, alpha);
}

function NovaRemap_Draw(state) {
    var layout = NovaRemap_Layout(state.device);
    var menu = NovaMenu_Layout();
    var list = NovaRemap_Rows(state);
    // The list glides to its place, and its rows fade at both ends
    var passed = current_time - state.bind_time;
    state.bind_time = current_time;
    state.bind_shown = passed > 250 ? state.bind_scroll : lerp(state.bind_shown, state.bind_scroll, 1 - power(0.7, passed * 0.06));
    NovaUI_Panel(layout.x, menu.top, layout.width, 152);
    NovaTap_Bindings(state, list.total - list.visible);
    for (var i = 0; i < array_length(list.rows); i++) {
        var row = list.rows[i];
        var py = layout.top + row.y - state.bind_shown;
        var alpha = clamp(1 - max(layout.top - py, py + row.height - layout.bottom) / 12, 0, 1);
        if (alpha <= 0) continue;
        if (row.item.kind == "header") NovaUI_Text(layout.x + 10, py + 2, row.item.label, 0.8, NovaGold, 0, 0.8 * alpha);
        else {
            NovaRemap_DrawRow(row.item, py, i == state.bind_focus && state.page == "device", state, alpha);
            NovaTap_Binding(state, i, py);
        }
    }
    if (state.bind_scroll > 0) NovaRemap_DrawMore(layout.x + layout.width / 2, menu.top + 3.5, -1);
    if (state.bind_scroll < list.total - list.visible) NovaRemap_DrawMore(layout.x + layout.width / 2, menu.top + 148.5, 1);
    NovaMenu_Cursor(layout.x + 6, layout.top + list.rows[state.bind_focus].y - state.bind_scroll + 0.5, layout.width - 12, layout.row_height - 1, state.page == "device" ? 1 : 0.4);

    var item = list.rows[state.bind_focus].item;
    NovaUI_Panel(layout.x + layout.width + 8, menu.top, menu.width - layout.width - 8, 152);
    NovaPad_Draw(state, item, layout.x + layout.width + 8, menu.top, menu.width - layout.width - 8, 152);
    NovaRemap_DrawHelp(state, item);
}

// The list goes on above or below
function NovaRemap_DrawMore(px, py, direction) {
    draw_set_color(NovaGold);
    draw_set_alpha(0.9 * global.NovaUI.alpha);
    draw_triangle(px - 4, py - direction * 1.6, px + 4, py - direction * 1.6, px, py + direction * 1.6, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

function NovaRemap_DrawHelp(state, item) {
    var noun = NovaRemap_Noun(state.device);
    var custom = NovaRemap_Custom(state.device);
    var name = item.label;
    var text = "Choose a new " + noun + " for this. One already in use swaps with it.";
    if (state.device == Input_Index.Gamepad && NovaPad_Locked()) {
        name = NovaPadHelpName;
        text = NovaPadHelp_Text();
    } else if (state.capture) {
        var seconds = ceil(max(0, input_binding_scan_time_remaining()) / 1000);
        text = "Press the new " + noun + " for " + item.label + "." + (seconds > 0 ? " Time left: " + string(seconds) : "");
    } else if (NovaRemap_HasNotice(state)) text = state.notice;
    else if (item.kind == "reset") text = custom ? "Return every action on this page to its default." : "Every action already uses its default.";
    else if (!NovaHint_CanPress(NovaRemap_Binding(item.verb, state.device))) text = "This controller doesn't have that button. Choose another one.";
    else if (NovaRemap_Changed(item.verb, state.device)) {
        NovaMenu_HelpPanel(name, "Changed. Its default is");
        NovaRemap_DrawBinding(NovaBinding_Here(item.verb, NovaRemap_Default(item.verb, state.device)), 39 + NovaUI_TextWidth("Changed. Its default is", 0.88) + 22, 170 + 18.5 + 6.5);
        return;
    }
    NovaMenu_HelpPanel(name, text);
}

// Players of the original, and of our first versions, have no bindings yet for the verbs that came later, and confirmed with B.
// The library refuses such a profile as a whole, so this comes before it sees one.
function NovaProfile_Update(profile, name) {
    if (!is_struct(profile)) return;
    var pad = name == "gamepad";
    if (pad && variable_struct_exists(profile, "menu_input") && NovaProfile_Is(profile.menu_input, 0, gp_start) && NovaProfile_Is(profile.menu_input, 1, gp_face1))
        profile.menu_input[1].__value = gp_face2;
    var verbs = ["nova_bag_previous", "nova_bag_next", NovaVerb_Confirm, NovaVerb_Back];
    var values = pad ? [gp_shoulderl, gp_shoulderr, gp_face2, gp_face1] : [vk_pageup, vk_pagedown, vk_control, vk_alt];
    for (var i = 0; i < array_length(verbs); i++) {
        if (!variable_struct_exists(profile, verbs[i]))
            variable_struct_set(profile, verbs[i], [{__type: pad ? "gamepad button" : "key", __value: values[i]}, {}]);
    }
}

// Whether a player has put actions on other buttons of the controller. The two lower shoulders are an axis for the game's input library
function NovaProfile_Custom(profile) {
    var items = NovaRemap_Items(Input_Index.Gamepad);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action") continue;
        var bindings = variable_struct_get(profile, items[i].verb);
        if (is_array(bindings) && is_struct(bindings[0]) && bindings[0][$ "__value"] != NovaRemap_Default(items[i].verb, Input_Index.Gamepad).__value) return true;
    }
    return false;
}

// What lies on one of the two buttons goes to the other one
function NovaProfile_Exchange(profile, one, other) {
    var items = NovaRemap_Items(Input_Index.Gamepad);
    for (var i = 0; i < array_length(items); i++) {
        if (items[i].kind != "action") continue;
        var bindings = variable_struct_get(profile, items[i].verb);
        if (NovaProfile_Is(bindings, 0, one)) bindings[0].__value = other;
        else if (NovaProfile_Is(bindings, 0, other)) bindings[0].__value = one;
    }
}

function NovaProfile_Is(bindings, index, button) {
    if (!is_array(bindings) || array_length(bindings) != 2) return false;
    var binding = bindings[index];
    return is_struct(binding) && variable_struct_exists(binding, "__type") && variable_struct_exists(binding, "__value")
        && binding.__type == "gamepad button" && binding.__value == button;
}
