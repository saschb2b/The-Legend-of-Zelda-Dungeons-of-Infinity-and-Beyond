// The buttons that a page has besides the directions, Confirm and Back: one for what is special there, and two that turn its leaves.
// They are those of the actions "item", "nova_bag_previous" and "nova_bag_next". But a player may have put such an action on a button that
// every page needs for something else. Then the first free button stands in for it in all pages, and the hints show that one.
//   NovaPage_Binding(verb)    the button that works, for a hint
//   NovaPage_Pressed(verb)    whether somebody has just pressed it, NovaPage_Down(verb) whether it is held
//   NovaPage_Turned()         how many leaves to go on, less than 0 for back
// What the player has chosen is only read, and nothing of this is saved.

global.NovaPageButtons = {}; // what was found for each device

// After a button has changed
function NovaPage_Forget() { global.NovaPageButtons = {}; }

function NovaPage_Binding(verb) {
    var button = variable_struct_get(NovaPage_Buttons(), verb);
    return button.own ? NovaBinding(verb) : button.binding;
}

function NovaPage_Pressed(verb) {
    if (beyond_party_apart()) return NovaPartyWire_Page(verb, true);
    var button = variable_struct_get(NovaPage_Buttons(), verb);
    return button.own ? input_check_pressed(verb) : NovaPage_Reads(button.binding, true) || NovaTap_Pressed(verb);
}

// More than one after a tap on the name of a leaf that is further away
function NovaPage_Turned() {
    var leap = global.NovaTapLeap;
    global.NovaTapLeap = 1;
    return (NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous")) * leap;
}

function NovaPage_Down(verb) { return beyond_party_apart() ? NovaPartyWire_Page(verb, false) : NovaPage_DownHere(verb); }
function NovaPage_DownHere(verb) {
    var button = variable_struct_get(NovaPage_Buttons(), verb);
    return button.own ? input_check(verb) : NovaPage_Reads(button.binding, false);
}

// The button that opens the inventory closes it too, unless it is Confirm or Back there
function NovaPage_ClosesInventory() { return beyond_party_apart() ? NovaPartyWire_Page("closes", true) : input_check_pressed("inventory") && NovaPage_Buttons().closes; }

// The library knows no action for a button that stands in. `now` is only true in the step in which it goes down
function NovaPage_Reads(binding, now) {
    var value = binding.__value;
    if (value == undefined) return false;
    if (binding.__type == "key") return now ? keyboard_check_pressed(value) : keyboard_check(value);
    for (var pad = 0; pad < gamepad_get_device_count(); pad++) {
        if (gamepad_is_connected(pad) && (now ? gamepad_button_check_pressed(pad, value) : gamepad_button_check(pad, value))) return true;
    }
    return false;
}

function NovaPage_Buttons() {
    var glass = NovaTouch_There();
    var profile = glass || NovaPad_Expected() ? "gamepad" : input_profile_get(); // as in NovaProfile
    var device = glass ? "glass" : string(profile);
    if (!variable_struct_exists(global.NovaPageButtons, device)) variable_struct_set(global.NovaPageButtons, device, NovaPage_Choose(profile, glass));
    return variable_struct_get(global.NovaPageButtons, device);
}

// Everybody's own buttons first, so that none that stands in takes one of them. `glass`: only those on a touch screen can be reached
function NovaPage_Choose(profile, glass) {
    var verbs = ["item", "nova_bag_previous", "nova_bag_next"];
    var taken = NovaPage_Taken(profile);
    var buttons = {closes: !NovaPage_Same("inventory", NovaVerb_Confirm, profile) && !NovaPage_Same("inventory", NovaVerb_Back, profile)};
    for (var i = 0; i < 3; i++) {
        var first = input_binding_get(verbs[i], 0, 0, profile), second = input_binding_get(verbs[i], 0, 1, profile);
        var frees = NovaPage_IsFree(first, taken, glass), two = second.__type != undefined;
        if (!frees && !(two && NovaPage_IsFree(second, taken, glass))) continue;
        // The library asks for both of two keys
        variable_struct_set(buttons, verbs[i], {binding: frees ? first : second, own: frees && (!two || NovaPage_IsFree(second, taken, glass))});
        array_push(taken, NovaRemap_Key(first), NovaRemap_Key(second));
    }
    for (var i = 0; i < 3; i++) {
        if (variable_struct_exists(buttons, verbs[i])) continue;
        var others = NovaPage_Others(verbs[i], profile);
        var next = 0;
        while (next < array_length(others) - 1 && !NovaPage_IsFree(others[next], taken, glass)) next++;
        variable_struct_set(buttons, verbs[i], {binding: others[next], own: false});
        array_push(taken, NovaRemap_Key(others[next]));
    }
    return buttons;
}

function NovaPage_Same(verb, other, profile) {
    for (var i = 0; i < 4; i++) {
        var key = NovaRemap_Key(input_binding_get(verb, 0, i div 2, profile));
        if (key != "none" && key == NovaRemap_Key(input_binding_get(other, 0, i mod 2, profile))) return true;
    }
    return false;
}

// What every page needs for something else
function NovaPage_Taken(profile) {
    var verbs = ["menu_input", NovaVerb_Confirm, NovaVerb_Back, "menu_access", "inventory", "up", "down", "left", "right"];
    var taken = [NovaRemap_Key(undefined)];
    for (var i = 0; i < array_length(verbs); i++) {
        for (var alternate = 0; alternate < 2; alternate++) array_push(taken, NovaRemap_Key(input_binding_get(verbs[i], 0, alternate, profile)));
    }
    return taken;
}

function NovaPage_IsFree(binding, taken, glass) { return !array_contains(taken, NovaRemap_Key(binding)) && (!glass || NovaTouch_Of(binding) >= 0); }

// What may stand in, the first button of the action itself before all others. There are more of them than a page and the directions can
// take away, and every gamepad and every touch screen has them
function NovaPage_Others(verb, profile) {
    var pad = profile == "gamepad";
    var others = [NovaRemap_Default(verb, pad ? Input_Index.Gamepad : Input_Index.Keyboard)];
    if (pad) array_push(others, input_binding_gamepad_button(gp_face3), input_binding_gamepad_button(gp_face4), input_binding_gamepad_button(gp_shoulderl), input_binding_gamepad_button(gp_shoulderr));
    else for (var i = 1; i <= 9; i++) array_push(others, input_binding_key(ord(string_char_at("ZXCVBNMFG", i))));
    return others;
}
