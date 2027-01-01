// Who plays with which controller, or with the keys. The first one has everything else: mouse, fingers, the keys, and each controller that is nobody else's.
//
// The game's input library knows one player. What he holds and which of its buttons are down each of us has for himself, so every input_check answers for the
// one whose moment it is. The library feels what the first one has when a step begins. That of each other one is felt here, in his moment, with the same
// functions and with the buttons and keys that are set for everybody.

#macro NovaPartyKeys 100 // in the place of a controller's slot (system/seats.h)

function NovaPartyPads_Player() { return variable_struct_get(__input_global(), "__players")[0]; }

function NovaPartyPads_Own() {
    beyond_party_own_in(NovaPartyPads_Player(), "__verb_state_dict", "__source_array", "__connected", "__post_disconnection_tick", "__profile_name", "__last_input_time",
        "__vibration_event_array");
    beyond_party_own_in(__input_global(), "__cleared");
}

// The hero of this moment plays with the controller in this slot from now on, or with the keys. -1: with none, nobody has him in his hands. No button that is
// down now counts before it has been up
function NovaPartyPads_Take(slot) {
    if (slot >= 0 && slot != NovaPartyWire && !beyond_party_apart()) NovaPartyPads_Count(true);
    beyond_party_seat(slot);
    var keys = slot == NovaPartyKeys, library = __input_global(), source = undefined;
    if (keys) source = variable_struct_get(library, "__source_keyboard");
    else if (slot >= 0 && slot != NovaPartyWire) source = variable_struct_get(library, "__source_gamepad")[slot];
    var player = NovaPartyPads_Player(), fresh = NovaPartyPads_NewVerbs(player), names = variable_struct_get_names(fresh);
    variable_struct_set(player, "__source_array", source == undefined ? [] : [source]);
    variable_struct_set(player, "__vibration_event_array", []);
    variable_struct_set(player, "__post_disconnection_tick", false);
    variable_struct_set(player, "__profile_name", keys ? "keyboard" : "gamepad");
    if (slot < 0) return;
    var who = beyond_party_now();
    if (!NovaParty_Has(who) || oLink.NovaAway) {
        // While another friend stays, this place can still be pressing Back to close the last guest's page.
        var wire = global.NovaPartyWire;
        wire.gone[who] = -1;
        wire.down[who] = 0;
        wire.before[who] = 0;
        NovaGuest_Offer();
    }
    NovaPartyPads_Step();
    for (var i = 0; i < array_length(names); i++) {
        variable_struct_set(fresh[$ names[i]], "__consumed", true);
        variable_struct_set(fresh[$ names[i]], "__inactive", true);
    }
}

// From now on the library writes for this player on a new sheet: a state for each of his buttons, like those that he had
function NovaPartyPads_NewVerbs(player) {
    var verbs = variable_struct_get(player, "__verb_state_dict"), names = variable_struct_get_names(verbs), fresh = {};
    variable_struct_set(player, "__verb_state_dict", fresh);
    var add = method(player, variable_struct_get(player, "__add_complex_verb"));  // it makes a button's state if there is none of its name
    for (var i = 0; i < array_length(names); i++) {
        var state = verbs[$ names[i]];
        add(names[i], variable_struct_get(state, "__type"));
        variable_struct_set(fresh[$ names[i]], "__analogue", variable_struct_get(state, "__analogue"));
    }
    return fresh;
}

// In each step, in the moment of whoever plays beside the first one
function NovaPartyPads_Step() {
    if (beyond_party_apart() && global.NovaPartyWire.gone[beyond_party_now()] < 0) return NovaPartyWire_Press();
    if (global.NovaPartyWire.gone[beyond_party_now()] >= 0) return NovaPartyWire_Backs();
    variable_struct_set(__input_global(), "__cleared", false);  // what a page of his has taken for itself (input_clear_momentary) was the step before
    var slot = beyond_party_slot();
    if (slot < 0) return;
    var pads = variable_struct_get(__input_global(), "__gamepads");
    if (slot == NovaPartyKeys) NovaKeys_Step(); // which has run in the moment of the first one, who feels no key now
    else if (slot < array_length(pads) && is_struct(pads[slot])) NovaPartyPads_Tick(pads[slot], gamepad_is_connected(slot));
    NovaPartyPads_Tick(NovaPartyPads_Player());
    if (slot == NovaPartyKeys) NovaMenuKeys_Step();
}

function NovaPartyPads_Tick(one, connected = undefined) {
    var tick = method(one, variable_struct_get(one, "__tick"));
    if (connected == undefined) tick();
    else tick(connected);
}

// Whether another one presses one of these. On a page that is for all any of them goes on
function NovaPartyPads_FriendPresses(verb, or_verb = verb) {
    var before = beyond_party_now(), does = false;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        does = does || input_check_pressed(verb) || input_check_pressed(or_verb);
    }
    beyond_party_turn(before);
    return does;
}

// Whether somebody who rests wants to go on
function NovaPartyPads_WalksOn() {
    return input_check_pressed("up") || input_check_pressed("down") || input_check_pressed("left") || input_check_pressed("right") || NovaBackPressed();
}

// In each step, in the moment of each hero: a PlayStation's controller has a light, and it has the colour of whoever plays with it
function NovaPartyPads_Shine() {
    var who = beyond_party_now(), slot = beyond_party_slot(), lit = global.NovaParty.lit;
    if (slot < 0 || !gamepad_is_connected(slot)) slot = -1;
    if (lit[who] == slot) return;
    lit[who] = slot;
    if (slot >= 0) gamepad_set_color(slot, NovaPartyLook_Colour(who));
}

// In the moment of the first one: who may take a further controller. Whoever has nobody who moves him, because his own is off or because he comes from a saved
// adventure and nobody has taken him yet, unless he is on his way home. If nobody else has room any more also whoever plays with the keys, but not while the first one looks for another
// controller himself. -1 if there is nobody
function NovaPartyPads_FindEmpty() {
    if (beyond_party_apart()) return -1; // each device has its place (NovaPartyWire_ComeAndGo)
    var before = beyond_party_now(), away = NovaParty_WhoIsAway(), types = -1;
    if (array_length(away) > 0) return away[0];
    if (beyond_party_size() < NovaParty_Places() || NovaPad_Lost() > 0) return -1;
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (beyond_party_slot() == NovaPartyKeys) types = i;
    }
    beyond_party_turn(before);
    return types;
}

// A hint of this device, outside the adventure. Once for each of the first three adventures in which it was seen.
global.NovaInvitation = {times: -1, counted: false, quiet: false, age: 0, spot: undefined, box: undefined};

function NovaPartyPads_Count(joined) {
    var light = global.NovaInvitation;
    if (joined) light.counted = false;
    if (light.times >= 3 || light.counted) return;
    light.times = joined ? 3 : light.times + 1;
    light.counted = !joined;
    ini_open("nova-menu.ini");
    ini_write_real("Together", "Invitations", light.times);
    ini_close();
}

function NovaPartyPads_Quiet() {
    if (NovaParty_IsOn() || NovaTogether_Paired() || global.NovaParty.wish >= 0) return false;
    var light = global.NovaInvitation;
    if (light.times < 0) {
        ini_open("nova-menu.ini");
        light.times = ini_read_real("Together", "Invitations", 0);
        ini_close();
    }
    if ((!light.counted && light.times >= 3) || NovaContextBlocked() || !NovaParty_IsCalm() || NovaPartySight_Reads()) return false;
    with (oEnemy) if (RoomIndex == global.CurrentRoomIndex && CanHurtLink) return false;
    return true;
}
