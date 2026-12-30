// The keyboard for two hands: W, A, S and D walk, J, K and L act, and besides them every key of the original goes on working. So most actions have two
// keys, first the one for these hands (__input_config_verbs.gml). A sign names one of the two: the one that the player uses.
//
//   NovaKey_At(letter)       the key that has this letter on an American keyboard. Fingers learn places, so on a French one it is Z that walks up
//   NovaKey_Letter(letter)   the key on which it is written
//   NovaKey_One(value)       one number for a key, however it is meant: to find out whether two are the same
//   NovaKeys_Named(verb)     which of the two keys of an action a sign names, 0 or 1
//
// SPACE is a third one for acting. It does what K does as long as the player has put nothing else on it, and no sign names it.

#macro NovaKeyPlaces 256 // so much more than the number of a key is that of its place (system/keyboard.h)

function NovaKey_At(letter) { return input_binding_key(NovaKeyPlaces + ord(letter)); }

// If it is written on one of the keys for the two hands, those come first. Then it is the key where Americans have it, which is free: on a French keyboard
// the thing in the hand lies on W, beside X like everywhere
function NovaKey_Letter(letter) {
    for (var i = 1; i <= 9; i++) if (NovaKey_Number(NovaKeyPlaces + string_ord_at("WASDJKLQE", i)) == ord(letter)) return NovaKey_At(letter);
    return input_binding_key(ord(letter));
}

// The left and the right one of SHIFT, CTRL and ALT count as one
function NovaKey_One(value) {
    if (value >= NovaKeyPlaces) return NovaKey_Number(value);
    return value >= vk_lshift && value <= vk_ralt ? vk_shift + (value - vk_lshift) div 2 : value;
}

// ---- What the player uses

global.NovaKeyHand = undefined; // the hand that walks: 0 on W, A, S and D, 1 on the arrows. Nobody has walked yet
global.NovaKeyUsed = {};        // and which key they have pressed for each action since then
global.NovaKeySteps = time_source_create(time_source_global, 1, time_source_units_frames, NovaKeys_Step, [], -1);
time_source_start(global.NovaKeySteps);

// Before anybody has pressed a key it is the first, unless the player has chosen the second
function NovaKeys_Named(verb) {
    return global.NovaKeyUsed[$ verb] ?? global.NovaKeyHand ?? (NovaRemap_Own(verb, 1) && !NovaRemap_Own(verb, 0));
}

// In every step, before the input library looks at the keys
function NovaKeys_Step() {
    NovaPartyWire_Listen();
    if (!keyboard_check(vk_anykey) || global.NovaRemapping || input_profile_get() != "keyboard") return;
    if (keyboard_check(vk_space) && NovaKeys_SpaceActs()) {
        input_verb_set("action", 1);
        input_verb_set(NovaVerb_Confirm, 1);
    }
    if (!keyboard_check_pressed(vk_anykey)) return;
    NovaKeys_GiveWay();
    if (instance_exists(oLink) && !global.Paused) NovaKeys_Follow(); // in menus everybody uses the arrows
}

// The language of a keyboard can change, or a profile comes from another one. Then a letter may lie on a key that is meant by its place, like Z on the one
// that walks up, and gives way as in NovaKey_Letter
function NovaKeys_GiveWay() {
    var items = NovaRemap_Items(Input_Index.Keyboard), places = [], letters = [];
    for (var i = 0; i < 2 * array_length(items); i++) {
        if (items[i div 2].kind != "action") continue;
        var key = input_binding_get(items[i div 2].verb, 0, i mod 2, "keyboard");
        if (key.__type != "key") continue;
        if (key.__value >= NovaKeyPlaces) array_push(places, NovaKey_Number(key.__value));
        else if (key.__value >= ord("A") && key.__value <= ord("Z")) array_push(letters, [items[i div 2].verb, i mod 2, key.__value]);
    }
    for (var i = 0; i < array_length(letters); i++) {
        if (!array_contains(places, letters[i][2])) continue;
        input_binding_set(letters[i][0], NovaKey_At(chr(letters[i][2])), 0, letters[i][1], "keyboard");
        global.NovaRemapDefaults = undefined;
    }
}

// When the walking hand changes, all signs change to its keys
function NovaKeys_Follow() {
    static ways = ["up", "down", "left", "right"], acts = ["sword", "action", "item", "inventory", "hud"];
    for (var i = 0; i < array_length(ways); i++) {
        var hand = NovaKeys_Pressed(ways[i]);
        if (hand == undefined || hand == global.NovaKeyHand) continue;
        global.NovaKeyHand = hand;
        global.NovaKeyUsed = {};
    }
    for (var i = 0; i < array_length(acts); i++) {
        var used = NovaKeys_Pressed(acts[i]);
        if (used == undefined || NovaKeys_Leaves(acts[i], used)) continue;
        global.NovaKeyUsed[$ acts[i]] = used;
        if (i < 3) global.NovaKeyHand = global.NovaKeyHand ?? used; // who only stands and strikes
    }
}

// In a browser CTRL and W closes the game. So nobody who walks there with W reads CTRL
function NovaKeys_Leaves(verb, index) {
    return NovaKey_ControlLeaves() && global.NovaKeyHand == 0 && NovaKeys_Number(input_binding_get(verb, 0, index, "keyboard")) == vk_control;
}

// Which of its two keys has just been pressed
function NovaKeys_Pressed(verb) {
    for (var i = 0; i < 2; i++) {
        var binding = input_binding_get(verb, 0, i, "keyboard");
        if (binding.__type == "key" && keyboard_check_pressed(binding.__value)) return i;
    }
    return undefined;
}

function NovaKeys_Has(verb, key) {
    for (var i = 0; i < 2; i++) if (NovaKeys_Number(input_binding_get(verb, 0, i, "keyboard")) == key) return true;
    return false;
}

function NovaKeys_SpaceActs() { return NovaRemap_Find(input_binding_key(vk_space), Input_Index.Keyboard) == undefined; }

// ---- Names

// What has been typed in this step, a character or "\b" for BACKSPACE, and "" as long as such a key is only held. undefined if none is down
function NovaKeys_Typed() {
    static signs = [186, 187, 188, 189, 190, 191, 192, 219, 220, 221, 222];
    if (!keyboard_check(vk_anykey)) return undefined;
    var typed = undefined;
    for (var i = 0; i < 26 + 10 + array_length(signs); i++) {
        var key = NovaKeyPlaces + (i < 26 ? ord("A") + i : (i < 36 ? ord("0") + i - 26 : signs[i - 36]));
        if (!keyboard_check(key)) continue;
        typed = typed ?? "";
        if (!keyboard_check_pressed(key)) continue;
        var written = i >= 26 && i < 36 ? chr(key - NovaKeyPlaces) : NovaKey_Written(key);
        typed = keyboard_check(vk_shift) ? written : beyond_unshifted(written);
    }
    if (keyboard_check(vk_space)) typed = keyboard_check_pressed(vk_space) ? " " : typed ?? "";
    return keyboard_check_pressed(vk_backspace) ? "\b" : typed;
}

// ---- What a player has saved: {verb: [{__type, __value}, {__type, __value}], …}, and {} is no key

// 0 for none, and for anything else that is no key
function NovaKeys_Number(binding) {
    return is_struct(binding) && binding[$ "__type"] == "key" && is_real(binding[$ "__value"]) ? NovaKey_One(binding.__value) : 0;
}

function NovaKeys_Saved(profile, verb, index) {
    var bindings = profile[$ verb];
    return is_array(bindings) && array_length(bindings) == 2 ? NovaKeys_Number(bindings[index]) : 0;
}

// The keys that an action has at first
function NovaKeys_First(verb) {
    var keys = [];
    for (var i = 0; i < 2; i++) {
        var binding = NovaRemap_Default(verb, Input_Index.Keyboard, i);
        array_push(keys, binding.__type == undefined ? {} : {__type: "key", __value: binding.__value});
    }
    return keys;
}

// Until 3.0.0-beta.2 an action had one key. Whoever has changed none of them gets all keys that there are now. Whoever has keeps theirs, and gets those of
// the new ones that they use for nothing: the four for walking only together
function NovaKeys_Update(profile) {
    static former = {up: vk_up, down: vk_down, left: vk_left, right: vk_right, sword: vk_control, action: vk_alt, item: ord("Z"), map: ord("M"), strafe: vk_shift,
        inventory: vk_enter, hud: vk_f1, nova_bag_previous: vk_pageup, nova_bag_next: vk_pagedown};
    static verbs = ["up", "down", "left", "right", "sword", "action", "item", "map", "strafe", "inventory", "hud", "nova_bag_previous", "nova_bag_next"];
    if (NovaKeys_Saved(profile, NovaVerb_Confirm, 0) != vk_control) return; // it has the new ones, or cannot be read
    var used = [], changed = false, walks = true;
    for (var i = 0; i < array_length(verbs); i++) {
        // A damaged old profile may lack one action. Supply its old default before migrating the other keys.
        if (!variable_struct_exists(profile, verbs[i])) profile[$ verbs[i]] = [{__type: "key", __value: former[$ verbs[i]]}, {}];
        array_push(used, NovaKeys_Saved(profile, verbs[i], 0));
        changed = changed || used[i] != former[$ verbs[i]];
    }
    for (var i = 0; i < 4; i++) {
        var user = array_get_index(used, NovaKeys_Number(NovaKeys_First(verbs[i])[0]));
        walks = walks && (user < 0 || user == i);
    }
    for (var i = 0; i < array_length(verbs); i++) {
        var keys = NovaKeys_First(verbs[i]);
        if (changed) {
            var first = NovaKeys_Number(keys[0]);
            var kept = first == former[$ verbs[i]] || first == used[i] ? 0 : 1, other = NovaKeys_Number(keys[1 - kept]);
            if (other == former[$ verbs[i]] || (i < 4 ? !walks : array_contains(used, other))) keys[1 - kept] = {};
            keys[kept] = profile[$ verbs[i]][0];
        }
        profile[$ verbs[i]] = keys;
    }
    NovaKeys_Settle(profile);
}

// The same for the keys of now, after the player has changed one
function NovaKeys_SettleNow() {
    var profile = input_profile_export("keyboard",, false);
    NovaKeys_Settle(profile);
    input_profile_import(profile, "keyboard");
}

// K confirms and J goes back, unless a page needs them for something else
function NovaKeys_Settle(profile) {
    static others = ["up", "down", "left", "right", "item", "inventory", "nova_bag_previous", "nova_bag_next"];
    static fixed = [NovaVerb_Confirm, NovaVerb_Back];
    for (var i = 0; i < 2; i++) {
        var keys = NovaKeys_First(fixed[i]), first = NovaKeys_Number(keys[0]);
        for (var j = 0; j < 16; j++) if (NovaKeys_Saved(profile, others[j div 2], j mod 2) == first) keys[0] = {};
        profile[$ fixed[i]] = keys;
    }
}
