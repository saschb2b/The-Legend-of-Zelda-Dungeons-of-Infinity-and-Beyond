// Heroes in one adventure, each on a device of his own. Every device calculates the whole game, and what all of them press comes to it step by step
// (Input::play, engine/system/input.h). So nothing that one of them does may depend on something that is only here: a key, the window, an option of this device.
//
// What whoever sits here presses goes out first and comes back together with that of his friends. The game's input library goes on looking at this device as it
// always does, with the keys and buttons that the player has chosen, but it writes what it finds on a sheet of its own. Only that is sent, and not which button
// it was but what it means. What the library knows of each hero comes over the wire then.
//
// Each of them sees his own picture, whole (NovaPartySight_LookAlone). He comes and goes as on the couch.

#macro NovaPartyWire 200 // in the place of a controller's slot (system/seats.h)
#macro NovaPartyWireWaits 300 // steps

// `here`: the library's sheet for this device, as long as they play like that, and `mine` that of the first hero. `device`: what whoever sits here plays with.
// `down`: what each of them holds, and `before` what he held in the last step. `gone`: whoever came over it goes home, and for so many steps something has kept him from it. -1: he plays on
// `copied`: this game has begun on another device, and so have the sounds that go on and on. `near`: this one is in the room of whoever sits here and has no page open
global.NovaPartyWire = NovaPartyWire_New();

function NovaPartyWire_New() {
    return {here: undefined, mine: undefined, device: undefined, down: array_create(NovaPartyMost, 0), before: array_create(NovaPartyMost, 0), gone: array_create(NovaPartyMost, -1), high: false,
        tap: 0, repeats: 0, copied: false, near: array_create(NovaPartyMost, true)};
}

// Whatever can be pressed, a bit for each. It has to be the same list on both devices
function NovaPartyWire_Verbs() {
    static verbs = ["up", "down", "left", "right", "sword", "action", "item", "map", "strafe", "inventory", "menu_access", "menu_input", "hud", "nova_bag_previous", "nova_bag_next",
        NovaVerb_Confirm, NovaVerb_Back];
    return verbs;
}

// After those come the buttons that a page has besides: which ones they are only his device knows (NovaPageButton.gml). And two words about his picture: whether
// it is the HD-2D view, and whether that has the bag of a high window. The arrows go through the bag as he sees it, on both devices
function NovaPartyWire_PageVerbs() {
    static verbs = ["item", "nova_bag_previous", "nova_bag_next", "closes", "hd", "high"];
    return verbs;
}

// Whether the hero of this moment sees the HD-2D view. A rule asks this, a picture NovaHD_On
function NovaPartyWire_SeesHD() { return beyond_party_apart() ? NovaPartyWire_Page("hd", false) : NovaHD_On(); }

// Whether a page of the game offers the way out of the program. A phone has none, and both devices need the same answers to choose from
function NovaPartyWire_CanQuit() { return beyond_can_quit() && !beyond_party_apart(); }

// Whether the hero of this moment holds one of them, or has just pressed it
function NovaPartyWire_Page(verb, now) {
    var wire = global.NovaPartyWire, who = beyond_party_now(), place = array_length(NovaPartyWire_Verbs()) + array_get_index(NovaPartyWire_PageVerbs(), verb);
    if ((wire.down[who] >> place) & 1 == 0) return false;
    return !now || ((wire.before[who] >> place) & 1 == 0 && !variable_struct_get(__input_global(), "__cleared"));
}

// A tap means the same cell or answer on both devices, wherever it was drawn here. Bits 23 to 30 follow the verbs. Bit 31 is for a lost controller.
enum NovaWireTap { Thing = 1, Action = 193, Purse = 197, Reply = 209, Fate = 225 }
function NovaPartyWire_Tap(choice) {
    var wire = global.NovaPartyWire;
    wire.tap = choice;
    wire.repeats = 2; // when the delay shortens, one step can fall away
}

function NovaPartyWire_Tapped(who) {
    if (!beyond_party_apart()) return 0;
    var wire = global.NovaPartyWire, choice = wire.down[who] >> 23;
    return choice == (wire.before[who] >> 23) ? 0 : choice;
}

// In every step, before the input library looks at this device (NovaKeys_Step)
function NovaPartyWire_Listen() {
    if (!beyond_party_apart()) return;
    if (room != Room_Dungeon && beyond_net_host() == 1) beyond_net_leave(); // the adventure is over, and the menus are those of whoever has invited
    var wire = global.NovaPartyWire, player = NovaPartyPads_Player();
    if (wire.here == undefined) {
        wire.here = variable_struct_get(player, "__verb_state_dict");
        wire.mine = NovaPartyPads_NewVerbs(player);
    }
    variable_struct_set(player, "__verb_state_dict", wire.here);
    beyond_party_listen(true);
}

// And right after it, in the moment of the first one (input_controller_object, which has its turn before all others: the machines of the arcade ask for a button
// before oGame does). Without a wire the library writes for him again, and whoever came over it goes home
function NovaPartyWire_Step() {
    var wire = global.NovaPartyWire, player = NovaPartyPads_Player();
    if (!NovaParty_IsOn()) wire.gone = array_create(NovaPartyMost, -1);
    if (wire.here == undefined) return;
    if (!beyond_party_apart()) {
        variable_struct_set(player, "__verb_state_dict", wire.here);
        global.NovaPartyWire = NovaPartyWire_New();
        for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) NovaPartyWire_Goes(i);
        return;
    }
    NovaPartyWire_ComeAndGo();
    var verbs = NovaPartyWire_Verbs(), pages = NovaPartyWire_PageVerbs(), down = 0, pushes = [0, 0, 0, 0], digital = false;
    for (var i = 0; i < 4; i++) {
        var state = variable_struct_get(wire.here, verbs[i]);
        if (variable_struct_get(state, "__held") && !variable_struct_get(state, "__raw_analogue")) {
            digital = true;
            break;
        }
    }
    for (var i = 0; i < array_length(verbs); i++) {
        var state = variable_struct_get(wire.here, verbs[i]);
        if (i < 4 && digital) {
            if (variable_struct_get(state, "__held") && !variable_struct_get(state, "__raw_analogue")) {
                down += 1 << i;
                pushes[i] = 1;
            }
        } else {
            if (variable_struct_get(state, "__held")) down += 1 << i;
            if (i < 4) pushes[i] = variable_struct_get(state, "__raw");
        }
    }
    for (var i = 0; i < 3; i++) if (NovaPage_DownHere(pages[i])) down += 1 << (array_length(verbs) + i);
    if (input_check("inventory") && NovaPage_Buttons().closes) down += 1 << (array_length(verbs) + 3);
    if (NovaHD_On()) down += 1 << (array_length(verbs) + 4);
    if (wire.high) down += 1 << (array_length(verbs) + 5);
    if (keyboard_check(vk_escape)) down |= 1 << array_get_index(verbs, NovaVerb_Back); // every page knows it
    if (wire.repeats > 0) {
        down |= wire.tap << 23;
        wire.repeats--;
    }
    var left = NovaHands_WireLeft(pushes, digital), right = NovaHands_WireRight(NovaPlay_Finger());
    // A small turn of the near end of the pole, for this picture alone. The block waits for both devices.
    if (instance_exists(oNovaIce)) wire.ice = [beyond_party_only(), left[0], left[1], right[0], right[1]];
    beyond_party_hold(down, left[0], left[1], right[0], right[1]);
    beyond_party_listen(false);
    NovaPartyWire_Hears();
    wire.device = [variable_struct_get(player, "__profile_name"), variable_struct_get(player, "__source_array")];
    variable_struct_set(player, "__verb_state_dict", wire.mine);
    NovaPartyWire_Press();
}

// Nobody moves this one any more. He goes home
function NovaPartyWire_Goes(who) {
    global.NovaPartyWire.gone[who] = 0;
    NovaParty_Part(who);
}

// One of several may go while the others play on, and whoever was there when the adventure was saved gets back the hero of his place
function NovaPartyWire_ComeAndGo() {
    var wire = global.NovaPartyWire, before = beyond_party_now();
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        var is_played = beyond_party_slot() >= 0, hero = oLink.id;
        if (hero.NovaParts || hero.NovaAway == !is_played) continue;
        if (!is_played) NovaPartyWire_Goes(i);
        else {
            NovaPartyPads_Take(NovaPartyWire);
            hero.NovaAway = false;
        }
    }
    beyond_party_turn(before);
}

// What the hero of this moment presses. What was down when he came, or belonged to a page, only counts after it has been up
function NovaPartyWire_Press() {
    var wire = global.NovaPartyWire, player = NovaPartyPads_Player(), states = variable_struct_get(player, "__verb_state_dict"), verbs = NovaPartyWire_Verbs(), who = beyond_party_now();
    var down = beyond_party_held(0), before = wire.down[who], across = beyond_party_held(1), low = beyond_party_held(2), ways = [max(-low, 0), max(low, 0), max(-across, 0), max(across, 0)];
    wire.before[who] = before;
    wire.down[who] = down;
    if (who > 0 && wire.device != undefined) { // his signs show what is in the hands of whoever sits here
        variable_struct_set(player, "__profile_name", wire.device[0]);
        variable_struct_set(player, "__source_array", wire.device[1]);
    }
    variable_struct_set(__input_global(), "__cleared", false);
    for (var i = 0; i < array_length(verbs); i++) {
        var state = variable_struct_get(states, verbs[i]), is_down = (down >> i) & 1 == 1, was_down = (before >> i) & 1 == 1, waits = is_down && variable_struct_get(state, "__consumed");
        var counts = is_down && !waits, much = i < 4 && ways[i] > 0 ? ways[i] : (is_down ? 1 : 0);
        variable_struct_set(state, "__consumed", waits);
        variable_struct_set(state, "__inactive", waits);
        variable_struct_set(state, "__press", counts && !was_down);
        variable_struct_set(state, "__held", counts);
        variable_struct_set(state, "__release", was_down && !is_down);
        if (counts && !was_down) variable_struct_set(state, "__press_time", variable_struct_get(__input_global(), "__frame"));
        if (i < 4) {
            var value = clamp((much - INPUT_DEFAULT_AXIS_MIN_THRESHOLD) / (INPUT_DEFAULT_AXIS_MAX_THRESHOLD - INPUT_DEFAULT_AXIS_MIN_THRESHOLD), 0, 1);
            variable_struct_set(state, "__value", counts ? value : 0);
            variable_struct_set(state, "__raw", much);
            variable_struct_set(state, "__raw_analogue", true);
            variable_struct_set(state, "__min_threshold", INPUT_DEFAULT_AXIS_MIN_THRESHOLD);
            variable_struct_set(state, "__max_threshold", INPUT_DEFAULT_AXIS_MAX_THRESHOLD);
        } else {
            variable_struct_set(state, "__value", counts ? much : 0);
            variable_struct_set(state, "__raw", much);
        }
    }
}

// In the moment of somebody whom the wire has left in the middle of a page or a talk. Nobody answers there any more, so he does what people do who want to get out: he presses
// B again and again. What does not end like that is closed after some seconds, and he can go home (NovaParty_CanPart)
function NovaPartyWire_Backs() {
    var wire = global.NovaPartyWire, who = beyond_party_now(), states = variable_struct_get(NovaPartyPads_Player(), "__verb_state_dict"), verbs = NovaPartyWire_Verbs();
    if (global.Paused) wire.gone[who]++;
    variable_struct_set(__input_global(), "__cleared", false);
    for (var i = 0; i < array_length(verbs); i++) {
        var state = variable_struct_get(states, verbs[i]), is_down = global.Paused && wire.gone[who] mod 12 == 0 && (verbs[i] == NovaVerb_Back || verbs[i] == "sword");
        variable_struct_set(state, "__consumed", false);
        variable_struct_set(state, "__inactive", false);
        variable_struct_set(state, "__press", is_down);
        variable_struct_set(state, "__held", is_down);
        variable_struct_set(state, "__release", false);
        variable_struct_set(state, "__value", is_down ? 1 : 0);
        variable_struct_set(state, "__raw", is_down ? 1 : 0);
    }
    if (wire.gone[who] < NovaPartyWireWaits) return;
    wire.gone[who] = 0;
    NovaParty_ClosePages();
    global.Paused = false;
}

// Everything that lives in a room runs in the moment of whoever is there. So what sounds in that of a friend is only heard here while he is in the same room and has no page open
function NovaPartyWire_Hears() {
    if (!NovaParty_IsOn() || beyond_party_only() < 0) return;
    var only = beyond_party_only(), before = beyond_party_turn(only), here = global.CurrentRoomIndex;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        global.NovaPartyWire.near[i] = i == only || (global.CurrentRoomIndex == here && !global.Paused);
        beyond_party_quiet(global.NovaPartyWire.near[i] ? -1 : audiogroup_SFX);
    }
    beyond_party_turn(before);
}

// Whether what this hero does is felt at this device, as a shake of the controller
function NovaPartyWire_IsHere() { return beyond_party_only() < 0 || beyond_party_only() == beyond_party_now(); }

// A copy skips the Create events that fit the game's canvas and start its sounds. Coming home skips them too.
function NovaPartyWire_Restore(away) {
    global.NovaPartyWire.repeats = 0;
    // Neither the host's lower screen nor a pending finger belongs to this copy.
    global.NovaCompanion = undefined;
    NovaWindow_SetCompanion(false);
    // The host's graphics driver may number the same uniforms differently.
    if (global.NovaUI != undefined) NovaUI_Uniforms(global.NovaUI);
    // Item lighting and the map keep their own numbers. Both look them up on the next draw.
    global.NovaStage = undefined;
    global.NovaParchment = undefined;
    if (away) NovaPartyWire_Arrive();
    // Behind another window the game is mute (AltTabCheck). The copy says that of the device it was made on, but how loud this one is stays with it
    global.AltTab = audio_get_master_gain(0) <= 0;
    global.AltTab_OldGain = 1;
    // It knows nothing of a controller that shakes here either, and that would go on for ever
    for (var pad = 0; pad < gamepad_get_device_count(); pad++) if (gamepad_is_connected(pad)) gamepad_set_vibration(pad, 0, 0);
    global.NovaPulsePad = -1;
    with (oNovaScreen) {
        NovaTouch_Fill(true);
        NovaScreen_Fit();
    }
    with (oMenu) {
        PlaceIsDrawn = false;
        if (Page != "first") {
            MenuMusic = audio_play_sound(Music_Fairy_Main, 1, true);
            audio_sound_gain(MenuMusic, 0.5, 0);
        }
    }
    with (oRender) {
        NovaFrame = -1;
        NovaHUD = -1;
        NovaShownWidth = 0;
        NovaShownHeight = 0;
        NovaPicture_Fit();
        NovaLayout_Fill();
    }
    with (oMusic) {
        SongPlaying_Inst = noone;
        if (State == MusicState.Playing && SongPlaying_Asset != noone) {
            NovaPlace = NovaSongs_Wanted(SongPlaying_Index);
            NovaSongs_StartVoice();
            _Music_SetGain(Mute ? 0 : SongPlaying_Gain);
        }
    }
    global.NovaPartyWire.copied = away;
    // The storm of the first night (oIntro), which is still heard on the first floor of the castle
    if (instance_exists(oIntro) || (away && global.Level.Index == DungeonLevel.Castle && is_array(global.RainSound))) global.RainSound = NovaRain_Play(0.3);
    NovaCatacombs_Tell();
}

// For a waterfall that is awake. In a copy its sound has never begun: that comes with the floor, so it would be silent until the next one. Where nobody is everything sleeps, so each
// looks for itself. It is as loud as it has to be for whoever is nearest, and where that is only the friend, nobody hears it here
function NovaPartyWire_Falls() {
    if (global.NovaPartyWire.copied && self[$ "NovaSounds"] != true) {
        NovaSounds = true;
        SoundID = audio_play_sound(Sound_Waterfall, 1, true, 0);
        if (SoundFadeIn) audio_sound_gain(SoundID, 0.6, 600);
    }
    // As slowly as it does it itself when its hero comes or goes, but at once while there is nothing to hear yet
    beyond_party_hears(SoundID, NovaPartyWire_IsHere() || global.NovaPartyWire.near[beyond_party_now()], audio_sound_get_gain(SoundID) > 0 ? 600 : 0);
}

// The friend's game has come to this device, with all that its player had chosen there (engine/app/online.cpp). What decides something in the adventure stays like that.
// How it looks and sounds here, and the keys and buttons of whoever sits here, are read anew out of their own files
function NovaPartyWire_Arrive() {
    ini_open("nova-menu.ini");
    var player = floor(ini_read_real("Menu", "Player", 0));
    ini_close();
    ini_open("options.ini");
    NovaOptions_ReadDevice();
    global.MusicVol = ini_read_real("Audio", "MusicVol", 0.7);
    global.SFXVol = ini_read_real("Audio", "SFXVol", 1.0);
    global.AltTabPause = ini_read_real("Preferences", "AltTabPause", 1) == 1;
    ini_close();
    NovaSongs_Scan();
    var strange = global.NovaStrangeRuns, users = NovaUsers_Read(), prefs = global.Users[global.UserIndex].Prefs;
    global.NovaStrangeRuns = strange;
    if (is_array(users) && player >= 0 && player < array_length(users)) {
        var mine = users[player], own = [Pref.Music, Pref.SFX, Pref.CRT];
        for (var i = 0; i < array_length(own); i++) prefs[own[i]] = mine.Prefs[own[i]];
        if (input_profile_verify(mine.InputProfile_Gamepad, "gamepad")) input_profile_import(mine.InputProfile_Gamepad, "gamepad");
        if (input_profile_verify(mine.InputProfile_Keyboard, "keyboard")) input_profile_import(mine.InputProfile_Keyboard, "keyboard");
        NovaKeys_GiveWay();
        global.Users[global.UserIndex].MenuKeys = mine[$ "MenuKeys"] ?? {};
        NovaMenuKeys_Put();
    }
    NovaButtons_Select(player);
    NovaPage_Forget();
    User_UpdateMusicSFX();
}
