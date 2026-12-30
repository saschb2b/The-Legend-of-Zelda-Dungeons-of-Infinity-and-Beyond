// Confirm, Back and Pause on keys of the player's own choice (Options > Controls > Keyboard).
//
// As long as nobody has changed them they are as always: K and J give way when a page needs them, and all signs name ENTER and ESC. A choice belongs to the
// player like all other keys. It is kept beside the profile of the input library, because that one also changes when a key gives way.
//
// Nobody can lock themselves out: none of them is ever left without a key, and ESC, which is also what a phone sends for "back", always closes a page.
// The game itself uses K and J, too, for other things than a page does. So these three may share a key with an action, but not with one that a page needs.

function NovaMenuKeys_Verbs() {
    static verbs = [NovaVerb_Confirm, NovaVerb_Back, "menu_access"];
    return verbs;
}

function NovaMenuKeys_Is(verb) { return array_contains(NovaMenuKeys_Verbs(), verb); }

// What this player has chosen: for each of the three that he has changed the numbers of its two keys, -1 for none
function NovaMenuKeys_Chosen() {
    if (!variable_global_exists("Users")) return {}; // the title comes before the players
    var user = global.Users[global.UserIndex];
    if (!is_struct(user[$ "MenuKeys"])) variable_struct_set(user, "MenuKeys", {});
    return user.MenuKeys;
}

function NovaMenuKeys_Own(verb) { return is_array(NovaMenuKeys_Chosen()[$ verb]); }

// Whether one of its two keys is this one
function NovaMenuKeys_Has(verb, key) {
    var wanted = NovaRemap_Key(input_binding_key(key));
    for (var i = 0; i < 2; i++) if (NovaRemap_Key(input_binding_get(verb, 0, i, "keyboard")) == wanted) return true;
    return false;
}

// Whether the player walks with it, and so goes through every page with it
function NovaMenuKeys_Walks(key) {
    static ways = ["up", "down", "left", "right"];
    for (var i = 0; i < 4; i++) if (NovaMenuKeys_Has(ways[i], key)) return true;
    return false;
}

// ENTER and CTRL confirm on every page beside the key for that, unless the player walks, goes back or pauses with them
function NovaMenuKeys_Leaves(key) {
    return NovaMenuKeys_Walks(key) || (NovaMenuKeys_Own(NovaVerb_Back) && NovaMenuKeys_Has(NovaVerb_Back, key)) || (NovaMenuKeys_Own("menu_access") && NovaMenuKeys_Has("menu_access", key));
}

// ---- One key means one thing

// Whether both cannot lie on the same key. Pause is asked for everywhere, the other two only on pages, and there the directions count
function NovaMenuKeys_Clash(one, other) {
    var is_menu = NovaMenuKeys_Is(one), other_menu = NovaMenuKeys_Is(other);
    if (is_menu == other_menu) return true;
    if (one == "menu_access" || other == "menu_access") return true;
    return array_contains(["up", "down", "left", "right"], is_menu ? other : one);
}

// Who of the other kind, a page or the game, has to give this key away: [{item, index}, ...]. K and J give way by themselves as long as they are not chosen
function NovaMenuKeys_Others(verb, binding) {
    var items = NovaRemap_Items(Input_Index.Keyboard), wanted = NovaRemap_Key(binding), others = [];
    if (wanted == "none") return others;
    for (var i = 0; i < array_length(items); i++) {
        var item = items[i];
        if (!NovaRemap_HasKeys(item) || NovaMenuKeys_Is(item.verb) == NovaMenuKeys_Is(verb) || !NovaMenuKeys_Clash(verb, item.verb)) continue;
        if (item.kind == "menu" && !NovaMenuKeys_Own(item.verb)) continue;
        for (var j = 0; j < 2; j++) if (NovaRemap_Key(NovaRemap_Binding(item.verb, Input_Index.Keyboard, j)) == wanted) array_push(others, {item: item, index: j});
    }
    return others;
}

// Pause has ESC then, which no other action can have
function NovaMenuKeys_CanSpare(other) {
    return other.item.verb == "menu_access" || NovaRemap_Binding(other.item.verb, Input_Index.Keyboard, 1 - other.index).__type != undefined;
}

function NovaMenuKeys_Take(other) {
    var verb = other.item.verb, alone = NovaRemap_Binding(verb, Input_Index.Keyboard, 1 - other.index).__type == undefined;
    input_binding_set(verb, verb == "menu_access" && alone ? input_binding_key(vk_escape) : input_binding_empty(), 0, other.index, "keyboard");
}

// ---- What is kept

function NovaMenuKeys_Now(verb) {
    var keys = [-1, -1];
    for (var i = 0; i < 2; i++) {
        var binding = input_binding_get(verb, 0, i, "keyboard");
        if (binding.__type == "key") keys[i] = binding.__value;
    }
    return keys;
}

// Before a key is changed, and after it: what is different then has been chosen
function NovaMenuKeys_Before() {
    var verbs = NovaMenuKeys_Verbs(), before = [];
    for (var i = 0; i < array_length(verbs); i++) array_push(before, NovaMenuKeys_Now(verbs[i]));
    return before;
}

function NovaMenuKeys_Note(before) {
    var verbs = NovaMenuKeys_Verbs();
    for (var i = 0; i < array_length(verbs); i++) {
        var now = NovaMenuKeys_Now(verbs[i]);
        if (!array_equals(now, before[i])) variable_struct_set(NovaMenuKeys_Chosen(), verbs[i], now);
    }
}

function NovaMenuKeys_Set(verb, index, key) {
    if (NovaMenuKeys_Now(verb)[index] != key) input_binding_set(verb, key < 0 ? input_binding_empty() : input_binding_key(key), 0, index, "keyboard");
}

// Whenever the library has got other keys, after the others have settled: the player's own choice counts
global.NovaMenuKeysLeft = false; // whether ENTER or CTRL has been taken away from what confirms
function NovaMenuKeys_Put() {
    var verbs = NovaMenuKeys_Verbs(), chosen = NovaMenuKeys_Chosen();
    for (var i = 0; i < array_length(verbs); i++) {
        var keys = chosen[$ verbs[i]];
        if (!is_array(keys) || array_length(keys) != 2 || (keys[0] < 0 && keys[1] < 0)) {
            if (variable_struct_exists(chosen, verbs[i])) variable_struct_remove(chosen, verbs[i]);
            continue;
        }
        for (var j = 0; j < 2; j++) NovaMenuKeys_Set(verbs[i], j, keys[j]);
    }
    // What nobody has chosen comes after that, because it goes where there is room
    if (!NovaMenuKeys_Own(NovaVerb_Confirm)) NovaMenuKeys_GiveWay(NovaVerb_Confirm);
    if (!NovaMenuKeys_Own(NovaVerb_Back)) NovaMenuKeys_GiveWay(NovaVerb_Back);
    var confirms = [];
    if (!NovaMenuKeys_Leaves(vk_enter)) array_push(confirms, vk_enter);
    if (!NovaMenuKeys_Leaves(vk_control)) array_push(confirms, vk_control);
    var leaves = array_length(confirms) < 2;
    if (leaves || global.NovaMenuKeysLeft) {
        if (array_length(confirms) == 0) confirms = NovaMenuKeys_Now(NovaVerb_Confirm);
        array_push(confirms, -1);
        for (var j = 0; j < 2; j++) NovaMenuKeys_Set("menu_input", j, confirms[j]);
    }
    global.NovaMenuKeysLeft = leaves;
}

// In each step, once the library has looked at the keys. SPACE does what K does as long as nothing else lies on it, but only actions of the game count there. So
// it is no K for whoever goes back or pauses with it, unless he has also put it there himself
function NovaMenuKeys_Step() {
    static verbs = ["action", NovaVerb_Confirm];
    if (!keyboard_check(vk_space) || !(NovaMenuKeys_Own(NovaVerb_Back) || NovaMenuKeys_Own("menu_access")) || !NovaMenuKeys_Leaves(vk_space)) return;
    for (var i = 0; i < 2; i++) {
        var keys = NovaMenuKeys_Now(verbs[i]);
        if (!(keys[0] >= 0 && keyboard_check(keys[0])) && !(keys[1] >= 0 && keyboard_check(keys[1]))) input_verb_consume(verbs[i]);
    }
}

// Whether the player walks with this key, or has chosen it for another one of the three
function NovaMenuKeys_Taken(verb, key) {
    var verbs = NovaMenuKeys_Verbs();
    for (var i = 0; i < array_length(verbs); i++) if (verbs[i] != verb && NovaMenuKeys_Own(verbs[i]) && NovaMenuKeys_Has(verbs[i], key)) return true;
    return NovaMenuKeys_Walks(key);
}

// Nobody has chosen this one. K and J have given way by themselves (NovaKeys.gml), and so do CTRL and ALT where the player walks with them. If nothing is left
// something else confirms, and ESC goes back. A player can walk with eight keys, and with four he goes back and pauses, so one of these is always free
function NovaMenuKeys_GiveWay(verb) {
    static others = [vk_enter, vk_space, ord("O"), ord("P"), ord("U"), ord("Y"), ord("T"), ord("R"), ord("G"), ord("B"), ord("N"), ord("V"), ord("C")];
    var usual = verb == NovaVerb_Confirm ? vk_control : vk_alt, key = NovaMenuKeys_Taken(verb, usual) ? -1 : usual;
    if (key < 0 && NovaMenuKeys_Now(verb)[0] < 0) {
        if (verb == NovaVerb_Back) key = vk_escape;
        for (var i = 0; i < array_length(others) && key < 0; i++) if (!NovaMenuKeys_Taken(verb, others[i])) key = others[i];
    }
    NovaMenuKeys_Set(verb, 1, key);
}

// The first keys again: of one of them, and of those that would have the same key then
function NovaMenuKeys_Restore(verb) {
    var chosen = NovaMenuKeys_Chosen(), verbs = NovaMenuKeys_Verbs();
    NovaMenuKeys_Default(verb);
    for (var i = 0; i < array_length(verbs); i++) {
        if (variable_struct_exists(chosen, verbs[i]) && NovaPage_Same(verb, verbs[i], "keyboard")) NovaMenuKeys_Default(verbs[i]);
    }
}

function NovaMenuKeys_Default(verb) {
    if (variable_struct_exists(NovaMenuKeys_Chosen(), verb)) variable_struct_remove(NovaMenuKeys_Chosen(), verb);
    for (var i = 0; i < 2; i++) input_binding_set(verb, NovaRemap_Default(verb, Input_Index.Keyboard, i), 0, i, "keyboard");
}

function NovaMenuKeys_Forget() { variable_struct_set(global.Users[global.UserIndex], "MenuKeys", {}); }
