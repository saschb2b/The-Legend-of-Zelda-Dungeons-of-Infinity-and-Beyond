// "call NovaMenuKeys_Check PART OF AFRESH": every action on every key that can be chosen, one after the other, so that all kinds of exchanges happen. After each of them every
// action has a key, no two share one that must not, and what the player has chosen is still there when the player is loaded again. Several programs can each
// do a part of the actions at the same time. With AFRESH 1 each action begins with the first keys, otherwise with what the ones before have left.

function NovaMenuKeys_Check(part = 0, of = 1, afresh = 0) {
    global.NovaChecks = {count: 0, wrong: 0};
    var device = Input_Index.Keyboard, before = NovaMenuKeys_CheckAll();
    var items = NovaRemap_Items(device), choices = NovaRemap_Choices(device), verbs = [];
    for (var i = 0; i < array_length(items); i++) if (NovaRemap_HasKeys(items[i])) array_push(verbs, items[i]);
    NovaUI_CheckThat("actions that can be changed", array_length(verbs), 16);
    var refused = 0;
    for (var i = part; i < array_length(verbs); i += of) {
        if (afresh) NovaMenuKeys_CheckReset(before);
        for (var j = 0; j < array_length(choices); j++) {
            var value = is_string(choices[j]) ? ord(choices[j]) : choices[j];
            for (var k = 0; k < 2; k++) {
                var what = verbs[i].label + " on " + string(value) + ", " + string(k), old = NovaMenuKeys_CheckAll();
                var moved = NovaRemap_Swap_Try(verbs[i].verb, input_binding_key(value), k);
                var wrong = global.NovaChecks.wrong;
                NovaMenuKeys_CheckState(verbs, what);
                if (global.NovaChecks.wrong > wrong) show_debug_message("[check] from " + old + " to " + NovaMenuKeys_CheckAll());
                if (moved == undefined) {
                    refused++;
                    NovaUI_CheckThat("nothing changes if it is refused, " + what, NovaMenuKeys_CheckAll(), old);
                    NovaUI_CheckThat("it says why, " + what, NovaRemap_Only(input_binding_key(value), device, verbs[i].verb) != "", true);
                } else NovaUI_CheckThat("it has the key, " + what, NovaRemap_Key(NovaRemap_Binding(verbs[i].verb, device, k)), NovaRemap_Key(input_binding_key(value)));
            }
        }
        var now = NovaMenuKeys_CheckAll();
        User_SaveControls();
        NovaMenu_SelectPlayer(global.UserIndex);
        NovaUI_CheckThat("loaded again after " + verbs[i].label, NovaMenuKeys_CheckAll(), now);
    }
    for (var i = 0; i < array_length(verbs); i++) {
        NovaRemap_Restore(verbs[i], device);
        NovaMenuKeys_CheckState(verbs, "restored " + verbs[i].label);
    }
    NovaMenuKeys_CheckReset(before);
    show_debug_message("[check] menu keys: " + string(global.NovaChecks.count) + " checks, " + string(global.NovaChecks.wrong) + " wrong, " + string(refused) + " refused");
}

// NovaRemap_Assign without writing the file of the players each time
function NovaRemap_Swap_Try(verb, binding, index) {
    var before = NovaMenuKeys_Before(), moved = NovaRemap_Swap(verb, binding, Input_Index.Keyboard, index);
    NovaMenuKeys_Note(before);
    NovaKeys_SettleNow();
    NovaMenuKeys_Put();
    return moved;
}

function NovaMenuKeys_CheckReset(before) {
    NovaRemap_Reset(Input_Index.Keyboard);
    NovaUI_CheckThat("the first keys again", NovaMenuKeys_CheckAll(), before);
}

function NovaMenuKeys_CheckAll() {
    var verbs = ["up", "down", "left", "right", "sword", "item", "strafe", "action", "map", "hud", "inventory", "nova_bag_previous", "nova_bag_next", NovaVerb_Confirm, NovaVerb_Back, "menu_access", "menu_input"], said = "";
    for (var i = 0; i < array_length(verbs); i++) said += verbs[i] + "=" + NovaMenuKeys_CheckKey(verbs[i], 0) + "," + NovaMenuKeys_CheckKey(verbs[i], 1) + " ";
    return said;
}

function NovaMenuKeys_CheckKey(verb, index) { return NovaRemap_Key(input_binding_get(verb, 0, index, "keyboard")); }

function NovaMenuKeys_CheckState(items, after) {
    for (var i = 0; i < array_length(items); i++) {
        var one = items[i].verb, keys = [NovaMenuKeys_CheckKey(one, 0), NovaMenuKeys_CheckKey(one, 1)];
        NovaUI_CheckThat(items[i].label + " has a key after " + after, keys[0] != "none" || keys[1] != "none", true);
        for (var j = i + 1; j < array_length(items); j++) {
            var other = items[j].verb;
            // ESC opens Pause and closes a page, also for whoever has no other key left that goes back
            if (one == NovaVerb_Back && other == "menu_access" && NovaMenuKeys_Has(one, vk_escape)) continue;
            if (NovaMenuKeys_Clash(one, other)) NovaUI_CheckThat(items[i].label + " shares a key with " + items[j].label + " after " + after, NovaPage_Same(one, other, "keyboard"), false);
        }
    }
    if (NovaMenuKeys_Own(NovaVerb_Back)) NovaUI_CheckThat("ENTER or CTRL confirm and go back after " + after, NovaPage_Same("menu_input", NovaVerb_Back, "keyboard"), false);
    static ways = ["up", "down", "left", "right"];
    for (var i = 0; i < 4; i++) NovaUI_CheckThat("ENTER or CTRL walk and confirm after " + after, NovaPage_Same("menu_input", ways[i], "keyboard"), false);
    NovaUI_CheckThat("something confirms after " + after, NovaMenuKeys_CheckKey("menu_input", 0) != "none", true);
}
