// Changing buttons and keys, one at a time. An action has one button of a controller, and up to two keys, which are chosen with left and right.
// Confirm, Back and Pause cannot be changed on a controller. On a keyboard they can (NovaMenuKeys.gml), and nobody can lock themselves out: no action is ever
// left without a key.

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
    var groups = device == Input_Index.Keyboard ? [[Say("options.verbs.groups.movement"), [["up", Say("options.verbs.up")], ["down", Say("options.verbs.down")], ["left", Say("options.verbs.left")], ["right", Say("options.verbs.right")]]]] : [];
    array_push(groups,
        [Say("options.verbs.groups.combat"), [["sword", Say("options.verbs.sword")], ["item", Say("options.verbs.item")], ["strafe", Say("options.verbs.strafe")]]],
        [Say("options.verbs.groups.world"), [["action", Say("options.verbs.action")], ["map", Say("options.verbs.map")], ["hud", Say("options.verbs.hud")]]],
        [Say("options.verbs.groups.menus"), [["inventory", Say("options.verbs.inventory")], ["nova_bag_previous", Say("options.verbs.previous_bag")], ["nova_bag_next", Say("options.verbs.next_bag")]]]);
    var items = [];
    for (var g = 0; g < array_length(groups); g++) {
        array_push(items, {kind: "header", label: groups[g][0]});
        var actions = groups[g][1];
        for (var a = 0; a < array_length(actions); a++) array_push(items, {kind: "action", verb: actions[a][0], label: actions[a][1], device: device});
    }
    if (device == Input_Index.Keyboard) {
        array_push(items, {kind: "menu", verb: NovaVerb_Confirm, label: Say("options.verbs.fixed.confirm"), device: device}, {kind: "menu", verb: NovaVerb_Back, label: Say("options.verbs.fixed.back"), device: device},
            {kind: "menu", verb: "menu_access", label: Say("options.verbs.fixed.pause"), device: device});
    }
    array_push(items, {kind: "reset", label: Say("options.remap.restore_all")});
    if (device == Input_Index.Keyboard) return items;
    array_push(items, {kind: "header", label: Say("options.verbs.fixed")});
    array_push(items, {kind: "fixed", verb: NovaVerb_Confirm, label: Say("options.verbs.fixed.confirm")}, {kind: "fixed", verb: NovaVerb_Back, label: Say("options.verbs.fixed.back")}, {kind: "fixed", verb: "menu_access", label: Say("options.verbs.fixed.pause")});
    return items;
}

function NovaRemap_Items(device) { return global.NovaRemapLists[device]; }
function NovaRemap_HasKeys(item) { return item.kind == "action" || item.kind == "menu"; } // which the player can change
function NovaRemap_Focusable(item) { return item.kind == "reset" || (NovaRemap_HasKeys(item) && !NovaRemap_Missing(item)); }

// While one plays on the glass of a touch screen, an action has no row if its button is not there: nobody could press it. If the player has put it on
// one that is there, or has taken it away from one, it has
function NovaRemap_Missing(item) {
    if (item.kind != "action" || item.device != Input_Index.Gamepad || !NovaTouch_There()) return false;
    return NovaTouch_Of(NovaRemap_Binding(item.verb, item.device)) < 0 && NovaTouch_Of(NovaRemap_Default(item.verb, item.device)) < 0;
}

function NovaRemap_Profile(device) { return device == Input_Index.Gamepad ? "gamepad" : "keyboard"; }
function NovaRemap_Count(device) { return device == Input_Index.Gamepad ? 1 : 2; }

// Which of its two keys is chosen, 0 or 1
function NovaRemap_Index(state) { return state.device == Input_Index.Gamepad ? 0 : state.bind_key; }

function NovaRemap_Default(verb, device, index = 0) {
    if (global.NovaRemapDefaults == undefined) global.NovaRemapDefaults = __input_config_verbs();
    var value = variable_struct_get(device == Input_Index.Gamepad ? global.NovaRemapDefaults.gamepad : global.NovaRemapDefaults.keyboard, verb);
    if (is_array(value)) return value[index];
    return index == 0 ? value : input_binding_empty();
}

function NovaRemap_Binding(verb, device, index = 0) {
    return NovaBinding_Here(verb, input_binding_get(verb, 0, index, NovaRemap_Profile(device)));
}

// Nothing where the controller doesn't have that button
function NovaRemap_Shown(verb, device, index = 0) {
    var binding = NovaRemap_Binding(verb, device, index);
    return NovaHint_CanPress(binding) ? binding : input_binding_empty();
}

// Which action uses a button or a key, and as which of its two: {item, index}. With `kind` "menu" it is one of Confirm, Back and Pause
function NovaRemap_Find(binding, device, kind = "action") {
    var items = NovaRemap_Items(device);
    for (var i = 0; i < array_length(items); i++) {
        for (var j = 0; j < NovaRemap_Count(device) && items[i].kind == kind; j++) {
            if (NovaRemap_Key(NovaRemap_Binding(items[i].verb, device, j)) == NovaRemap_Key(binding)) return {item: items[i], index: j};
        }
    }
    return undefined;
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
    var value = binding.__type == "key" ? NovaKey_One(binding.__value) : binding.__value;
    var axis = variable_struct_exists(binding, "__axis_negative") && binding.__type == "gamepad axis" ? string(binding.__axis_negative) : "";
    return string(binding.__type) + ":" + string(value) + ":" + axis;
}

function NovaRemap_Changed(verb, device) {
    if (device == Input_Index.Keyboard && NovaMenuKeys_Is(verb)) return NovaMenuKeys_Own(verb); // K and J may only have given way
    for (var i = 0; i < NovaRemap_Count(device); i++) {
        if (NovaRemap_Key(input_binding_get(verb, 0, i, NovaRemap_Profile(device))) != NovaRemap_Key(NovaRemap_Default(verb, device, i))) return true;
    }
    return false;
}

// The same for the one that is chosen
function NovaRemap_ChangedHere(verb, state) {
    if (!NovaRemap_Changed(verb, state.device)) return false;
    var index = NovaRemap_Index(state);
    return NovaRemap_Key(input_binding_get(verb, 0, index, NovaRemap_Profile(state.device))) != NovaRemap_Key(NovaRemap_Default(verb, state.device, index));
}

// Whether the player has chosen this key of an action
function NovaRemap_Own(verb, index) {
    var binding = input_binding_get(verb, 0, index, "keyboard");
    return binding.__type != undefined && NovaRemap_Key(binding) != NovaRemap_Key(NovaRemap_Default(verb, Input_Index.Keyboard, index));
}

// Does the player use buttons of their own on this device?
function NovaRemap_Custom(device) {
    var items = NovaRemap_Items(device);
    for (var i = 0; i < array_length(items); i++) if (NovaRemap_HasKeys(items[i]) && NovaRemap_Changed(items[i].verb, device)) return true;
    return false;
}

function NovaRemap_Assign(verb, binding, device, index = 0) {
    var before = NovaMenuKeys_Before(), moved = NovaRemap_Swap(verb, binding, device, index);
    if (device == Input_Index.Keyboard) {
        NovaMenuKeys_Note(before);
        NovaKeys_SettleNow();
        NovaMenuKeys_Put();
        NovaPage_Forget();
    }
    User_SaveControls();
    return moved;
}

// A button that another action already uses swaps the two. Answers what is said about it, or undefined if nothing was changed, because the other action
// would be left without one
function NovaRemap_Swap(verb, binding, device, index = 0) {
    var profile = NovaRemap_Profile(device);
    var previous = NovaRemap_Binding(verb, device, index), empty = previous.__type == undefined;
    if (NovaRemap_Key(previous) == NovaRemap_Key(binding)) return "";
    var moved = "", kind = device == Input_Index.Keyboard && NovaMenuKeys_Is(verb) ? "menu" : "action";
    var user = binding.__type == undefined ? undefined : NovaRemap_Find(binding, device, kind), others = device == Input_Index.Keyboard ? NovaMenuKeys_Others(verb, binding) : [];
    for (var i = 0; i < array_length(others); i++) if (!NovaMenuKeys_CanSpare(others[i])) return undefined;
    if (user != undefined) {
        if (user.item.verb != verb) {
            if (empty && (NovaRemap_Count(device) == 1 || NovaRemap_Binding(user.item.verb, device, 1 - user.index).__type == undefined)) return undefined;
            var other = user.item.label;
            if (empty) moved = Say("options.remap.keeps", {action: other});
            else moved = device == Input_Index.Gamepad ? Say("options.remap.took_button", {action: other}) : Say("options.remap.took_key", {action: other});
        }
        input_binding_set(user.item.verb, empty ? input_binding_empty() : previous, 0, user.index, profile);
    }
    for (var i = 0; i < array_length(others); i++) {
        NovaMenuKeys_Take(others[i]);
        if (moved == "") moved = Say("options.remap.keeps", {action: others[i].item.label});
    }
    input_binding_set(verb, binding, 0, index, profile);
    // A button that only stands in for the first one of Status counts as that one, so it lies there again on a controller that has it
    var first = NovaRemap_Default("hud", device);
    if (NovaRemap_Key(NovaRemap_Binding("hud", device)) == NovaRemap_Key(NovaBinding_Here("hud", first))) input_binding_set("hud", first, 0, 0, profile);
    NovaPage_Forget();
    return moved;
}

// The first buttons of one action, as far as that leaves no other one without any. Answers what is said about it
function NovaRemap_Restore(item, device) {
    var said = Say("options.remap.restored", {action: item.label});
    if (item.kind == "menu") {
        NovaMenuKeys_Restore(item.verb);
        NovaKeys_SettleNow();
        NovaMenuKeys_Put();
        NovaPage_Forget();
        User_SaveControls();
        return said;
    }
    for (var i = 0; i < NovaRemap_Count(device); i++) {
        var first = NovaRemap_Default(item.verb, device, i);
        said = NovaWords_Then(said, NovaRemap_Assign(item.verb, first, device, i) ?? NovaRemap_Only(first, device, item.verb));
    }
    return said;
}

// Why `verb` cannot have it
function NovaRemap_Only(binding, device, verb) {
    var is_key = device == Input_Index.Keyboard, user = NovaRemap_Find(binding, device, is_key && NovaMenuKeys_Is(verb) ? "menu" : "action"), others = is_key ? NovaMenuKeys_Others(verb, binding) : [];
    for (var i = 0; i < array_length(others); i++) if (!NovaMenuKeys_CanSpare(others[i])) user = others[i];
    var button = NovaKeyLabel(binding), action = user.item.label;
    return device == Input_Index.Gamepad ? Say("options.remap.only_button", {button: button, action: action}) : Say("options.remap.only_key", {button: button, action: action});
}

function NovaRemap_Reset(device) {
    input_profile_reset_bindings(NovaRemap_Profile(device));
    if (device == Input_Index.Keyboard) {
        NovaMenuKeys_Forget();
        NovaKeys_GiveWay();
        NovaMenuKeys_Put();
    }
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
    return [vk_left, vk_right, vk_up, vk_down, vk_control, vk_alt, vk_shift, vk_space, vk_tab, vk_enter, vk_home, vk_end, vk_pageup, vk_pagedown, vk_insert, vk_delete,
        188, 190, 191, 220, 222, 189, 187, 186, 192, 219, 221, 226, // , . / \ ' - = ; ` [ ] and the one beside the left shift in Europe
        vk_backspace, 20, 93, // caps lock and the one for menus
        230, 231, 232, 233, 234, // SYM, FN and others of a phone with real keys (GameActivity.carrierOf)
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
    var moved = NovaRemap_Assign(item.verb, binding, state.device, NovaRemap_Index(state));
    NovaRemap_End(state);
    state.chosen = true;
    NovaRemap_Notice(state, moved == undefined ? NovaRemap_Only(binding, state.device, item.verb) : NovaWords_Then(Say("options.remap.changed", {action: item.label}), moved));
    audio_play_sound(moved == undefined ? Sound_Error : Sound_TextDone, 1, false);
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
    NovaRemap_Notice(state, code == NovaScanEnd.TimedOut ? Say("options.remap.nothing_pressed", {action: item.label}) : Say("options.remap.stopped", {action: item.label}));
}

function NovaRemap_Cancel(state) {
    NovaRemap_End(state);
    NovaRemap_Notice(state, Say("options.remap.cancelled"));
    audio_play_sound(Sound_Throw, 1, false);
}

// The library hears nothing but the buttons it scans for, so this asks the devices themselves
function NovaRemap_CancelPressed() {
    // On a keyboard only ESC does, because the player may have put Pause on the very key that he wants to use now
    return keyboard_check_pressed(vk_escape) || (global.NovaRemapState.device == Input_Index.Gamepad && input_check_pressed("menu_access")) || NovaPad_Pressed(gp_select);
}

function NovaRemap_Move(state, delta) {
    var items = NovaRemap_Items(state.device);
    var count = array_length(items);
    do {
        state.bind_focus = (state.bind_focus + delta + count) mod count;
    } until (NovaRemap_Focusable(items[state.bind_focus]));
}

// Answers true when the player leaves the page
function NovaRemap_Step(state, close, confirm, way, reset) {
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
    if (way.y != 0 || way.x != 0 || reset || confirm) NovaList_Return(state.bind_list);
    if (way.y != 0) {
        NovaRemap_Move(state, way.y);
        state.notice = "";
        audio_play_sound(Sound_Text, 1, false);
    } else if (way.x != 0 && NovaRemap_HasKeys(item) && NovaRemap_Count(state.device) > 1) {
        state.bind_key = 1 - state.bind_key;
        state.notice = "";
        audio_play_sound(Sound_Text, 1, false);
    } else if (reset && NovaRemap_HasKeys(item) && NovaRemap_Changed(item.verb, state.device)) {
        NovaRemap_Notice(state, NovaRemap_Restore(item, state.device));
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

// On the glass of a phone what can be chosen is as high as a finger. There and in a high window the list gets all of the height, as in the other options
// (NovaOptions_Layout)
function NovaRemap_Layout(device) {
    var fixed_height = 18, tall = NovaTouch_There() || global.NovaUI.more > 0, bottom = tall ? NovaMenu_Bottom() : 164;
    if (device == Input_Index.Keyboard) {
        // A key is 16 pixels of its letters high (NovaUI_DrawKey). At 640 x 480 that is more than a row, and one key would lie on the next
        var letters = max(1, round(16 * NovaHint_Pixels() / 21));
        fixed_height = max(fixed_height, 16 * letters / NovaHint_Unit() + 1);
    }
    return {x: 25, width: 166, right: 181, list_h: bottom - 12, header_height: 15, fixed_height: fixed_height, row_height: max(fixed_height, NovaMenu_Finger()),
        picture_x: 199, picture_w: 176, picture_h: tall ? bottom - 72 : 152, tall: tall, help_y: tall ? bottom - 54 : 170, help_h: tall ? 54 : 48};
}

function NovaRemap_Rows(state) {
    var layout = NovaRemap_Layout(state.device);
    var items = NovaRemap_Items(state.device);
    var rows = [];
    var cursor = 0;
    for (var i = 0; i < array_length(items); i++) {
        var height = items[i].kind == "header" ? layout.header_height : (items[i].kind == "fixed" ? layout.fixed_height : (NovaRemap_Missing(items[i]) ? 0 : layout.row_height));
        array_push(rows, {item: items[i], y: cursor, height: height});
        cursor += height;
    }
    return {rows: rows, total: cursor};
}

// What has to be seen with the chosen action: the heading above it, and what follows and cannot be chosen
function NovaRemap_Beside(rows, chosen) {
    var beside = {above: 0, below: 0};
    if (chosen > 0 && rows[chosen - 1].item.kind == "header") beside.above = rows[chosen - 1].height;
    for (var i = chosen + 1; i < array_length(rows) && !NovaRemap_Focusable(rows[i].item); i++) beside.below += rows[i].height;
    return beside;
}

// A button at the right end of a row, or a key in the middle of its place there. The longest names of keys take smaller letters
function NovaRemap_DrawBinding(binding, x, middle, alpha = 1, align = 1, width = 1000) {
    if (binding.__type == undefined) {
        NovaUI_Text(x, middle - 7.5, "-", 0.9, NovaQuiet, align, alpha);
        return;
    }
    var size = NovaHint_Size(), step = 16 / global.NovaUI.pixels;
    while (size > step && NovaUI_GlyphWidth(binding, size) > width) size -= step;
    NovaUI_Glyph(binding, x - NovaUI_GlyphWidth(binding, size) * align, middle, size, alpha);
}

// Where the keys of an action stand: [middle, width]
function NovaRemap_KeyPlace(index) { return [index == 0 ? 121 : 163, 41]; }

function NovaRemap_DrawKeys(item, middle, state, alpha, waits) {
    for (var i = 0; i < 2; i++) {
        var place = NovaRemap_KeyPlace(i), key = item.kind == "fixed" ? NovaRemap_Fixed(item.verb, i) : NovaRemap_Binding(item.verb, state.device, i);
        if (waits && i == state.bind_key) {
            // The other key stays visible while we wait. Leave the corners of the cursor clear.
            var prompt = Say("options.remap.press"), size = NovaUI_Fitting(prompt, place[1] - 4, 0.95);
            NovaUI_Text(place[0], middle - 7.5 * size, prompt, size, NovaGold, 0.5, alpha);
        } else if (NovaRemap_HasKeys(item) || key.__type != undefined) NovaRemap_DrawBinding(key, place[0], middle, alpha, 0.5, place[1]);
    }
}

// Three keys confirm and three go back. The page shows the one beside the walking hand and the one that all signs name
function NovaRemap_Fixed(verb, index) {
    var key = NovaRemap_Binding(verb, Input_Index.Keyboard), named = input_binding_key(verb == NovaVerb_Confirm ? vk_enter : vk_escape);
    if (index == 0) return key.__type == undefined ? named : key;
    return key.__type == undefined || verb == "menu_access" ? input_binding_empty() : named;
}

function NovaRemap_DrawRow(row, py, focused, state, alpha) {
    var layout = NovaRemap_Layout(state.device);
    var item = row.item;
    var left = layout.x + 12;
    var middle = py + row.height / 2;
    var text_y = middle - 7.5 * 0.95;
    // Up to its keys, or to its button
    var letters = NovaUI_Fitting(item.label, (state.device == Input_Index.Keyboard ? NovaRemap_KeyPlace(0)[0] - 23 : layout.right - 32) - left, 0.95);
    if (item.kind == "reset") {
        NovaUI_Text(left, text_y, item.label, 0.95, focused ? c_white : NovaQuiet, 0, alpha * (NovaRemap_Custom(state.device) ? 1 : 0.5));
        return;
    }
    if (item.kind == "fixed") {
        NovaUI_Text(left, text_y, item.label, letters, NovaQuiet, 0, alpha * 0.55);
        if (state.device == Input_Index.Keyboard) NovaRemap_DrawKeys(item, middle, state, alpha * 0.55, false);
        else NovaRemap_DrawBinding(NovaRemap_Binding(item.verb, state.device), layout.right, middle, alpha * 0.55);
        return;
    }
    // Changed actions have a colour and a diamond, so nobody has to tell colours apart
    var changed = NovaRemap_Changed(item.verb, state.device);
    var end_x = NovaUI_Text(left, text_y, item.label, letters, changed ? NovaGold : (focused ? c_white : NovaQuiet), 0, alpha);
    if (changed) NovaUI_Fill(end_x + 5, middle - 2, 4, 4, NovaGold, alpha, 2);
    if (state.device == Input_Index.Keyboard) NovaRemap_DrawKeys(item, middle, state, alpha, focused && state.capture);
    else if (focused && state.capture) NovaUI_Text(layout.right, text_y, Say("options.remap.press"), 0.95, NovaGold, 1, alpha);
    else NovaRemap_DrawBinding(NovaRemap_Shown(item.verb, state.device), layout.right, middle, alpha);
}

function NovaRemap_Draw(state) {
    var layout = NovaRemap_Layout(state.device), top = NovaMenu_Layout().top, list = state.bind_list;
    var found = NovaRemap_Rows(state), rows = found.rows;
    if (!state.capture && !NovaRemap_Focusable(rows[state.bind_focus].item)) NovaRemap_Move(state, 1); // the glass has come, and the row has gone
    var chosen = rows[state.bind_focus], beside = NovaRemap_Beside(rows, state.bind_focus);
    NovaUI_Panel(layout.x, top, layout.width, layout.list_h);
    NovaList_Move(list, layout.x, top + 6, layout.width, layout.list_h - 12, found.total, chosen.y, chosen.height, beside.above, beside.below);
    for (var i = 0; i < array_length(rows); i++) {
        var row = rows[i];
        var py = list.y + row.y - list.shown;
        var alpha = NovaList_Seen(list, py, row.height);
        if (alpha <= 0 || row.height == 0) continue;
        if (row.item.kind == "header") NovaUI_Text(layout.x + 10, py + 2, row.item.label, 0.8, NovaGold, 0, 0.8 * alpha);
        else {
            NovaRemap_DrawRow(row, py, i == state.bind_focus && state.page == "device", state, alpha);
            if (list.hears) NovaTap_Binding(state, i, py, row.height);
        }
    }
    chosen = rows[state.bind_focus];
    var light = {x: layout.x + 6, width: layout.width - 12}; // around the row, or around one of its keys
    if (state.device == Input_Index.Keyboard && NovaRemap_HasKeys(chosen.item)) {
        var place = NovaRemap_KeyPlace(state.bind_key);
        light = {x: place[0] - place[1] / 2 - 1, width: place[1] + 2};
    }
    NovaList_DrawMore(list, layout.x + layout.width / 2, 2.5);
    NovaList_Cursor(list, light.x, chosen.y + 0.5, light.width, chosen.height - 1, state.page == "device" ? 1 : 0.4);
    NovaUI_Panel(layout.picture_x, top, layout.picture_w, layout.picture_h);
    NovaPad_Draw(state, chosen.item, layout.picture_x, top, layout.picture_w, layout.picture_h);
    NovaRemap_DrawHelp(state, chosen.item, layout);
}

// The list goes on above or below
function NovaRemap_DrawMore(px, py, direction) {
    var size = NovaMenu_Finger() > 26 ? 1.5 : 1; // larger on a phone
    draw_set_color(NovaGold);
    draw_set_alpha(0.9 * global.NovaUI.alpha);
    draw_triangle(px - 4 * size, py - direction * 1.6 * size, px + 4 * size, py - direction * 1.6 * size, px, py + direction * 1.6 * size, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

function NovaRemap_DrawHelp(state, item, layout) {
    var is_pad = state.device == Input_Index.Gamepad;
    var custom = NovaRemap_Custom(state.device);
    var name = item.label;
    var text = is_pad ? Say("options.remap.choose_button") : Say("options.remap.choose_key"), usual = undefined;
    if (is_pad && NovaPad_Locked()) {
        name = NovaPadHelpName;
        text = NovaPadHelp_Text();
    } else if (state.capture) {
        var seconds = ceil(max(0, input_binding_scan_time_remaining()) / 1000);
        text = is_pad ? Say("options.remap.press_button", {action: item.label}) : Say("options.remap.press_key", {action: item.label});
        if (seconds > 0) text = NovaWords_Then(text, Say("options.remap.time_left", {seconds: seconds}));
    } else if (NovaRemap_HasNotice(state)) text = state.notice;
    else if (item.kind == "reset") text = custom ? Say("options.remap.reset") : Say("options.remap.all_default");
    else if (state.device == Input_Index.Keyboard && NovaRemap_Binding(item.verb, state.device, state.bind_key).__type == undefined) text = Say("options.remap.second_key");
    else if (!NovaHint_CanPress(NovaRemap_Binding(item.verb, state.device))) text = NovaTouch_There() ? Say("options.remap.not_on_glass") : Say("options.remap.not_on_pad");
    else if (NovaRemap_ChangedHere(item.verb, state)) {
        text = Say("options.remap.default_is");
        usual = NovaBinding_Here(item.verb, NovaRemap_Default(item.verb, state.device, NovaRemap_Index(state)));
    }
    if (layout.tall) NovaMenu_HelpBeside(name, text, layout.picture_x, layout.help_y, layout.picture_w, layout.help_h);
    else NovaMenu_HelpPanel(name, text);
    if (usual != undefined) NovaRemap_DrawBinding(usual, (layout.tall ? layout.picture_x + 10 : 39) + NovaUI_TextWidth(text, layout.tall ? 0.85 : 0.88) + 22, layout.help_y + 25);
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
    if (!pad) NovaKeys_Update(profile);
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
